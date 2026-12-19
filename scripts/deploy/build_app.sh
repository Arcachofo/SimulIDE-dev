#!/bin/bash
# Builds the SimulIDE executable out-of-source.
#
# Usage: build_app.sh <linux|win> [--clean]
#   linux: $BUILD_LINUX (build_dist_L64), system qmake
#   win:   $BUILD_WIN   (build_dist_W64), MXE shared Qt; also writes
#          lib/libsimulide.a, the import library the Windows plugins link.
#
# Output: <build dir>/executables/SimulIDE_<VERSION>-<RELEASE>/simulide[.exe]

set -euo pipefail
source "$(dirname "$0")/config.sh"

TARGET="${1:-}"
CLEAN="${2:-}"

case "$TARGET" in
    linux) BDIR="$BUILD_LINUX"; QMAKE_BIN="$QMAKE"; EXE=simulide ;;
    win)   BDIR="$BUILD_WIN"
           export PATH="$MXE_SHARED/usr/bin:$PATH"
           QMAKE_BIN="x86_64-w64-mingw32.shared-qmake-qt5"; EXE=simulide.exe
           rm -f "$REPO_ROOT/lib/libsimulide.a" ;;   # never link plugins against a stale one
    *) die "usage: $0 <linux|win> [--clean]" ;;
esac
need "$QMAKE_BIN"

[ "$CLEAN" = "--clean" ] && rm -rf "$BDIR"
mkdir -p "$BDIR"

# Same one-liner as build_XX/SimulIDE_Build.pro, but placed one level below the repo
printf 'BUILD_DIR = $$PWD\n\ninclude(%s/SimulIDE.pri)\n' "$REPO_ROOT" > "$BDIR/SimulIDE_Build.pro"

info "Building $TARGET_NAME for $TARGET in $BDIR"
cd "$BDIR"
"$QMAKE_BIN" SimulIDE_Build.pro
make -j"$JOBS"

OUT="$BDIR/executables/$TARGET_NAME/$EXE"
[ -f "$OUT" ] || die "build finished but $OUT is missing"
[ "$TARGET" = win ] && { [ -f "$REPO_ROOT/lib/libsimulide.a" ] || die "lib/libsimulide.a not produced"; }

manifest "simulide $TARGET: $(git -C "$REPO_ROOT" rev-parse --short HEAD)$( [ -n "$(git -C "$REPO_ROOT" status --porcelain --untracked-files=no)" ] && echo -dirty ) Qt $("$QMAKE_BIN" -query QT_VERSION)"
info "Built $OUT"
