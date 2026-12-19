#include "grabador.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMediaFormat>
#include <QPlaybackOptions>
#include <QSize>
#include <QUrl>

static QString aRuta(const QString &s)
{
    return s.startsWith(QLatin1String("file:")) ? QUrl(s).toLocalFile() : s;
}

Grabador::Grabador(QObject *parent) : QObject(parent)
{
    QPlaybackOptions o;
    o.setPlaybackIntent(QPlaybackOptions::PlaybackIntent::LowLatencyStreaming);
    m_video.setPlaybackOptions(o);
    m_video.setVideoSink(&m_sink);
    m_sesion.setVideoFrameInput(&m_entrada);
    m_sesion.setRecorder(&m_grabadora);

    m_espera.setInterval(20000);   // sin imágenes nuevas: se cortó
    m_espera.setSingleShot(true);
    connect(&m_espera, &QTimer::timeout, this, [this] { cortar(QStringLiteral("La cámara dejó de mandar imágenes")); });
    connect(&m_sink, &QVideoSink::videoFrameChanged, this, &Grabador::llegoCuadro);
    connect(&m_video, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString &) {
        cortar(QStringLiteral("No se pudo abrir la cámara para grabar"));
    });
    connect(&m_grabadora, &QMediaRecorder::errorOccurred, this, [this](QMediaRecorder::Error, const QString &e) {
        cortar(QStringLiteral("No se pudo grabar: ") + e);
    });
    connect(&m_grabadora, &QMediaRecorder::recorderStateChanged, this, [this](QMediaRecorder::RecorderState s) {
        if (s != QMediaRecorder::StoppedState || m_estado != Cerrando)
            return;
        poner(Nada);
        emit terminado(m_archivo);
    });
}

Grabador::~Grabador()
{
    disconnect(&m_sink, nullptr, this, nullptr);
    disconnect(&m_video, nullptr, this, nullptr);
    disconnect(&m_grabadora, nullptr, this, nullptr);
    m_grabadora.stop();
    m_video.stop();
}

QString Grabador::estado() const
{
    switch (m_estado) {
    case Abriendo: return QStringLiteral("abriendo");
    case Grabando: return QStringLiteral("grabando");
    case Cerrando: return QStringLiteral("cerrando");
    default: return QString();
    }
}

void Grabador::poner(Estado e)
{
    if (e == m_estado)
        return;
    m_estado = e;
    emit estadoChanged();
}

bool Grabador::grabar(const QString &archivo)
{
    if (m_estado != Nada || m_fuente.isEmpty() || archivo.isEmpty())
        return false;
    m_archivo = aRuta(archivo);
    m_segundos = 0;
    m_ultimo = -1;
    emit segundosChanged();
    poner(Abriendo);
    m_espera.start();
    m_video.setSource(QUrl(m_fuente));
    m_video.play();
    return true;
}

// La grabación empieza con la primera imagen, no al pedirla
void Grabador::llegoCuadro(const QVideoFrame &f)
{
    if (!f.isValid() || (m_estado != Abriendo && m_estado != Grabando))
        return;
    m_espera.start();
    if (m_estado == Abriendo) {
        QDir().mkpath(QFileInfo(m_archivo).path());
        QMediaFormat formato(QMediaFormat::MPEG4);
        formato.setVideoCodec(QMediaFormat::VideoCodec::H264);
        if (!formato.isSupported(QMediaFormat::Encode)) {
            formato.setVideoCodec(QMediaFormat::VideoCodec::Unspecified);
            formato.resolveForEncoding(QMediaFormat::RequiresVideo);
        }
        m_grabadora.setMediaFormat(formato);
        m_grabadora.setQuality(QMediaRecorder::HighQuality);
        QSize medida;                  // vacía: la misma que llega
        if (m_pantallaAncha && f.width() * 2 < f.height() * 3)
            medida = QSize(f.height() * 16 / 9 / 2 * 2, f.height());
        m_grabadora.setVideoResolution(medida);
        m_grabadora.setOutputLocation(QUrl::fromLocalFile(m_archivo));
        m_reloj.start();
        m_grabadora.record();
        if (m_estado != Abriendo)      // avisó un error
            return;
        poner(Grabando);
    }
    // Si el tiempo va para atrás se volvió a conectar: el archivo quedaría roto
    if (f.startTime() >= 0) {
        if (f.startTime() < m_ultimo) {
            detener();
            return;
        }
        m_ultimo = f.startTime();
    }
    m_entrada.sendVideoFrame(f);       // si el celular no da abasto, se pierde ese cuadro
    const int s = int(m_reloj.elapsed() / 1000);
    if (s != m_segundos) {
        m_segundos = s;
        emit segundosChanged();
    }
}

void Grabador::detener()
{
    if (m_estado != Abriendo && m_estado != Grabando)
        return;
    const bool habia = m_estado == Grabando;
    m_espera.stop();
    poner(habia ? Cerrando : Nada);
    m_video.stop();
    m_video.setSource(QUrl());
    if (!habia)
        return;
    if (m_grabadora.recorderState() == QMediaRecorder::StoppedState)
        poner(Nada);
    else
        m_grabadora.stop();            // termina de escribir y avisa con recorderStateChanged
}

void Grabador::cortar(const QString &error)
{
    if (m_estado == Nada)
        return;
    const bool habia = m_segundos > 0;
    if (m_estado == Cerrando)          // ya estaba terminando: que no quede esperando para siempre
        poner(Nada);
    else
        detener();
    if (!habia)
        QFile::remove(m_archivo);
    emit fallo(error);
}

void Grabador::dejarUltimos(const QString &carpeta, const QString &filtro, int cuantos)
{
    QDir d(aRuta(carpeta));
    const QStringList l = d.entryList({filtro}, QDir::Files, QDir::Name);
    for (qsizetype i = 0; i < l.size() - cuantos; ++i)
        d.remove(l.at(i));
}
