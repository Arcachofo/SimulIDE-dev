#!/bin/bash
# Builds every plugin by running plugins/<name>/build.sh.
# Each plugin's output stays in plugins/<name>/build (nothing is copied).
#
# A failing plugin does not stop the others. A summary is printed at the end
# and the script exits 1 if any plugin failed. A plugin folder without a
# build.sh is skipped with a warning.
#
# Usage: plugins/build_plugins.sh [-j N]
# Windows: export PLUGIN_HOST_DIR to the SimulIDE executable folder first.

PLUGINS_DIR="$(cd "$(dirname "$0")" && pwd)"
JOBS="${JOBS:-$(nproc 2>/dev/null || echo 1)}"

if [ "$1" = "-j" ] && [ -n "$2" ]; then JOBS="$2"; fi
export JOBS
export PLUGIN_HOST_DIR

built=()
failed=()
skipped=()

for dir in "$PLUGINS_DIR"/*/; do
    name="$(basename "$dir")"
    script="$dir/build.sh"

    if [ ! -f "$script" ]; then
        echo "WARNING: $name has no build.sh, skipping"
        skipped+=("$name")
        continue
    fi

    echo ""
    echo "******************************************************"
    echo "        Building plugin: $name"
    echo "******************************************************"

    if bash "$script"; then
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
