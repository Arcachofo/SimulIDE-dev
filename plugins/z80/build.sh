#!/bin/bash
# Builds the z80 plugin out-of-source in plugins/z80/build.
#   Objects:  build/obj
#   Plugin:   build/bin/libz80.so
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
qmake "$PLUGIN_DIR/z80.pro"
make -j"$JOBS"
