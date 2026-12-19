#!/usr/bin/env python3
"""Generate per-set info manifests for the component installer.

Reads a catalog (components.txt format:
  name;description;file.zip;version[;depends[;author]])
and, for each set, the XML files of the set (from an extracted
<sets-root>/<name>/ directory if present, from a plugin-style
<sets-root>/resources/<name>.xml if present, else from the set's zip
located at <root>/<file>, <root>/linux/<file>, <root>/windows/<file>
or <root>/macos/<file>), and writes <output-dir>/<name>.txt:

    #<name>;<version>
    Author: <author>            (only if the catalog has one)
    ><category>
    <item name><TAB><item info attribute>

    The client fetches these as  dloadset.php?file=info/<name>.txt
and uses them to preview a set's contents before installing it,
and to diff the installed contents against the latest version.

Usage:
    generate_set_infos.py <sets-root> <catalog> <output-dir>
"""

import sys
import zipfile
from pathlib import Path
from xml.etree import ElementTree as ET


def parse_catalog(path):
    entries = []
    for line in Path(path).read_text(encoding="utf-8").splitlines():
        fields = [f.strip() for f in line.split(";")]
        if len(fields) < 4:
            continue  # section header
        entries.append({
            "name": fields[0],
            "description": fields[1],
            "file": fields[2],
            "version": fields[3],
            "author": fields[5] if len(fields) > 5 else "",
        })
    return entries


def items_from_xml(data):
    """Yield (category, name, info) for every <item> in an itemlib XML."""
    try:
        root = ET.fromstring(data)
    except ET.ParseError:
        return
    if root.tag != "itemlib":
        return
    for itemset in root.iter("itemset"):
        category = itemset.get("category", "").strip()
        for item in itemset.iter("item"):
            name = item.get("name", "").strip()
            if name:
                yield category, name, item.get("info", "").strip()


def collect_items(entry, sets_root):
    """Items of a set from its extracted dir if present, else from its zip.
    Returns a dict name -> (category, info), last occurrence wins."""
    items = {}

    def add(source_items):
        for category, name, info in source_items:
            items[name] = (category, info)

    set_dir = Path(sets_root) / entry["name"]
    if set_dir.is_dir():
        for xml in sorted(set_dir.glob("*.xml")):
            add(items_from_xml(xml.read_bytes()))
        if items:
            return items

    # Plugin layout: the set XML sits at <root>/resources/<name>.xml
    # (e.g. plugins/avr/resources/avr.xml for the AVR set), with the
    # data files in a <name>/ subdirectory next to it. Some plugins use
    # a different stem (pics.xml, arm.xml), so fall back to the single
    # top-level XML of a dedicated resources directory.
    for cand in (Path(sets_root) / "resources", Path(sets_root)):
        if not cand.is_dir():
            continue
        for xml in sorted(cand.glob("*.xml")):
            if xml.stem.lower() == entry["name"].lower():
                add(items_from_xml(xml.read_bytes()))
        if items:
            return items
        xmls = sorted(cand.glob("*.xml"))
        if len(xmls) == 1:
            add(items_from_xml(xmls[0].read_bytes()))
        if items:
            return items

    for sub in ("", "linux/", "windows/", "macos/"):
        zip_path = Path(sets_root) / sub / entry["file"]
        if zip_path.is_file():
            with zipfile.ZipFile(zip_path) as zf:
                for info in sorted(zf.infolist(), key=lambda i: i.filename):
                    if info.filename.lower().endswith(".xml"):
                        add(items_from_xml(zf.read(info.filename)))
            return items

    return items


def main():
    if len(sys.argv) != 4:
        print(__doc__)
        return 1

    sets_root, catalog_path, out_dir = sys.argv[1:4]
    out = Path(out_dir)
    out.mkdir(parents=True, exist_ok=True)

    for entry in parse_catalog(catalog_path):
        items = collect_items(entry, sets_root)

        lines = [f"#{entry['name']};{entry['version']}"]
        if entry["author"]:
            lines.append(f"Author: {entry['author']}")
        if entry["description"]:
            lines.append(f"Description: {entry['description']}")

        # Group by category, preserving first-appearance order.
        categories = []
        for _name, (category, _info) in items.items():
            if category not in categories:
                categories.append(category)
        for category in categories:
            lines.append(f">{category}")
            for name, (cat, info) in items.items():
                if cat == category:
                    lines.append(f"{name}\t{info}" if info else name)

        target = out / f"{entry['name']}.txt"
        target.write_text("\n".join(lines) + "\n", encoding="utf-8")
        print(f"{entry['name']}: {len(items)} items -> {target}")

    return 0


if __name__ == "__main__":
    sys.exit(main())
