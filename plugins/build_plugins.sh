#!/bin/bash
# Builds every plugin with plugins/build_plugin.sh.
# Each plugin's output stays in plugins/<name>/build (linux) or
# plugins/<name>/build_w (win); nothing is copied.
#
# A failing plugin does not stop the others. A summary is printed at the end
# and the script exits 1 if any plugin failed.
#
# Usage: plugins/build_plugins.sh [--target linux|win] [--clean] [--release] [-j N]
#   --release   skip development plugins (testplugin)
#   --clean     remove each plugin's build dir first

PLUGINS_DIR="$(cd "$(dirname "$0")" && pwd)"
JOBS="${JOBS:-$(nproc 2>/dev/null || echo 1)}"
TARGET=linux
CLEAN=""
RELEASE=0
SKIP_RELEASE="testplugin"

while [ $# -gt 0 ]; do
    case "$1" in
        --target) TARGET="$2"; shift ;;
        --clean)  CLEAN="--clean" ;;
        --release) RELEASE=1 ;;
        -j) JOBS="$2"; shift ;;
        *) echo "Unknown option $1" >&2; exit 2 ;;
    esac
    shift
done
export JOBS

built=()
failed=()
skipped=()

for dir in "$PLUGINS_DIR"/*/; do
    name="$(basename "$dir")"

    if [ ! -f "$dir/$name.pro" ]; then
        continue
    fi
    if [ "$RELEASE" = 1 ] && [[ " $SKIP_RELEASE " == *" $name "* ]]; then
        skipped+=("$name")
        continue
    fi

    echo ""
    echo "******************************************************"
    echo "        Building plugin: $name ($TARGET)"
    echo "******************************************************"

    if bash "$PLUGINS_DIR/build_plugin.sh" "$name" "$TARGET" $CLEAN; then
        built+=("$name")
    else
        echo "ERROR: plugin $name failed to build"
        failed+=("$name")
    fi
done

echo ""
echo "******************************************************"
echo "Built:   ${#built[@]} ${built[*]}"
echo "Skipped: ${#skipped[@]} ${skipped[*]}"
echo "Failed:  ${#failed[@]} ${failed[*]}"
echo "******************************************************"

[ "${#failed[@]}" -eq 0 ]
