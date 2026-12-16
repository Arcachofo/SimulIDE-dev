#!/bin/bash
# Stage the QEMU fork binaries into the stm32/espressif plugin resources.
#
# Usage: scripts/stage-qemu.sh [--target linux|win]     (default: linux)
#   linux: <build>/app-<arch>/qemu-system-<arch>          -> resources/bin/linux/
#   win:   <build_w>/app-<arch>/release/qemu-system-<arch>.exe -> resources/bin/win/
#          (no sim2_pending bootstrap for win)
#
# Manual helper only: it does NOT build qemu_qt. Build qemu_qt yourself
# (qmake qemu_simulide_qt.pro in its build/ dir), run this script, then
# rebuild the plugins so rcc embeds the new binaries.
#
# Source search order, per binary:
#   1. $QEMU_QT_BUILD_DIR/app-<arch>/qemu-system-<arch>
#   2. $QEMU_QT_DIR/build/app-<arch>/...   (sibling checkout of this repo)
#   3. ../qemu_qt/build/app-<arch>/...     (sibling of this repo root)
#   4. ./qemu_qt/build/app-<arch>/...      (legacy nested checkout)
#   5. sim2_pending bootstrap binaries (see SIM2_PENDING_PLUGINS below)
#
# Staged binaries are stripped, verified to be SimulIDE-fork builds
# (simuliface arena strings) and reported with their SHA256.
# They are gitignored: never commit qemu-system-* files from resources/bin.

set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"

TARGET=linux
if [ "${1:-}" = "--target" ]; then TARGET="${2:-}"; fi
case "$TARGET" in
    linux) BUILD_SUB=build;   APP_SUB="";         EXE="";     STRIP=strip ;;
    win)   BUILD_SUB=build_w; APP_SUB="/release"; EXE=".exe"
           MXE_SHARED="${MXE_SHARED:-/home/user/mxe}"
           STRIP="$MXE_SHARED/usr/bin/x86_64-w64-mingw32.shared-strip" ;;
    *) echo "Usage: $0 [--target linux|win]" >&2; exit 2 ;;
esac
PENDING_PLUGINS="${SIM2_PENDING_PLUGINS:-$REPO_ROOT/../../sim2_pending/simulide_plugins/plugins}"

declare -a BUILD_DIRS=()
[ -n "${QEMU_QT_BUILD_DIR:-}" ] && BUILD_DIRS+=("$QEMU_QT_BUILD_DIR")
[ -n "${QEMU_QT_DIR:-}" ] && BUILD_DIRS+=("$QEMU_QT_DIR/$BUILD_SUB" "$QEMU_QT_DIR")
BUILD_DIRS+=("$REPO_ROOT/../qemu_qt/$BUILD_SUB" "$REPO_ROOT/qemu_qt/$BUILD_SUB")

stage_one() {
    local name="$1" src="$2" dest="$3"
    if ! grep -a -q "arena mapped" "$src"; then
        echo "ERROR: $src does not look like a SimulIDE QEMU fork binary (no simuliface arena), refusing to stage." >&2
        exit 1
    fi
    mkdir -p "$(dirname "$dest")"
    cp -f "$src" "$dest"
    "$STRIP" "$dest" 2>/dev/null || echo "WARNING: strip failed for $dest (kept unstripped)" >&2
    chmod +x "$dest"
    echo "staged $name <- $src"
    sha256sum "$dest" | sed 's|\(.*\) .*|\1  '"$dest"'|'
}

find_in_builds() { # <app-dir> <binary> -> path or empty
    local cand
    for cand in "${BUILD_DIRS[@]}"; do
        if [ -f "$cand/$1$APP_SUB/$2" ]; then echo "$cand/$1$APP_SUB/$2"; return 0; fi
        if [ -f "$cand/$1" ] && [ "$(basename "$cand/$1")" = "$2" ]; then echo "$cand/$1"; return 0; fi
    done
}

# provenance line for a qemu_qt build dir, if it is a git checkout
report_provenance() {
    local src="$1" repo=""
    case "$src" in
        */app-arm/*|*/app-xtensa/*|*/app-riscv32/*) repo="$(dirname "${src%%/app-*}")" ;;
    esac
    if [ -n "$repo" ] && git -C "$repo" rev-parse --git-dir >/dev/null 2>&1; then
        echo "qemu_qt source: $repo @ $(git -C "$repo" rev-parse --short HEAD)"
        local dirty
        dirty="$(git -C "$repo" status --porcelain | wc -l)"
        [ "$dirty" -gt 0 ] && echo "WARNING: qemu_qt worktree has $dirty uncommitted change(s); staged binary may not match HEAD."
    fi
    return 0
}

STM32_DEST="$REPO_ROOT/plugins/stm32/resources/bin/$TARGET/qemu-system-arm$EXE"
XTENSA_DEST="$REPO_ROOT/plugins/espressif/resources/bin/$TARGET/qemu-system-xtensa$EXE"
RISCV_DEST="$REPO_ROOT/plugins/espressif/resources/bin/$TARGET/qemu-system-riscv32$EXE"

# sim2_pending bootstrap binaries exist for Linux only
[ "$TARGET" = win ] && PENDING_PLUGINS="/nonexistent"

fail=0
src="$(find_in_builds app-arm qemu-system-arm$EXE)"
if [ -z "$src" ]; then
    src="$PENDING_PLUGINS/stm32/resources/bin/qemu-system-arm"
    [ -f "$src" ] && echo "BOOTSTRAP: qemu-system-arm from sim2_pending ($src)"
fi
if [ -f "$src" ]; then stage_one arm "$src" "$STM32_DEST"; report_provenance "$src"; else echo "MISSING: qemu-system-arm (build qemu_qt or set SIM2_PENDING_PLUGINS)"; fail=1; fi

src="$(find_in_builds app-xtensa qemu-system-xtensa$EXE)"
if [ -z "$src" ]; then
    src="$PENDING_PLUGINS/xtensa/resources/bin/qemu-system-xtensa"
    [ -f "$src" ] && echo "BOOTSTRAP: qemu-system-xtensa from sim2_pending ($src)"
fi
if [ -f "$src" ]; then stage_one xtensa "$src" "$XTENSA_DEST"; report_provenance "$src"; else echo "MISSING: qemu-system-xtensa (build qemu_qt or set SIM2_PENDING_PLUGINS)"; fail=1; fi

src="$(find_in_builds app-riscv32 qemu-system-riscv32$EXE)"
if [ -z "$src" ]; then
    src="$PENDING_PLUGINS/xtensa/resources/bin/qemu-system-riscv32"
    [ -f "$src" ] && echo "BOOTSTRAP: qemu-system-riscv32 from sim2_pending ($src)"
fi
if [ -f "$src" ]; then stage_one riscv32 "$src" "$RISCV_DEST"; report_provenance "$src"; else echo "MISSING: qemu-system-riscv32 (build qemu_qt or set SIM2_PENDING_PLUGINS)"; fail=1; fi

[ "$fail" = 0 ] && echo "Done. Rebuild the stm32/espressif plugins so rcc embeds the staged binaries."
exit "$fail"
