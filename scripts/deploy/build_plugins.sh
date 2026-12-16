#!/bin/bash
# Builds all release plugins (clean) for one target.
# Usage: build_plugins.sh <linux|win>
# Windows plugins link lib/libsimulide.a: run build_app.sh win first.
set -euo pipefail
source "$(dirname "$0")/config.sh"

TARGET="${1:-}"
case "$TARGET" in linux|win) ;; *) die "usage: $0 <linux|win>" ;; esac
[ "$TARGET" = win ] && { [ -f "$REPO_ROOT/lib/libsimulide.a" ] || die "lib/libsimulide.a missing: run build_app.sh win first"; }
[ "$TARGET" = linux ] && export QMAKE

bash "$REPO_ROOT/plugins/build_plugins.sh" --target "$TARGET" --clean --release -j "$JOBS"
