# Settings for plugins built against the host SimulIDE sources (e.g. stm32).
# Include from the plugin .pro, after commonplugin.pri.
#
# Keep the include paths and compiler flags in sync with SimulIDE.pri.
# The plugin and the host must be built with the same compiler, Qt and flags.

INCLUDEPATH += \
    $$PWD/../src \
    $$PWD/../src/components \
    $$PWD/../src/components/active \
    $$PWD/../src/components/connectors \
    $$PWD/../src/components/graphical \
    $$PWD/../src/components/logic \
    $$PWD/../src/components/meters \
    $$PWD/../src/components/micro \
    $$PWD/../src/components/other \
    $$PWD/../src/components/other/truthtable \
    $$PWD/../src/components/outputs \
    $$PWD/../src/components/outputs/displays \
    $$PWD/../src/components/outputs/leds \
    $$PWD/../src/components/outputs/motors \
    $$PWD/../src/components/passive \
    $$PWD/../src/components/passive/reactive \
    $$PWD/../src/components/passive/resistors \
    $$PWD/../src/components/passive/resist_sensors \
    $$PWD/../src/components/sources \
    $$PWD/../src/components/subcircuits \
    $$PWD/../src/components/switches \
    $$PWD/../src/gui \
    $$PWD/../src/plugins \
    $$PWD/../src/gui/appdialogs \
    $$PWD/../src/gui/circuitwidget \
    $$PWD/../src/gui/componentlist \
    $$PWD/../src/gui/dataplotwidget \
    $$PWD/../src/gui/editorwidget \
    $$PWD/../src/gui/editorwidget/debuggers \
    $$PWD/../src/gui/editorwidget/dialogs \
    $$PWD/../src/gui/filebrowser \
    $$PWD/../src/gui/memory \
    $$PWD/../src/gui/properties \
    $$PWD/../src/gui/serial \
    $$PWD/../src/gui/testing \
    $$PWD/../src/simulator \
    $$PWD/../src/simulator/elements \
    $$PWD/../src/simulator/elements/active \
    $$PWD/../src/simulator/elements/outputs \
    $$PWD/../src/simulator/elements/passive \
    $$PWD/../src/microsim \
    $$PWD/../src/microsim/cores \
    $$PWD/../src/microsim/cores/scripted \
    $$PWD/../src/microsim/cores/qemu \
    $$PWD/../src/microsim/modules \
    $$PWD/../src/microsim/modules/memory \
    $$PWD/../src/microsim/modules/usart \
    $$PWD/../src/microsim/modules/onewire \
    $$PWD/../src/microsim/modules/twi \
    $$PWD/../src/microsim/modules/tcp \
    $$PWD/../src/microsim/modules/spi \
    $$PWD/../src/microsim/modules/script \
    $$PWD/../src/angel/include \
    $$PWD/../src/angel/src

# Same flags as SimulIDE.pri (later -O flags override the qmake default -O2)
QMAKE_CXXFLAGS += -Wno-unused-parameter
QMAKE_CXXFLAGS += -Wno-implicit-fallthrough
QMAKE_CXXFLAGS += -fno-strict-aliasing
QMAKE_CXXFLAGS += -Wno-cast-function-type
QMAKE_CXXFLAGS += -Wno-deprecated-copy
QMAKE_CXXFLAGS += -Wno-invalid-offsetof
QMAKE_CXXFLAGS += -Ofast
