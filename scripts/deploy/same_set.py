#!/usr/bin/env python3
"""Exit code 0 if a component set zip has the same files as a folder.

Usage: same_set.py <Set.zip> <folder>     (the zip has <folder name>/... inside)
"""

import sys
import zipfile
import zlib
from pathlib import Path


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    zip_path, folder = Path(sys.argv[1]), Path(sys.argv[2])
    if not zip_path.is_file():
        return 1
    with zipfile.ZipFile(zip_path) as zf:
        old = {i.filename: i.CRC for i in zf.infolist() if not i.is_dir()}
    new = {str(Path(folder.name) / p.relative_to(folder)): zlib.crc32(p.read_bytes())
           for p in folder.rglob("*") if p.is_file()}
    return 0 if old == new else 1


if __name__ == "__main__":
    sys.exit(main())
