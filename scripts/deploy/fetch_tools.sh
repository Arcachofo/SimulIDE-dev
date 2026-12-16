#!/bin/bash
# Downloads linuxdeploy and linuxdeploy-plugin-qt (continuous builds) into $TOOLS_DIR.
set -euo pipefail
source "$(dirname "$0")/config.sh"
need curl
mkdir -p "$TOOLS_DIR"
BASE=https://github.com/linuxdeploy
for t in linuxdeploy linuxdeploy-plugin-qt; do
    f="$TOOLS_DIR/$t-x86_64.AppImage"
    if [ -x "$f" ]; then info "$f already present"; continue; fi
    info "Downloading $t"
    curl -fsSL --retry 3 -o "$f.part" "$BASE/$t/releases/download/continuous/$t-x86_64.AppImage"
    mv "$f.part" "$f"
    chmod +x "$f"
done
