#!/bin/bash
# Builds the xtensa plugin out-of-source in plugins/xtensa/build.
#   Objects:  build/obj
#   Plugin:   build/bin/libxtensa.so
#
# Environment:
#   JOBS              parallel make jobs (default: nproc)

set -e

PLUGIN_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="$PLUGIN_DIR/build_w"
JOBS="${JOBS:-$(nproc 2>/dev/null || echo 6)}"

mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"
x86_64-w64-mingw32.shared-qmake-qt5 "$PLUGIN_DIR/xtensa.pro" 
make -j"$JOBS"
