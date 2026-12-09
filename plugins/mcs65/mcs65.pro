include( ../commonplugin.pri )
include( ../hostbuild.pri )

TARGET = mcs65

QT += gui widgets

SOURCES = $$files( src/*.cpp, true )
HEADERS = $$files( src/*.h, true )

RESOURCES += resources/mcs65.qrc
