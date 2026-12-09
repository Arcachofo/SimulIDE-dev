include( ../commonplugin.pri )
include( ../hostbuild.pri )

TARGET = stm32

QT += gui widgets

SOURCES = $$files( src/*.cpp, true )
HEADERS = $$files( src/*.h, true )

RESOURCES += resources/stm32.qrc
