#ifndef VISION_VISION_H
#define VISION_VISION_H

#include "guia.h"
#include "seguidor.h"

#include <QElapsedTimer>
#include <QImage>
#include <QObject>
#include <QPointer>
#include <QRectF>
#include <QStringList>
#include <QThread>
#include <QVariantList>
#include <QVideoFrame>
#include <QVideoSink>

struct Resultado
{
    std::vector<Objeto> vistos;
    double movimiento = 0;
    int luz = -1;
    int ms = 0;
    bool vertical = true;
    bool quieto = false;      // no se movió nada: no se buscó
    bool sinAcceso = false;   // el cuadro está en la placa de video y no se puede leer directo
    QImage foto;              // solo si se vigila
    QString error;
};

// Trabaja en otro hilo: reconocer tarda y no tiene que trabar la pantalla
class Obrero : public QObject
{
    Q_OBJECT

public slots:
    void cargar(const QString &param, const QString &bin, int lado);
    // ahorrar: si en la imagen no se movió nada, no busca
    void cuadro(const QVideoFrame &f, float umbral, bool conFoto, bool ahorrar);
    void imagen(const QImage &i, float umbral, bool conFoto, bool ahorrar);
    void archivo(const QString &ruta, float umbral);
    void guardar(QImage foto, const QRectF &donde, const QString &ruta);
    void olvidar() { m_movimiento.olvidar(); }

signals:
    void cargado(const QString &error);
    void listo(const Resultado &r);
    void archivoListo(const Resultado &r);
    void guardado(const QString &ruta);

private:
    Resultado mirar(const Planos &p, float umbral, bool conFoto, bool ahorrar);
    Detector m_detector;
    Movimiento m_movimiento;
};

// Tipo QML "Vision" (import runik.Vision): reconoce objetos en un video en vivo. Ver README.md
class Vision : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVideoSink *videoSink READ videoSink WRITE setVideoSink NOTIFY videoSinkChanged)
    Q_PROPERTY(bool activo READ activo WRITE setActivo NOTIFY activoChanged)
    Q_PROPERTY(QString modelo READ modelo WRITE setModelo NOTIFY modeloChanged)
    Q_PROPERTY(qreal porSegundo MEMBER m_porSegundo NOTIFY ajustesChanged)
    Q_PROPERTY(qreal umbral MEMBER m_umbral NOTIFY ajustesChanged)
    Q_PROPERTY(bool ahorrar MEMBER m_ahorrar NOTIFY ajustesChanged)
    Q_PROPERTY(bool soloHabituales MEMBER m_soloHabituales NOTIFY ajustesChanged)

    Q_PROPERTY(bool preparado READ preparado NOTIFY preparadoChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QVariantList objetos READ objetos NOTIFY objetosChanged)
    Q_PROPERTY(qreal movimiento READ movimiento NOTIFY objetosChanged)
    Q_PROPERTY(int luz READ luz NOTIFY objetosChanged)
    Q_PROPERTY(int milisegundos READ milisegundos NOTIFY objetosChanged)
    Q_PROPERTY(int camara READ camara NOTIFY camaraChanged)

    // Orientar
    Q_PROPERTY(bool orientar READ orientar WRITE setOrientar NOTIFY orientarChanged)
    Q_PROPERTY(QString buscar READ buscar WRITE setBuscar NOTIFY buscarChanged)
    Q_PROPERTY(bool centrado READ centrado NOTIFY objetosChanged)

    // Vigilar
    Q_PROPERTY(bool vigilar READ vigilar WRITE setVigilar NOTIFY vigilarChanged)
    Q_PROPERTY(QStringList avisarPor READ avisarPor WRITE setAvisarPor NOTIFY vigilarChanged)
    Q_PROPERTY(QRectF zona READ zona WRITE setZona NOTIFY vigilarChanged)
    Q_PROPERTY(QVariantList areas READ areas WRITE setAreas NOTIFY vigilarChanged)
    Q_PROPERTY(bool soloEnMovimiento READ soloEnMovimiento WRITE setSoloEnMovimiento NOTIFY vigilarChanged)
    Q_PROPERTY(QString carpetaFotos MEMBER m_carpetaFotos NOTIFY vigilarChanged)
    Q_PROPERTY(bool pantallaAncha MEMBER m_pantallaAncha NOTIFY vigilarChanged)
    Q_PROPERTY(QString etiqueta MEMBER m_etiqueta NOTIFY vigilarChanged)

public:
    explicit Vision(QObject *parent = nullptr);
    ~Vision() override;

    QVideoSink *videoSink() const { return m_sink; }
    void setVideoSink(QVideoSink *s);
    bool activo() const { return m_activo; }
    void setActivo(bool v);
    QString modelo() const { return m_modelo; }
    void setModelo(const QString &v);
    bool preparado() const { return m_preparado; }
    QString error() const { return m_error; }
    QVariantList objetos() const { return m_lista; }
    qreal movimiento() const { return m_movimiento; }
    int luz() const { return m_luz; }
    int milisegundos() const { return m_ms; }
    int camara() const;                      // 0 sin pedir, 1 permitida, 2 negada
    bool orientar() const { return m_orientar; }
    void setOrientar(bool v);
    QString buscar() const { return m_buscar; }
    void setBuscar(const QString &nombre);
    bool centrado() const { return m_buscador.centrado(); }
    bool vigilar() const { return m_vigilar; }
    void setVigilar(bool v);
    QStringList avisarPor() const { return m_avisarPor; }
    void setAvisarPor(const QStringList &v);
    QRectF zona() const { return QRectF(m_vigilante.zx, m_vigilante.zy, m_vigilante.zancho, m_vigilante.zalto); }
    void setZona(const QRectF &z);
    bool soloEnMovimiento() const { return m_vigilante.soloEnMovimiento; }
    void setSoloEnMovimiento(bool v);
    QVariantList areas() const { return m_areas; }
    void setAreas(const QVariantList &v);

    Q_INVOKABLE QString describir() const;               // lo que se ve ahora, en palabras
    Q_INVOKABLE void pedirCamara();
    Q_INVOKABLE void analizarArchivo(const QString &ruta);
    Q_INVOKABLE QStringList nombres() const;             // todo lo que puede reconocer

signals:
    void videoSinkChanged();
    void activoChanged();
    void modeloChanged();
    void ajustesChanged();
    void preparadoChanged();
    void errorChanged();
    void objetosChanged();
    void camaraChanged();
    void orientarChanged();
    void buscarChanged();
    void vigilarChanged();
    void decir(const QString &texto);                    // algo para decir en voz alta (orientar o buscar)
    void alarma(const QString &nombre, const QVariantMap &objeto, const QString &foto);
    void archivoListo(const QVariantList &objetos, const QString &texto);

private:
    void cargar();
    void ponerError(const QString &e);
    void llegoCuadro(const QVideoFrame &f);
    void llegoResultado(const Resultado &r);
    void reiniciar();
    void aplicarAvisos();
    QString nombreFoto(const QString &objeto) const;
    QVariantList aLista(const std::vector<Objeto> &v, bool vertical) const;
    float certeza() const { return float(m_umbral) - Seguidor::kMargen; }

    QThread m_hilo;
    Obrero *m_obrero;
    QPointer<QVideoSink> m_sink;
    QElapsedTimer m_reloj;
    qint64 m_anterior = -100000;
    qint64 m_mirarHasta = 0;      // con ahorrar: se sigue buscando un rato después del último movimiento
    bool m_ahorrar = false, m_pantallaAncha = false;
    bool m_ocupado = false, m_porImagen = false, m_preparado = false, m_activo = true, m_vertical = true;
    int m_tanda = 0;              // para descartar lo que se pidió antes de un cambio
    int m_tandaPedida = 0;
    QString m_modelo, m_error, m_buscar, m_carpetaFotos, m_etiqueta;
    qreal m_porSegundo = 3, m_umbral = 0.4, m_movimiento = 0;
    bool m_soloHabituales = true, m_orientar = false, m_vigilar = false;
    int m_ms = 0, m_luz = -1;
    QStringList m_avisarPor{QStringLiteral("personas")};
    QVariantList m_lista, m_areas;
    std::vector<Objeto> m_vistos;
    Seguidor m_seguidor;
    Vigilante m_vigilante;
    Guia::Narrador m_narrador;
    Guia::Buscador m_buscador;
};

#endif // VISION_VISION_H
