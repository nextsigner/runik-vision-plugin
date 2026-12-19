#include "plugin.h"
#include "vision.h"
#include <qqml.h>

bool RunikVisionPlugin::registrar()
{
    qRegisterMetaType<Resultado>();
    return qmlRegisterType<Vision>("runik.Vision", 1, 0, "Vision") >= 0;
}
