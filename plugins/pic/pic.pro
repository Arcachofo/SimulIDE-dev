include( ../commonplugin.pri )
include( ../hostbuild.pri )

TARGET = pic

QT += gui widgets

SOURCES = $$files( src/*.cpp, true )
HEADERS = $$files( src/*.h, true )

RESOURCES += resources/pic.qrc
