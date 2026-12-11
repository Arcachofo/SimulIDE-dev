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

# The embedded QEMU binaries are platform-specific (selected by alias in the .qrc files)
win32 {
    RESOURCES += resources/qemu_win.qrc
} else {
    RESOURCES += resources/qemu_linux.qrc
}
