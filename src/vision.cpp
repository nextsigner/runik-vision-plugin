#include "vision.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QPainter>
#include <QPermissions>
#include <QQmlContext>
#include <QQmlEngine>
#include <QUrl>

#include <thread>

// ---------- Obrero: en su hilo ----------

void Obrero::cargar(const QString &param, const QString &bin, int lado)
{
    const unsigned nucleos = std::thread::hardware_concurrency();
    emit cargado(QString::fromStdString(m_detector.cargar(param.toStdString(), bin.toStdString(), lado, nucleos >= 8 ? 4 : 2)));
}

Resultado Obrero::mirar(const Planos &p, float umbral, bool conFoto, bool ahorrar)
{
    Resultado r;
    QElapsedTimer t;
    t.start();
    const int W = anchoDerecho(p), H = altoDerecho(p);
    if (W < 8 || H < 8)
        return r;
    r.vertical = W < H;
    const double m = std::min(1.0, 192.0 / std::max(W, H));
    r.movimiento = m_movimiento.medir(reducir(p, std::max(1, int(W * m)), std::max(1, int(H * m))));
    r.luz = m_movimiento.luz();
    if (ahorrar && r.movimiento <= 0) {
        r.quieto = true;
        r.ms = int(t.elapsed());
        return r;
    }
    r.vistos = m_detector.buscar(p, umbral);
    if (conFoto) {
        const double k = std::min(1.0, 960.0 / std::max(W, H));
        const Imagen g = reducir(p, std::max(1, int(W * k)), std::max(1, int(H * k)));
        r.foto = QImage(g.d.data(), g.ancho, g.alto, g.ancho * 3, QImage::Format_BGR888).copy();
    }
    r.ms = int(t.elapsed());
    return r;
}

void Obrero::cuadro(const QVideoFrame &original, float umbral, bool conFoto, bool ahorrar)
{
    QVideoFrame f = original;
    Planos p;
    p.ancho = f.width();
    p.alto = f.height();
    const QVideoFrameFormat formato = f.surfaceFormat();
    p.giro = (int(formato.rotation()) + int(f.rotation())) % 360;
    p.espejo = formato.isMirrored() != f.mirrored();
    bool conocido = true, cruzados = false;
    switch (f.pixelFormat()) {
    case QVideoFrameFormat::Format_NV12: p.formato = Planos::Nv12; break;
    case QVideoFrameFormat::Format_NV21: p.formato = Planos::Nv21; break;
    case QVideoFrameFormat::Format_YV12: cruzados = true; [[fallthrough]];
    case QVideoFrameFormat::Format_YUV420P: p.formato = Planos::Yuv420p; break;
    case QVideoFrameFormat::Format_RGBA8888:
    case QVideoFrameFormat::Format_RGBX8888: p.formato = Planos::Rgba; break;
    case QVideoFrameFormat::Format_BGRA8888:
    case QVideoFrameFormat::Format_BGRX8888: p.formato = Planos::Bgra; break;
    default: conocido = false;
    }
    const int planos = p.formato == Planos::Yuv420p ? 3 : p.formato == Planos::Nv12 || p.formato == Planos::Nv21 ? 2 : 1;
    if (!conocido || !f.map(QVideoFrame::ReadOnly) || f.planeCount() < planos) {
        if (f.isMapped())
            f.unmap();
        Resultado r;
        r.sinAcceso = true;
        emit listo(r);
        return;
    }
    for (int i = 0; i < planos; ++i) {
        p.p[i] = f.bits(i);
        p.salto[i] = f.bytesPerLine(i);
    }
    if (cruzados) {
        std::swap(p.p[1], p.p[2]);
        std::swap(p.salto[1], p.salto[2]);
    }
    const Resultado r = mirar(p, umbral, conFoto, ahorrar);
    f.unmap();
    emit listo(r);
}

static Planos deImagen(const QImage &i)   // en Format_RGB888
{
    Planos p;
    p.formato = Planos::Rgb;
    p.ancho = i.width();
    p.alto = i.height();
    p.p[0] = i.constBits();
    p.salto[0] = int(i.bytesPerLine());
    return p;
}

void Obrero::imagen(const QImage &i, float umbral, bool conFoto, bool ahorrar)
{
    const QImage rgb = i.convertToFormat(QImage::Format_RGB888);
    emit listo(mirar(deImagen(rgb), umbral, conFoto, ahorrar));
}

void Obrero::archivo(const QString &ruta, float umbral)
{
    QImageReader lector(ruta);
    lector.setAutoTransform(true);   // las fotos del celular traen el giro aparte
    const QImage rgb = lector.read().convertToFormat(QImage::Format_RGB888);
    Resultado r;
    if (rgb.isNull()) {
        r.error = QStringLiteral("No se pudo abrir la imagen");
    } else {
        const Planos p = deImagen(rgb);
        r.vistos = m_detector.buscar(p, umbral);
        r.vertical = p.ancho < p.alto;
    }
    emit archivoListo(r);
}

void Obrero::guardar(QImage foto, const QRectF &donde, const QString &ruta)
{
    const QFileInfo destino(ruta);
    QDir carpeta = destino.dir();
    carpeta.mkpath(QStringLiteral("."));
    QPainter d(&foto);
    d.setPen(QPen(Qt::red, 4));
    d.drawRect(QRectF(donde.x() * foto.width(), donde.y() * foto.height(),
                      donde.width() * foto.width(), donde.height() * foto.height()));
    d.end();
    if (!foto.save(ruta, "JPG", 85)) {
        qWarning() << "runik-vision-plugin: no se pudo guardar" << ruta;
        return;
    }
    // Quedan las últimas 500
    const QStringList fotos = carpeta.entryList({QStringLiteral("alerta_*.jpg")}, QDir::Files, QDir::Name);
    for (qsizetype i = 0; i < fotos.size() - 500; ++i)
        carpeta.remove(fotos.at(i));
    emit guardado(ruta);
}

// ---------- Vision ----------

// Una imagen de 16:9 que llegó angosta, como las que mandan muchos DVR
static QImage aLoAncho(const QImage &i)
{
    if (i.isNull() || i.width() * 2 >= i.height() * 3)
        return i;
    return i.scaled(i.height() * 16 / 9, i.height(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

Vision::Vision(QObject *parent) : QObject(parent), m_obrero(new Obrero)
{
#if defined(__aarch64__)
    m_modelo = QStringLiteral("preciso");
#else
    m_modelo = QStringLiteral("rapido");
#endif
    m_reloj.start();
    aplicarAvisos();
    m_obrero->moveToThread(&m_hilo);
    connect(&m_hilo, &QThread::finished, m_obrero, &QObject::deleteLater);
    connect(m_obrero, &Obrero::listo, this, &Vision::llegoResultado);
    connect(m_obrero, &Obrero::cargado, this, [this](const QString &e) {
        ponerError(e);
        m_preparado = e.isEmpty();
        emit preparadoChanged();
    });
    connect(m_obrero, &Obrero::archivoListo, this, [this](const Resultado &r) {
        emit archivoListo(aLista(r.vistos, r.vertical),
                          r.error.isEmpty() ? QString::fromStdString(Guia::describir(r.vistos, r.vertical)) : r.error);
    });
    m_hilo.start();
    QMetaObject::invokeMethod(this, [this] { cargar(); }, Qt::QueuedConnection);   // cuando ya tiene su contexto QML
}

Vision::~Vision()
{
    m_hilo.quit();
    m_hilo.wait();
}

void Vision::ponerError(const QString &e)
{
    if (e == m_error)
        return;
    m_error = e;
    if (!e.isEmpty())
        qWarning() << "runik-vision-plugin:" << e;
    emit errorChanged();
}

void Vision::cargar()
{
    // La carpeta del plugin la sabe el objeto "plugins" de Runik
    QString carpeta;
    const QQmlEngine *motor = qmlEngine(this);
    QObject *plugins = motor ? motor->rootContext()->contextProperty(QStringLiteral("plugins")).value<QObject *>() : nullptr;
    if (plugins)
        QMetaObject::invokeMethod(plugins, "carpeta", Q_RETURN_ARG(QString, carpeta),
                                  Q_ARG(QString, QStringLiteral("runik-vision-plugin")));
    const bool rapido = m_modelo == QLatin1String("rapido");
    const QString base = carpeta + (rapido ? QStringLiteral("/modelos/nanodet-ELite1_416") : QStringLiteral("/modelos/nanodet-ELite2_512"));
    m_preparado = false;
    emit preparadoChanged();
    QMetaObject::invokeMethod(m_obrero, [o = m_obrero, base, rapido] {
        o->cargar(base + QStringLiteral(".param"), base + QStringLiteral(".bin"), rapido ? 416 : 512);
    }, Qt::QueuedConnection);
}

void Vision::setModelo(const QString &v)
{
    if (v == m_modelo)
        return;
    m_modelo = v;
    emit modeloChanged();
    cargar();
}

void Vision::setVideoSink(QVideoSink *s)
{
    if (s == m_sink)
        return;
    if (m_sink)
        m_sink->disconnect(this);
    m_sink = s;
    m_porImagen = false;
    if (s)
        connect(s, &QVideoSink::videoFrameChanged, this, &Vision::llegoCuadro);
    reiniciar();
    emit videoSinkChanged();
}

void Vision::setActivo(bool v)
{
    if (v == m_activo)
        return;
    m_activo = v;
    reiniciar();
    emit activoChanged();
}

// Empieza de cero: lo que se seguía ya no vale
void Vision::reiniciar()
{
    ++m_tanda;
    m_seguidor.olvidar();
    m_narrador.empezar();
    m_vigilante.empezar();
    m_vistos.clear();
    m_lista.clear();
    m_movimiento = 0;
    m_mirarHasta = m_reloj.elapsed() + 3000;
    QMetaObject::invokeMethod(m_obrero, [o = m_obrero] { o->olvidar(); }, Qt::QueuedConnection);
    emit objetosChanged();
}

void Vision::llegoCuadro(const QVideoFrame &f)
{
    if (!m_activo || !m_preparado || m_ocupado || !f.isValid())
        return;
    const qint64 ahora = m_reloj.elapsed();
    if (ahora - m_anterior < qint64(1000 / qBound<qreal>(0.2, m_porSegundo, 30)))
        return;
    m_anterior = ahora;
    m_ocupado = true;
    m_tandaPedida = m_tanda;
    const float u = certeza();
    const bool foto = m_vigilar;
    const bool ahorrar = m_ahorrar && ahora > m_mirarHasta;
    if (m_porImagen) {
        const QImage i = f.toImage();   // la placa de video solo se usa en este hilo
        QMetaObject::invokeMethod(m_obrero, [o = m_obrero, i, u, foto, ahorrar] { o->imagen(i, u, foto, ahorrar); }, Qt::QueuedConnection);
    } else {
        QMetaObject::invokeMethod(m_obrero, [o = m_obrero, f, u, foto, ahorrar] { o->cuadro(f, u, foto, ahorrar); }, Qt::QueuedConnection);
    }
}

void Vision::llegoResultado(const Resultado &r)
{
    m_ocupado = false;
    if (r.sinAcceso) {
        m_porImagen = true;
        return;
    }
    if (m_tandaPedida != m_tanda)
        return;
    std::vector<Objeto> vistos = r.vistos;
    if (m_soloHabituales) {
        vistos.erase(std::remove_if(vistos.begin(), vistos.end(), [](const Objeto &o) { return Clases::rara(o.clase); }),
                     vistos.end());
    }
    const qint64 ahora = m_reloj.elapsed();
    if (r.movimiento > 0)
        m_mirarHasta = ahora + 3000;
    m_seguidor.umbral = float(m_umbral);
    m_vistos = m_seguidor.seguir(vistos, ahora);
    m_vertical = r.vertical;
    m_movimiento = r.movimiento;
    m_ms = r.ms;
    m_luz = r.luz;
    m_lista = aLista(m_vistos, m_vertical);

    std::string texto;
    if (m_buscador.clase() >= 0)
        texto = m_buscador.guiar(m_vistos, ahora, m_vertical);
    else if (m_orientar)
        texto = m_narrador.novedades(m_vistos, ahora, m_vertical);
    const std::vector<Objeto> alarmas = m_vigilar ? m_vigilante.revisar(m_vistos, ahora) : std::vector<Objeto>();

    // Los avisos van al final: la app puede cambiar cualquier cosa al recibirlos
    const bool vertical = m_vertical;
    emit objetosChanged();
    if (!texto.empty())
        emit decir(QString::fromStdString(texto));
    for (const Objeto &o : alarmas) {
        const QString nombre = QString::fromUtf8(Clases::de(o.clase).nombre);
        QString ruta;
        if (!m_carpetaFotos.isEmpty() && !r.foto.isNull()) {
            ruta = nombreFoto(nombre);
            QMetaObject::invokeMethod(m_obrero, [ob = m_obrero, f = m_pantallaAncha ? aLoAncho(r.foto) : r.foto, d = QRectF(o.x, o.y, o.ancho, o.alto), ruta] {
                ob->guardar(f, d, ruta);
            }, Qt::QueuedConnection);
        }
        emit alarma(nombre, aLista({o}, vertical).first().toMap(), ruta);
    }
}

QString Vision::nombreFoto(const QString &objeto) const
{
    QString c = m_carpetaFotos;
    if (c.startsWith(QLatin1String("file:")))
        c = QUrl(c).toLocalFile();
    QString n = objeto;
    n.replace(QLatin1Char(' '), QLatin1Char('-'));
    QString donde;   // la etiqueta, con lo que sirve para un nombre de archivo
    for (const QChar l : m_etiqueta)
        donde += l.isLetterOrNumber() ? l : QChar(u'-');
    return c + QStringLiteral("/alerta_") + QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd_HH-mm-ss")) + QLatin1Char('_') + n
           + (donde.isEmpty() ? QString() : QLatin1Char('_') + donde) + QStringLiteral(".jpg");
}

QVariantList Vision::aLista(const std::vector<Objeto> &v, bool vertical) const
{
    static const char *const grupos[] = {"persona", "vehículo", "animal", "vía pública", "mueble", "cosa"};
    static const char *const cercas[] = {"muy cerca", "cerca", "lejos"};
    static const char *const lados[] = {"izquierda", "adelante", "derecha"};
    QVariantList l;
    for (const Objeto &o : v) {
        const Clases::Clase &c = Clases::de(o.clase);
        l.append(QVariantMap{{QStringLiteral("id"), o.id},
                             {QStringLiteral("nombre"), QString::fromUtf8(c.nombre)},
                             {QStringLiteral("grupo"), QString::fromUtf8(grupos[c.grupo])},
                             {QStringLiteral("confianza"), double(o.confianza)},
                             {QStringLiteral("x"), double(o.x)},
                             {QStringLiteral("y"), double(o.y)},
                             {QStringLiteral("ancho"), double(o.ancho)},
                             {QStringLiteral("alto"), double(o.alto)},
                             {QStringLiteral("lado"), QString::fromUtf8(lados[Guia::lado(o)])},
                             {QStringLiteral("cercania"), QString::fromUtf8(cercas[Guia::cercania(o, vertical)])}});
    }
    return l;
}

QString Vision::describir() const
{
    return QString::fromStdString(Guia::describir(m_vistos, m_vertical));
}

QStringList Vision::nombres() const
{
    QStringList l;
    for (size_t i = 0; i < Clases::todas().size(); ++i) {
        const QString n = QString::fromUtf8(Clases::todas()[i].nombre);
        if (!(m_soloHabituales && Clases::rara(int(i))) && !l.contains(n))
            l.append(n);
    }
    return l;
}

void Vision::setOrientar(bool v)
{
    if (v == m_orientar)
        return;
    m_orientar = v;
    m_narrador.empezar();
    emit orientarChanged();
}

void Vision::setBuscar(const QString &nombre)
{
    int clase = -1;
    for (size_t i = 0; i < Clases::todas().size() && clase < 0; ++i) {
        if (QString::fromUtf8(Clases::todas()[i].nombre) == nombre)
            clase = int(i);
    }
    if (clase < 0 && !nombre.isEmpty()) {
        ponerError(QStringLiteral("No conozco ese objeto: ") + nombre);
        return;
    }
    m_buscador.empezar(clase);
    if (nombre == m_buscar)
        return;
    m_buscar = nombre;
    emit buscarChanged();
}

void Vision::setVigilar(bool v)
{
    if (v == m_vigilar)
        return;
    m_vigilar = v;
    m_vigilante.empezar();
    emit vigilarChanged();
}

void Vision::setAvisarPor(const QStringList &v)
{
    if (v == m_avisarPor)
        return;
    m_avisarPor = v;
    aplicarAvisos();
    emit vigilarChanged();
}

// Acepta grupos ("personas", "vehiculos", "animales", "todo") y nombres sueltos ("mochila")
void Vision::aplicarAvisos()
{
    m_vigilante.clases.clear();
    if (m_avisarPor.contains(QStringLiteral("todo")))
        return;
    for (size_t i = 0; i < Clases::todas().size(); ++i) {
        const Clases::Clase &c = Clases::todas()[i];
        if ((c.grupo == Clases::Persona && m_avisarPor.contains(QStringLiteral("personas")))
            || (c.grupo == Clases::Vehiculo && m_avisarPor.contains(QStringLiteral("vehiculos")))
            || (c.grupo == Clases::Animal && m_avisarPor.contains(QStringLiteral("animales")))
            || m_avisarPor.contains(QString::fromUtf8(c.nombre)))
            m_vigilante.clases.insert(int(i));
    }
    if (m_vigilante.clases.empty())
        m_vigilante.clases.insert(-1);   // ninguna: el conjunto vacío quiere decir todas
}

void Vision::setZona(const QRectF &z)
{
    if (z == zona())
        return;
    m_vigilante.zx = float(z.x());
    m_vigilante.zy = float(z.y());
    m_vigilante.zancho = float(z.width());
    m_vigilante.zalto = float(z.height());
    m_vigilante.empezar();
    emit vigilarChanged();
}

void Vision::setSoloEnMovimiento(bool v)
{
    if (v == m_vigilante.soloEnMovimiento)
        return;
    m_vigilante.soloEnMovimiento = v;
    m_vigilante.empezar();
    emit vigilarChanged();
}

// Cada una es [x, y, ancho, alto], de 0 a 1
void Vision::setAreas(const QVariantList &v)
{
    if (v == m_areas)
        return;
    m_areas = v;
    m_vigilante.areas.clear();
    for (const QVariant &a : v) {
        const QVariantList n = a.toList();
        if (n.size() == 4)
            m_vigilante.areas.push_back({n.at(0).toFloat(), n.at(1).toFloat(), n.at(2).toFloat(), n.at(3).toFloat()});
    }
    m_vigilante.empezar();
    emit vigilarChanged();
}

int Vision::camara() const
{
    switch (qApp->checkPermission(QCameraPermission())) {
    case Qt::PermissionStatus::Granted: return 1;
    case Qt::PermissionStatus::Denied: return 2;
    default: return 0;
    }
}

void Vision::pedirCamara()
{
    qApp->requestPermission(QCameraPermission(), this, [this](const QPermission &) { emit camaraChanged(); });
}

void Vision::analizarArchivo(const QString &ruta)
{
    const QString r = ruta.startsWith(QLatin1String("file:")) ? QUrl(ruta).toLocalFile() : ruta;
    const float u = float(m_umbral);
    QMetaObject::invokeMethod(m_obrero, [o = m_obrero, r, u] { o->archivo(r, u); }, Qt::QueuedConnection);
}
