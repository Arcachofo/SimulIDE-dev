#!/bin/bash
# Builds and packages a SimulIDE release: qemu_qt, SimulIDE, plugins.
#
# Usage: scripts/deploy/release.sh [--linux] [--win] [options]
#   (no platform given = both)
# Options:
#   --skip-qemu     don't build/stage qemu_qt; use the binaries already staged
#                   in plugins/*/resources/bin/<os>/
#   --allow-dirty   accept SimulIDE, qemu_qt and components worktrees with uncommitted changes
#   --incremental   don't clean the SimulIDE build dirs (faster, not for releases)
#   --no-smoke      skip the launch tests
#
# Output in dist/<VERSION>-<RELEASE>/ (see config.sh):
#   SimulIDE_<ver>-x86_64.AppImage      Linux
#   SimulIDE_<ver>_Win64.zip            Windows (shared Qt, DLLs bundled)
#   components/{linux,windows}/<Set>.zip, components/components2.txt, components/info/
#   manifest.txt                        commits, Qt versions, SHA256 of every artifact
#   logs/<step>.log
#
# Order matters on Windows: the app build writes lib/libsimulide.a, which the
# plugins link against.

set -euo pipefail

# New plugin sets version for each release run, unless set from the environment.
# Must be set before config.sh, which would reuse the one saved in the dist folder.
PLUGIN_STAMP="${PLUGIN_STAMP:-$(date +%y%m%d%H%M)}"
source "$(dirname "$0")/config.sh"

DO_LINUX=0; DO_WIN=0; SKIP_QEMU=0; ALLOW_DIRTY=""; CLEAN="--clean"; SMOKE=""
for a in "$@"; do
    case "$a" in
        --linux) DO_LINUX=1 ;;
        --win) DO_WIN=1 ;;
        --skip-qemu) SKIP_QEMU=1 ;;
        --allow-dirty) ALLOW_DIRTY="--allow-dirty" ;;
        --incremental) CLEAN="" ;;
        --no-smoke) SMOKE="--no-smoke" ;;
        -h|--help) sed -n '2,22p' "$0"; exit 0 ;;
        *) die "unknown option $a (see --help)" ;;
    esac
done
[ "$DO_LINUX" = 0 ] && [ "$DO_WIN" = 0 ] && { DO_LINUX=1; DO_WIN=1; }

# Checks that would make a wrong release: before building anything
if [ -z "$ALLOW_DIRTY" ]; then
    for r in "$REPO_ROOT" "$COMPONENTS_REPO"; do
        [ -z "$(git -C "$r" status --porcelain --untracked-files=no)" ] || die "$r has uncommitted changes; commit them or pass --allow-dirty"
    done
fi
bash "$DEPLOY_DIR/package_plugins.sh" check

mkdir -p "$LOG_DIR"
export PLUGIN_STAMP
save_stamp
STEP=0

step() { # <name> <command...>   runs a step, logs it, stops the release on failure
    local name="$1"; shift
    STEP=$((STEP+1))
    local log="$LOG_DIR/$(printf '%02d' $STEP)-$name.log"
    local t0=$SECONDS
    printf '\n[%02d] %-28s' "$STEP" "$name"
    if "$@" > "$log" 2>&1; then
        echo "ok ($((SECONDS-t0))s)"
    else
        echo "FAILED"
        echo "---- last lines of $log ----"
        tail -n 30 "$log"
        exit 1
    fi
}

check_staged() { # <linux|win>
    local os="$1" ext=""; [ "$os" = win ] && ext=".exe"
    local f
    for f in stm32/resources/bin/$os/qemu-system-arm$ext \
             espressif/resources/bin/$os/qemu-system-xtensa$ext \
             espressif/resources/bin/$os/qemu-system-riscv32$ext; do
        [ -f "$REPO_ROOT/plugins/$f" ] || { echo "missing plugins/$f"; return 1; }
        echo "plugins/$f $(sha256sum "$REPO_ROOT/plugins/$f" | cut -c1-16)"
    done
}

rm -f "$DIST_DIR/manifest.txt"
manifest "SimulIDE $FULL_VERSION release, built $(date -Iseconds) on $(uname -n)"
manifest "plugin sets stamp: $PLUGIN_STAMP"
echo "Release $FULL_VERSION -> $DIST_DIR  (linux=$DO_LINUX win=$DO_WIN)"

D="$DEPLOY_DIR"
if [ "$DO_LINUX" = 1 ]; then
    if [ "$SKIP_QEMU" = 0 ]; then
        step qemu-linux       bash "$D/build_qemu.sh" linux $ALLOW_DIRTY
        step stage-qemu-linux bash "$REPO_ROOT/scripts/stage-qemu.sh" --target linux
    fi
    step check-qemu-linux     check_staged linux
    step app-linux            bash "$D/build_app.sh" linux $CLEAN
    step plugins-linux        bash "$D/build_plugins.sh" linux
    step appimage             bash "$D/package_linux.sh" $SMOKE
    step plugin-sets-linux    bash "$D/package_plugins.sh" linux
fi

if [ "$DO_WIN" = 1 ]; then
    if [ "$SKIP_QEMU" = 0 ]; then
        step qemu-win         bash "$D/build_qemu.sh" win $ALLOW_DIRTY
        step stage-qemu-win   bash "$REPO_ROOT/scripts/stage-qemu.sh" --target win
    fi
    step check-qemu-win       check_staged win
    step app-win              bash "$D/build_app.sh" win $CLEAN
    step plugins-win          bash "$D/build_plugins.sh" win
    step win-zip              bash "$D/package_win.sh" $SMOKE
    step plugin-sets-win      bash "$D/package_plugins.sh" win
fi

step data-sets                bash "$D/package_plugins.sh" data
step catalog                  bash "$D/package_plugins.sh" catalog

manifest ""
manifest "SHA256:"
(cd "$DIST_DIR" && find . -maxdepth 3 -type f \( -name '*.AppImage' -o -name '*.zip' -o -name 'components2.txt' \) \
    -not -path './work/*' | sort | xargs sha256sum) >> "$DIST_DIR/manifest.txt"

echo
echo "Done: $DIST_DIR"
cat "$DIST_DIR/manifest.txt"
