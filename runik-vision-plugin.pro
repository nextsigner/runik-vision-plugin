# Plugin de reconocimiento de objetos para Runik (se carga en tiempo de ejecución).
# Compilar con el mismo Qt que Runik (6.11.1). Ver README.md
TEMPLATE = lib
CONFIG += plugin c++17 hide_symbols release
CONFIG -= debug debug_and_release
QT = core gui multimedia qml
TARGET = runikvision

!android: error("runik-vision-plugin solo se compila para Android: usar compilar.sh")
isEmpty(NCNN): error("Falta NCNN=carpeta: usar compilar.sh")

HEADERS += src/clases.h src/detector.h src/grabador.h src/guia.h src/imagen.h src/plugin.h src/seguidor.h src/vision.h
SOURCES += src/detector.cpp src/grabador.cpp src/plugin.cpp src/vision.cpp
OTHER_FILES += plugin.json README.md compilar.sh preparar_ncnn.sh main.qml

INCLUDEPATH += $$NCNN/include
LIBS += $$NCNN/lib/libncnn.a -landroid -llog
QMAKE_CXXFLAGS_RELEASE += -O3

# Páginas de 16k (Android 15/16), igual que Runik
QMAKE_LFLAGS += -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384
