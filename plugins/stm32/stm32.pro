include( ../commonplugin.pri )
include( ../hostbuild.pri )

TARGET = stm32

QT += gui widgets

SOURCES = $$files( src/*.cpp, true )
HEADERS = $$files( src/*.h, true )

RESOURCES += resources/stm32.qrc

# The embedded QEMU binary is platform-specific (selected by alias in the .qrc files)
win32 {
    RESOURCES += resources/qemu_win.qrc
} else {
    RESOURCES += resources/qemu_linux.qrc
}
