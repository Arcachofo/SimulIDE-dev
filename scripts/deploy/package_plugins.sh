#!/bin/bash
# Packages the built plugins as installer component sets.
#
# Usage:
#   package_plugins.sh linux    plugins/<p>/build/bin/lib<p>.so -> $DIST_DIR/components/linux/<Set>.zip
#   package_plugins.sh win      plugins/<p>/build_w/bin/<p>.dll -> $DIST_DIR/components/windows/<Set>.zip
#   package_plugins.sh catalog  $DIST_DIR/components/components2.txt + info/<Set>.txt
#
# Plugin -> set mapping: scripts/deploy/plugin_sets.txt
# Zip layout: <Set>/<plugin binary>, extracted by the installer to
# <config>/components2/<Set>/, where ComponentList loads the plugin.
# plugins/<p>/resources/<Set>/examples/, if present, is added as <Set>/examples/.
#
# The catalog starts from resources/components/components2.txt (if present),
# replaces/adds the plugin set lines with version $PLUGIN_STAMP and lists
# only the sets whose zip exists for at least one OS. Use the same
# PLUGIN_STAMP for both OS packages of a release (release.sh does).

set -euo pipefail
source "$(dirname "$0")/config.sh"

MODE="${1:-}"
COMP_DIR="$DIST_DIR/components"
SETS_FILE="$DEPLOY_DIR/plugin_sets.txt"

read_sets() { grep -v '^\s*#' "$SETS_FILE" | grep -v '^\s*$'; }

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
    local template="$REPO_ROOT/resources/components/components2.txt"
    local out="$COMP_DIR/components2.txt"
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

    python3 -I - "$template" "$entries" "$out" <<'EOF'
import sys
from pathlib import Path
template, entries, out = sys.argv[1:4]
new = {}
for line in Path(entries).read_text().splitlines():
    name, desc, zf, ver, cat = line.split(";", 4)
    new[name] = (f"{name}; {desc}; {zf}; {ver}", cat)
lines = Path(template).read_text().splitlines() if Path(template).is_file() else []
done = set()
result = []
for line in lines:
    name = line.split(";")[0].strip()
    if ";" in line and name in new:
        result.append(new[name][0]); done.add(name)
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
}

case "$MODE" in
    linux|win) package_os "$MODE" ;;
    catalog)   write_catalog ;;
    *) die "usage: $0 <linux|win|catalog>" ;;
esac
