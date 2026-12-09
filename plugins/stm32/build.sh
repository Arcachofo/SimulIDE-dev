#!/bin/bash
# Builds the stm32 plugin out-of-source in plugins/stm32/build.
#   Objects:  build/obj
#   Plugin:   build/bin/libstm32.so
#
# Environment:
#   JOBS              parallel make jobs (default: nproc)
#   PLUGIN_HOST_DIR   SimulIDE executable folder (Windows only, passed to qmake)

set -e

PLUGIN_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="$PLUGIN_DIR/build"
JOBS="${JOBS:-$(nproc 2>/dev/null || echo 6)}"

mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"
qmake "$PLUGIN_DIR/stm32.pro"
make -j"$JOBS"
