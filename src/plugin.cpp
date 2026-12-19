#include "plugin.h"
#include "grabador.h"
#include "vision.h"
#include <qqml.h>

bool RunikVisionPlugin::registrar()
{
    qRegisterMetaType<Resultado>();
    // Que Qt decodifique los videos con el procesador. Con la placa, en Android los cuadros de una cámara de red
    // no se pueden leer, solo mostrar. Vale si se carga el plugin antes de abrir el primer video.
    if (qEnvironmentVariableIsEmpty("QT_FFMPEG_DECODING_HW_DEVICE_TYPES"))
        qputenv("QT_FFMPEG_DECODING_HW_DEVICE_TYPES", ",");
    return qmlRegisterType<Vision>("runik.Vision", 1, 0, "Vision") >= 0
           && qmlRegisterType<Grabador>("runik.Vision", 1, 0, "Grabador") >= 0;
}
