#!/bin/bash
# Packages the Linux build as an AppImage with linuxdeploy + linuxdeploy-plugin-qt.
#
# Usage: package_linux.sh [--no-smoke]
# Input:  $BUILD_LINUX/executables/$TARGET_NAME/simulide   (build_app.sh linux)
# Output: $DIST_DIR/SimulIDE_<ver>-x86_64.AppImage
#
# Tools: $TOOLS_DIR/linuxdeploy-x86_64.AppImage and
#        $TOOLS_DIR/linuxdeploy-plugin-qt-x86_64.AppImage (see fetch_tools.sh).
#
# The bundled Qt is the one of $QMAKE, the same Qt the Linux plugins are built
# with: plugins dlopen()ed into the AppImage resolve Qt from the bundled copy
# and the SimulIDE API from the executable (-export-dynamic).

set -euo pipefail
source "$(dirname "$0")/config.sh"

SMOKE=1
[ "${1:-}" = "--no-smoke" ] && SMOKE=0

LINUXDEPLOY="$TOOLS_DIR/linuxdeploy-x86_64.AppImage"
QT_PLUGIN="$TOOLS_DIR/linuxdeploy-plugin-qt-x86_64.AppImage"
[ -x "$LINUXDEPLOY" ] && [ -x "$QT_PLUGIN" ] || die "linuxdeploy tools missing in $TOOLS_DIR (run scripts/deploy/fetch_tools.sh)"

BIN="$BUILD_LINUX/executables/$TARGET_NAME/simulide"
[ -f "$BIN" ] || die "$BIN missing (run build_app.sh linux)"

WORK="$DIST_DIR/work/linux"
APPDIR="$WORK/AppDir"
rm -rf "$WORK"
mkdir -p "$APPDIR/usr/bin" "$APPDIR/usr/share/mime/packages"

cp "$BIN" "$APPDIR/usr/bin/simulide"
cp "$REPO_ROOT/resources/simulide-mime.xml" "$APPDIR/usr/share/mime/packages/simulide.xml"
if [ -n "$EXAMPLES_DIR" ]; then
    [ -d "$EXAMPLES_DIR" ] || die "EXAMPLES_DIR=$EXAMPLES_DIR not found"
    mkdir -p "$APPDIR/usr/share/simulide"
    cp -r "$EXAMPLES_DIR" "$APPDIR/usr/share/simulide/examples"
fi

# The repo .desktop uses Icon=simulide.png; desktop files want the bare name.
sed 's/^Icon=.*/Icon=simulide/' "$REPO_ROOT/resources/simulide.desktop" > "$WORK/simulide.desktop"

# Custom AppRun: exec usr/bin/simulide directly. linuxdeploy's default runs
# it via an "AppRun.wrapped" symlink, and Qt derives the application name
# (so the config dir ~/.local/share/<name>) from argv[0].
cat > "$WORK/AppRun" <<'APPRUN'
#!/bin/sh
this_dir="$(dirname "$(readlink -f "$0")")"
for hook in "$this_dir"/apprun-hooks/*.sh; do
    [ -f "$hook" ] && . "$hook"
done
exec "$this_dir/usr/bin/simulide" "$@"
APPRUN
chmod +x "$WORK/AppRun"

# linuxdeploy-plugin-qt finds the plugin next to linuxdeploy (or on PATH)
export PATH="$TOOLS_DIR:$PATH"
export QMAKE="$(command -v "$QMAKE")"
export APPIMAGE_EXTRACT_AND_RUN=1           # no FUSE needed for the tools
export OUTPUT="$DIST_DIR/${TARGET_NAME}-x86_64.AppImage"
export VERSION="$FULL_VERSION"
# Qt5 multimedia backends are loaded at runtime, not linked: request them explicitly
export EXTRA_QT_PLUGINS="${EXTRA_QT_PLUGINS:-svg;multimedia}"
# offscreen: lets the smoke test (and headless use) run without a display
export EXTRA_PLATFORM_PLUGINS="${EXTRA_PLATFORM_PLUGINS:-libqoffscreen.so}"

info "Creating AppImage (Qt: $("$QMAKE" -query QT_VERSION), glibc of build host: $(ldd --version | head -1 | awk '{print $NF}'))"
rm -f "$OUTPUT"
cd "$WORK"
"$LINUXDEPLOY" --appdir "$APPDIR" \
    --desktop-file "$WORK/simulide.desktop" \
    --icon-file "$REPO_ROOT/resources/icons/simulide.png" \
    --custom-apprun "$WORK/AppRun" \
    --plugin qt \
    --output appimage

[ -f "$OUTPUT" ] || die "linuxdeploy did not produce $OUTPUT"
# Without these plugins SimulIDE runs, but without sound
for d in audio mediaservice; do
    ls "$APPDIR/usr/plugins/$d/"*.so >/dev/null 2>&1 || { rm -f "$OUTPUT"; die "no Qt $d plugins in the AppImage (install libqt5multimedia5-plugins)"; }
done
manifest "linux glibc floor (build host): $(ldd --version | head -1 | awk '{print $NF}')"

if [ "$SMOKE" = 1 ]; then
    # Start it headless with a throwaway HOME so the user's config and
    # installed components are never touched. Still running after the
    # timeout (exit 124) counts as success.
    info "Smoke test"
    mkdir -p "$LOG_DIR"
    TMPHOME="$(mktemp -d)"
    set +e
    HOME="$TMPHOME" XDG_CONFIG_HOME="$TMPHOME/.config" XDG_CACHE_HOME="$TMPHOME/.cache" \
    QT_QPA_PLATFORM=offscreen timeout 15 "$OUTPUT" --appimage-extract-and-run > "$LOG_DIR/smoke_linux.log" 2>&1
    rc=$?
    set -e
    rm -rf "$TMPHOME"
    [ "$rc" = 0 ] || [ "$rc" = 124 ] || die "AppImage smoke test failed (exit $rc), see $LOG_DIR/smoke_linux.log"
    info "Smoke test passed"
fi

info "AppImage: $OUTPUT"
