#ifndef VISION_GRABADOR_H
#define VISION_GRABADOR_H

#include <QElapsedTimer>
#include <QMediaCaptureSession>
#include <QMediaPlayer>
#include <QMediaRecorder>
#include <QObject>
#include <QTimer>
#include <QVideoFrame>
#include <QVideoFrameInput>
#include <QVideoSink>

// Tipo QML "Grabador" (import runik.Vision): graba una cámara de red en un .mp4, sin sonido.
// Abre su propia conexión: no depende de lo que se esté viendo. Ver README.md
class Grabador : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString fuente MEMBER m_fuente NOTIFY fuenteChanged)
    Q_PROPERTY(bool pantallaAncha MEMBER m_pantallaAncha NOTIFY fuenteChanged)   // guardar en 16:9 lo que llega angosto
    Q_PROPERTY(QString estado READ estado NOTIFY estadoChanged)          // "", "abriendo", "grabando" o "cerrando"
    Q_PROPERTY(int segundos READ segundos NOTIFY segundosChanged)
    Q_PROPERTY(QString archivo READ archivo NOTIFY estadoChanged)

public:
    explicit Grabador(QObject *parent = nullptr);
    ~Grabador() override;

    QString estado() const;
    int segundos() const { return m_segundos; }
    QString archivo() const { return m_archivo; }

    Q_INVOKABLE bool grabar(const QString &archivo);
    Q_INVOKABLE void detener();
    // Deja los últimos archivos de una carpeta que se llamen así ("grabacion_*_auto_*.mp4")
    Q_INVOKABLE void dejarUltimos(const QString &carpeta, const QString &filtro, int cuantos);

signals:
    void fuenteChanged();
    void estadoChanged();
    void segundosChanged();
    void terminado(const QString &archivo);
    void fallo(const QString &error);

private:
    enum Estado { Nada, Abriendo, Grabando, Cerrando };
    void poner(Estado e);
    void llegoCuadro(const QVideoFrame &f);
    void cortar(const QString &error);

    QString m_fuente, m_archivo;
    Estado m_estado = Nada;
    int m_segundos = 0;
    bool m_pantallaAncha = false;
    qint64 m_ultimo = -1;
    QElapsedTimer m_reloj;
    QTimer m_espera;
    QMediaPlayer m_video;
    QVideoSink m_sink;
    QVideoFrameInput m_entrada;
    QMediaCaptureSession m_sesion;
    QMediaRecorder m_grabadora;
};

#endif // VISION_GRABADOR_H
