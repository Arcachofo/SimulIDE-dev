#!/bin/bash
# Builds the qemu_qt fork (qemu-system-arm/xtensa/riscv32).
#
# Usage: build_qemu.sh <linux|win> [--clean] [--allow-dirty]
#   linux: $QEMU_QT_DIR/build    (system Qt/gcc, glib, slirp, gcrypt...)
#   win:   $QEMU_QT_DIR/build_w  (qemu_qt/build_w.sh with MXE_ROOT=$MXE_QEMU, always clean)
#
# Refuses a qemu_qt worktree with uncommitted changes unless --allow-dirty,
# so the binaries embedded in the plugins always match a commit.

set -euo pipefail
source "$(dirname "$0")/config.sh"

TARGET="${1:-}"; shift || true
CLEAN=0; ALLOW_DIRTY=0
for a in "$@"; do
    case "$a" in
        --clean) CLEAN=1 ;;
        --allow-dirty) ALLOW_DIRTY=1 ;;
        *) die "unknown option $a" ;;
    esac
done

[ -f "$QEMU_QT_DIR/qemu_simulide_qt.pro" ] || die "qemu_qt not found at $QEMU_QT_DIR (set QEMU_QT_DIR)"

if git -C "$QEMU_QT_DIR" rev-parse --git-dir >/dev/null 2>&1; then
    COMMIT="$(git -C "$QEMU_QT_DIR" rev-parse --short HEAD)"
    DIRTY="$(git -C "$QEMU_QT_DIR" status --porcelain --untracked-files=no | wc -l)"
    if [ "$DIRTY" -gt 0 ]; then
        [ "$ALLOW_DIRTY" = 1 ] || die "qemu_qt has $DIRTY uncommitted change(s); commit them or pass --allow-dirty"
        COMMIT="$COMMIT-dirty"
    fi
else
    COMMIT="unknown"
fi

case "$TARGET" in
    linux)
        info "Building qemu_qt for Linux @ $COMMIT"
        [ "$CLEAN" = 1 ] && rm -rf "$QEMU_QT_DIR/build"
        mkdir -p "$QEMU_QT_DIR/build"
        cd "$QEMU_QT_DIR/build"
        "$QMAKE" ../qemu_simulide_qt.pro
        make -j"$JOBS"
        for a in arm xtensa riscv32; do
            [ -f "app-$a/qemu-system-$a" ] || die "missing build/app-$a/qemu-system-$a"
        done
        manifest "qemu_qt linux: $COMMIT"
        ;;
    win)
        info "Building qemu_qt for Windows @ $COMMIT (MXE: $MXE_QEMU)"
        MXE_ROOT="$MXE_QEMU" bash "$QEMU_QT_DIR/build_w.sh"
        for a in arm xtensa riscv32; do
            [ -f "$QEMU_QT_DIR/build_w/app-$a/release/qemu-system-$a.exe" ] || die "missing build_w/app-$a/release/qemu-system-$a.exe"
        done
        manifest "qemu_qt win: $COMMIT"
        ;;
    *) die "usage: $0 <linux|win> [--clean] [--allow-dirty]" ;;
esac
