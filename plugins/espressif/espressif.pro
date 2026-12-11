include( ../commonplugin.pri )
include( ../hostbuild.pri )

TARGET = espressif

QT += gui widgets

INCLUDEPATH += $$PWD/src \
               $$PWD/src/esp32 \
               $$PWD/src/esp32c3 \
               $$PWD/src/esp32s3 \
               $$PWD/src/esp8266

SOURCES = $$files( src/*.cpp, true )
HEADERS = $$files( src/*.h, true )

RESOURCES += resources/espressif.qrc
