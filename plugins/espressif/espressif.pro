include( ../commonplugin.pri )
include( ../hostbuild.pri )

TARGET = espressif

QT += gui widgets

SOURCES = $$files( src/*.cpp, true )
HEADERS = $$files( src/*.h, true )

RESOURCES += resources/espressif.qrc
