#!/bin/bash
# Packages the built plugins as installer component sets.
#
# Usage:
#   package_plugins.sh linux    plugins/<p>/build/bin/lib<p>.so -> $DIST_DIR/components/linux/<Set>.zip
#   package_plugins.sh win      plugins/<p>/build_w/bin/<p>.dll -> $DIST_DIR/components/windows/<Set>.zip
#   package_plugins.sh data     sets without plugin (data_sets.txt) -> both OS folders
#   package_plugins.sh check    check that the catalog template and the data sets are there
#   package_plugins.sh catalog  $DIST_DIR/components/components2.txt + info/<Set>.txt
#
# Plugin -> set mapping: scripts/deploy/plugin_sets.txt
# Zip layout: <Set>/<plugin binary>, extracted by the installer to
# <config>/components2/<Set>/, where ComponentList loads the plugin.
# plugins/<p>/resources/<Set>/examples/, if present, is added as <Set>/examples/.
#
# Data sets: if the content is the same as in $COMPONENTS_DIR/<Set>.zip (the last
# published one), that zip and its version are kept, so users are not offered
# an update without changes. If not, a new zip is made, with version $PLUGIN_STAMP.
#
# The catalog starts from $COMPONENTS_DIR/components2.txt and gets the new
# versions: all the plugin sets with a zip for at least one OS, and the data
# sets that changed. Use the same
# PLUGIN_STAMP for both OS packages of a release (release.sh does).

set -euo pipefail
source "$(dirname "$0")/config.sh"

MODE="${1:-}"
COMP_DIR="$DIST_DIR/components"
SETS_FILE="$DEPLOY_DIR/plugin_sets.txt"
TEMPLATE="$COMPONENTS_DIR/components2.txt"
CHANGED_FILE="$DIST_DIR/work/data_sets_changed.txt"

read_sets() { grep -v '^\s*#' "$SETS_FILE" | grep -v '^\s*$'; }

read_data_sets() { # lines "set;folder"
    grep -v '^\s*#' "$DEPLOY_DIR/data_sets.txt" | grep -v '^\s*$' \
        | sed "s|;REPO/|;$COMPONENTS_REPO/|; s|;SETS/|;$COMPONENTS_DIR/|"
}

check_inputs() {
    [ -f "$TEMPLATE" ] || die "$TEMPLATE missing: the catalog would lose the sets without plugin (set COMPONENTS_DIR)"
    local set dir
    while IFS=';' read -r set dir; do
        ls "$dir"/*.xml >/dev/null 2>&1 || die "set $set: no .xml in $dir (set COMPONENTS_DIR or COMPONENTS_REPO)"
        grep -q "^$set;" "$TEMPLATE" || die "set $set is not in $TEMPLATE"
    done < <(read_data_sets)
}

package_data() {
    check_inputs
    mkdir -p "$COMP_DIR/linux" "$COMP_DIR/windows" "$DIST_DIR/work"
    save_stamp
    : > "$CHANGED_FILE"
    local set dir old
    while IFS=';' read -r set dir; do
        old="$COMPONENTS_DIR/$set.zip"
        if python3 -I "$DEPLOY_DIR/same_set.py" "$old" "$dir"; then
            cp "$old" "$COMP_DIR/linux/$set.zip"
            info "$set.zip: no changes, version kept"
        else
            rm -f "$COMP_DIR/linux/$set.zip"
            (cd "$(dirname "$dir")" && zip -qr9 "$COMP_DIR/linux/$set.zip" "$(basename "$dir")")
            echo "$set" >> "$CHANGED_FILE"
            info "$set.zip: new version $PLUGIN_STAMP"
        fi
        cp "$COMP_DIR/linux/$set.zip" "$COMP_DIR/windows/$set.zip"
    done < <(read_data_sets)
    if git -C "$COMPONENTS_REPO" rev-parse --git-dir >/dev/null 2>&1; then
        manifest "components: $(git -C "$COMPONENTS_REPO" rev-parse --short HEAD)$( [ -n "$(git -C "$COMPONENTS_REPO" status --porcelain --untracked-files=no)" ] && echo -dirty )"
    fi
}

package_os() { # <linux|win>
    local target="$1" os bdir bin strip p set desc cat
    case "$target" in
        linux) os=linux;   strip="strip" ;;
        win)   os=windows; strip="$MXE_SHARED/usr/bin/$MXE_HOST-strip"
               source "$DEPLOY_DIR/pe_deps.sh" ;;
    esac
    mkdir -p "$COMP_DIR/$os"
    save_stamp
    local work="$DIST_DIR/work/plugins_$os"
    rm -rf "$work"

    # Plugin DLLs must only need DLLs the Windows release ships
    local winrel="$DIST_DIR/work/win/${TARGET_NAME}_Win64"

    while IFS=';' read -r p set desc cat; do
        if [ "$target" = linux ]; then bin="$REPO_ROOT/plugins/$p/build/bin/lib$p.so"
        else                           bin="$REPO_ROOT/plugins/$p/build_w/bin/$p.dll"; fi
        [ -f "$bin" ] || die "$bin missing (build the $p plugin for $target)"

        mkdir -p "$work/$set"
        cp "$bin" "$work/$set/"
        "$strip" --strip-unneeded "$work/$set/$(basename "$bin")"

        # Third-party notices embedded in the plugin (e.g. ROM-NOTICE.txt, LICENSE-*.txt) also go in the zip
        if [ -d "$REPO_ROOT/plugins/$p/resources" ]; then
            find "$REPO_ROOT/plugins/$p/resources" -not -path '*/examples/*' \( -name '*NOTICE*.txt' -o -name 'LICENSE*.txt' \) -exec cp {} "$work/$set/" \;
        fi

        # Examples go as real files (not in the .qrc): the Files tab lists <Set>/examples from disk
        if [ -d "$REPO_ROOT/plugins/$p/resources/$set/examples" ]; then
            cp -r "$REPO_ROOT/plugins/$p/resources/$set/examples" "$work/$set/"
            # Big linker maps and debug binaries (ESP: hundreds of MB) are not needed to run the examples
            find "$work/$set/examples" -type f -size +1M \( -name '*.map' -o -name '*.elf' \) -delete
        fi

        if [ "$target" = win ]; then
            if [ -d "$winrel" ]; then pe_check "$winrel" "$work/$set/$(basename "$bin")"
            else echo "WARNING: $winrel missing, plugin DLL dependencies not checked"; fi
        fi

        rm -f "$COMP_DIR/$os/$set.zip"
        (cd "$work" && zip -qr9 "$COMP_DIR/$os/$set.zip" "$set")
        info "$os/$set.zip <- $(basename "$bin")"
    done < <(read_sets)
}

write_catalog() {
    check_inputs
    local template="$TEMPLATE" out="$COMP_DIR/components2.txt"
    mkdir -p "$COMP_DIR/info"

    # Sets with a zip for at least one OS: "set;description;file;version;category"
    local entries="$DIST_DIR/work/plugin_entries.txt"
    mkdir -p "$(dirname "$entries")"
    : > "$entries"
    while IFS=';' read -r p set desc cat; do
        if [ -f "$COMP_DIR/linux/$set.zip" ] || [ -f "$COMP_DIR/windows/$set.zip" ]; then
            echo "$set;$desc;$set.zip;$PLUGIN_STAMP;$cat" >> "$entries"
        fi
    done < <(read_sets)
    [ -s "$entries" ] || die "no plugin set zips in $COMP_DIR (run package_plugins.sh linux|win first)"

    touch "$CHANGED_FILE"
    python3 -I - "$template" "$entries" "$out" "$CHANGED_FILE" "$PLUGIN_STAMP" <<'EOF'
import sys
from pathlib import Path
template, entries, out, changed, stamp = sys.argv[1:6]
changed = set(Path(changed).read_text().split())
new = {}
for line in Path(entries).read_text().splitlines():
    name, desc, zf, ver, cat = line.split(";", 4)
    new[name] = (f"{name}; {desc}; {zf}; {ver}", cat)
lines = Path(template).read_text().splitlines()
done = set()
result = []
for line in lines:
    name = line.split(";")[0].strip()
    if ";" in line and name in new:
        result.append(new[name][0]); done.add(name)
    elif ";" in line and name in changed:   # data set: only the version changes
        fields = [f.strip() for f in line.split(";")]
        fields[3] = stamp
        result.append("; ".join(fields))
    else:
        result.append(line)
for name, (entry, cat) in new.items():   # sets not in the template
    if name in done: continue
    if cat in result:
        i = result.index(cat) + 1
        while i < len(result) and ";" in result[i]: i += 1
        result.insert(i, entry)
    else:
        result += [cat, entry]
Path(out).write_text("\n".join(result) + "\n")
EOF
    save_stamp
    info "Catalog: $out (plugin sets stamped $PLUGIN_STAMP)"

    # Info manifests from each plugin's resources/*.xml
    while IFS=';' read -r p set desc cat; do
        grep -q "^$set;" "$entries" || continue
        local one="$DIST_DIR/work/catalog_$set.txt"
        echo "$set; $desc; $set.zip; $PLUGIN_STAMP" > "$one"
        python3 -I "$REPO_ROOT/scripts/generate_set_infos.py" "$REPO_ROOT/plugins/$p" "$one" "$COMP_DIR/info"
    done < <(read_sets)
    local set dir
    while IFS=';' read -r set dir; do
        local one="$DIST_DIR/work/catalog_$set.txt"
        grep "^$set;" "$out" > "$one"
        python3 -I "$REPO_ROOT/scripts/generate_set_infos.py" "$(dirname "$dir")" "$one" "$COMP_DIR/info"
    done < <(read_data_sets)
}

case "$MODE" in
    linux|win) package_os "$MODE" ;;
    data)      package_data ;;
    check)     check_inputs ;;
    catalog)   write_catalog ;;
    *) die "usage: $0 <linux|win|data|check|catalog>" ;;
esac
