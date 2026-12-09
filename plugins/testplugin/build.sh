#!/bin/bash
# Builds the testplugin out-of-source in plugins/testplugin/build.
#   Objects:  build/obj
#   Plugin:   build/bin/libtestplugin.so
#
# Environment:
#   JOBS              parallel make jobs (default: nproc)
#   PLUGIN_HOST_DIR   SimulIDE executable folder (Windows only, passed to qmake)

set -e

PLUGIN_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="$PLUGIN_DIR/build"
JOBS="${JOBS:-$(nproc 2>/dev/null || echo 1)}"

QMAKE_EXTRA=()
if [ -n "$PLUGIN_HOST_DIR" ]; then
    QMAKE_EXTRA+=("PLUGIN_HOST_DIR=$PLUGIN_HOST_DIR")
fi

mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"
qmake "$PLUGIN_DIR/testplugin.pro" "${QMAKE_EXTRA[@]}"
make -j"$JOBS"
