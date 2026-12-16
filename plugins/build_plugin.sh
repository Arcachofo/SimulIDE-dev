#!/bin/bash
# Builds one plugin out-of-source.
#
# Usage: plugins/build_plugin.sh <name> [linux|win] [--clean]
#
#   linux (default): plugins/<name>/build    -> build/bin/lib<name>.so
#   win:             plugins/<name>/build_w  -> build_w/bin/<name>.dll
#                    (MXE shared Qt; needs lib/libsimulide.a from the
#                     Windows SimulIDE build, see commonplugin.pri)
#
# Environment:
#   JOBS        parallel make jobs (default: nproc)
#   MXE_SHARED  MXE tree with the shared Qt5 (win only, default /home/user/mxe)
#   QMAKE       qmake to use for linux (default: qmake)

set -e

NAME="$1"
TARGET="${2:-linux}"
CLEAN="${3:-}"

PLUGINS_DIR="$(cd "$(dirname "$0")" && pwd)"
PLUGIN_DIR="$PLUGINS_DIR/$NAME"
JOBS="${JOBS:-$(nproc 2>/dev/null || echo 4)}"

if [ -z "$NAME" ] || [ ! -f "$PLUGIN_DIR/$NAME.pro" ]; then
    echo "Usage: $0 <name> [linux|win] [--clean]   (no plugins/$NAME/$NAME.pro)" >&2
    exit 2
fi

case "$TARGET" in
    linux)
        BUILD_DIR="$PLUGIN_DIR/build"
        QMAKE_BIN="${QMAKE:-qmake}"
        ;;
    win)
        BUILD_DIR="$PLUGIN_DIR/build_w"
        MXE_SHARED="${MXE_SHARED:-/home/user/mxe}"
        export PATH="$MXE_SHARED/usr/bin:$PATH"
        QMAKE_BIN="x86_64-w64-mingw32.shared-qmake-qt5"
        if [ ! -f "$PLUGINS_DIR/../lib/libsimulide.a" ]; then
            echo "ERROR: lib/libsimulide.a missing: build SimulIDE for Windows first." >&2
            exit 1
        fi
        ;;
    *)
        echo "Unknown target '$TARGET' (linux|win)" >&2
        exit 2
        ;;
esac

if ! command -v "$QMAKE_BIN" >/dev/null; then
    echo "ERROR: $QMAKE_BIN not found" >&2
    exit 1
fi

[ "$CLEAN" = "--clean" ] && rm -rf "$BUILD_DIR"
mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"
"$QMAKE_BIN" "$PLUGIN_DIR/$NAME.pro"
make -j"$JOBS"
