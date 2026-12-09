#!/bin/bash
# Builds the espressif plugin out-of-source in plugins/espressif/build.
#   Objects:  build/obj
#   Plugin:   build/bin/libespressif.so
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
qmake "$PLUGIN_DIR/espressif.pro"
make -j"$JOBS"
