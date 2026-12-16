#!/bin/bash
# Packages the Windows build (MXE shared Qt) as a portable zip.
#
# Usage: package_win.sh [--no-smoke]
# Input:  $BUILD_WIN/executables/$TARGET_NAME/simulide.exe   (build_app.sh win)
# Output: $DIST_DIR/SimulIDE_<ver>_Win64.zip  (folder SimulIDE_<ver>_Win64/)
#
# Bundles every DLL simulide.exe and the Qt plugins need, resolved
# recursively with objdump from the MXE tree. Qt plugins go next to the exe
# (platforms/, styles/, ...), where Qt finds them without a qt.conf.
# The SimulIDE plugins (avr.dll, stm32.dll...) are installed later by the
# installer and reuse these same DLLs.
#
# Smoke test with wine, if installed (skipped otherwise).

set -euo pipefail
source "$(dirname "$0")/config.sh"
source "$DEPLOY_DIR/pe_deps.sh"

SMOKE=1
[ "${1:-}" = "--no-smoke" ] && SMOKE=0

EXE="$BUILD_WIN/executables/$TARGET_NAME/simulide.exe"
[ -f "$EXE" ] || die "$EXE missing (run build_app.sh win)"

NAME="${TARGET_NAME}_Win64"
WORK="$DIST_DIR/work/win"
PKG="$WORK/$NAME"
rm -rf "$WORK"
mkdir -p "$PKG"

cp "$EXE" "$PKG/"
"$MXE_SHARED/usr/bin/$MXE_HOST-strip" "$PKG/simulide.exe"

# Qt runtime plugins (loaded at runtime, so not visible to objdump)
QT_PLUGINS=(
    platforms/qwindows.dll
    styles/qwindowsvistastyle.dll
    imageformats/qsvg.dll imageformats/qico.dll imageformats/qjpeg.dll imageformats/qgif.dll
    iconengines/qsvgicon.dll
    audio/qtaudio_windows.dll
    mediaservice/dsengine.dll mediaservice/qtmedia_audioengine.dll
)
for p in "${QT_PLUGINS[@]}"; do
    mkdir -p "$PKG/$(dirname "$p")"
    cp "$MXE_QT/plugins/$p" "$PKG/$p"
done

# Copy the DLL closure of the exe and of every Qt plugin into the exe folder
mapfile -t ROOTS < <(find "$PKG" -iname '*.exe' -o -iname '*.dll')
pe_bundle "$PKG" "${ROOTS[@]}"

if [ -n "$EXAMPLES_DIR" ]; then
    [ -d "$EXAMPLES_DIR" ] || die "EXAMPLES_DIR=$EXAMPLES_DIR not found"
    cp -r "$EXAMPLES_DIR" "$PKG/examples"
fi

rm -f "$DIST_DIR/$NAME.zip"
(cd "$WORK" && zip -qr9 "$DIST_DIR/$NAME.zip" "$NAME")
info "Windows package: $DIST_DIR/$NAME.zip ($(find "$PKG" -iname '*.dll' | wc -l) DLLs)"

if [ "$SMOKE" = 1 ]; then
    if command -v wine >/dev/null; then
        info "Smoke test (wine)"
        mkdir -p "$LOG_DIR"
        PFX="$(mktemp -d)"
        set +e
        WINEPREFIX="$PFX" WINEDEBUG=-all QT_QPA_PLATFORM=offscreen \
            timeout 30 wine "$PKG/simulide.exe" > "$LOG_DIR/smoke_win.log" 2>&1
        rc=$?
        set -e
        rm -rf "$PFX"
        [ "$rc" = 0 ] || [ "$rc" = 124 ] || die "wine smoke test failed (exit $rc), see $LOG_DIR/smoke_win.log"
        info "Smoke test passed"
    else
        info "wine not installed: Windows smoke test skipped"
    fi
fi
