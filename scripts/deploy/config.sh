# Shared settings for the deploy scripts. Sourced, not executed.
# Every value can be overridden from the environment.

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
DEPLOY_DIR="$REPO_ROOT/scripts/deploy"

# Version from SimulIDE.pri (VERSION = "2.1.0", RELEASE = "RC1")
pri_value() { sed -n "s/^$1[[:space:]]*=[[:space:]]*\"\{0,1\}\([^\"]*\)\"\{0,1\}.*/\1/p" "$REPO_ROOT/SimulIDE.pri" | head -1; }
VERSION="${VERSION:-$(pri_value VERSION)}"
RELEASE="${RELEASE:-$(pri_value RELEASE)}"
FULL_VERSION="$VERSION${RELEASE:+-$RELEASE}"
TARGET_NAME="SimulIDE_$FULL_VERSION"          # same as TARGET_NAME in SimulIDE.pri

# Toolchains
MXE_SHARED="${MXE_SHARED:-$HOME/mxe-shared}"                # SimulIDE + plugins (shared Qt)
MXE_QEMU="${MXE_QEMU:-$HOME/mxe-static}"                    # qemu_qt (static, needs slirp/gcrypt)
MXE_HOST="x86_64-w64-mingw32.shared"
MXE_QT="$MXE_SHARED/usr/$MXE_HOST/qt5"
QMAKE="${QMAKE:-qmake}"                                     # Linux qmake
TOOLS_DIR="${TOOLS_DIR:-$HOME/tools}"                       # linuxdeploy*.AppImage

# Sources
QEMU_QT_DIR="${QEMU_QT_DIR:-$REPO_ROOT/qemu_qt}"
[ -d "$QEMU_QT_DIR" ] || QEMU_QT_DIR="$REPO_ROOT/../qemu_qt"
COMPONENTS_DIR="${COMPONENTS_DIR:-$REPO_ROOT/resources/components}"   # catalog template and last published data set zips (not in git)
COMPONENTS_REPO="${COMPONENTS_REPO:-$REPO_ROOT/../components}"        # components repository (sets without plugin, see data_sets.txt)
EXAMPLES_DIR="${EXAMPLES_DIR:-}"     # optional folder copied as examples/ into the releases

# Build and output folders
BUILD_LINUX="${BUILD_LINUX:-$REPO_ROOT/build_dist_L64}"
BUILD_WIN="${BUILD_WIN:-$REPO_ROOT/build_dist_W64}"
DIST_DIR="${DIST_DIR:-$REPO_ROOT/dist/$FULL_VERSION}"
LOG_DIR="$DIST_DIR/logs"

# Version stamp of the plugin sets in components2.txt (yymmddHHMM).
# release.sh creates a new one in each run and saves it in $DIST_DIR/plugin_stamp.
# Scripts run on their own (package_plugins.sh) reuse the saved one, so zips
# and catalog match. Set PLUGIN_STAMP to force a value.
if [ -z "${PLUGIN_STAMP:-}" ]; then
    if [ -f "$DIST_DIR/plugin_stamp" ]; then PLUGIN_STAMP="$(cat "$DIST_DIR/plugin_stamp")"
    else PLUGIN_STAMP="$(date +%y%m%d%H%M)"; fi
fi
save_stamp() { mkdir -p "$DIST_DIR"; echo "$PLUGIN_STAMP" > "$DIST_DIR/plugin_stamp"; }

JOBS="${JOBS:-$(nproc 2>/dev/null || echo 4)}"
export JOBS MXE_SHARED

die()  { echo "ERROR: $*" >&2; exit 1; }
info() { echo "==> $*"; }
need() { command -v "$1" >/dev/null || die "$1 not found${2:+ ($2)}"; }

# Append "key: value" to the release manifest
manifest() { mkdir -p "$DIST_DIR"; echo "$*" >> "$DIST_DIR/manifest.txt"; }
