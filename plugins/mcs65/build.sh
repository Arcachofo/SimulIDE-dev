#!/bin/bash
# Builds the mcs65 plugin out-of-source in plugins/mcs65/build.
#   Objects:  build/obj
#   Plugin:   build/bin/libmcs65.so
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
qmake "$PLUGIN_DIR/mcs65.pro"
make -j"$JOBS"
