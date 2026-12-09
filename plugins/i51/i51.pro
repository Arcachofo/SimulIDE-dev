include( ../commonplugin.pri )
include( ../hostbuild.pri )

TARGET = i51

QT += gui widgets

SOURCES = $$files( src/*.cpp, true )
HEADERS = $$files( src/*.h, true )

RESOURCES += resources/i51.qrc
