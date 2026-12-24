#!/usr/bin/env python3
"""Squeezes the large files of data/ for the downloads; the program unpacks them while it loads (readFile in src/osm.cpp).

    python3 tools/pack_data.py data build/packed traced.geojson people.bin

Each file NAME becomes NAME.z, a zlib stream. A file that has not changed is left alone.
"""

import os
import sys
import zlib


def main():
    source, target, names = sys.argv[1], sys.argv[2], sys.argv[3:]
    os.makedirs(target, exist_ok=True)
    for name in names:
        old, new = os.path.join(source, name), os.path.join(target, name + ".z")
        if os.path.exists(new) and os.path.getmtime(new) >= os.path.getmtime(old):
            continue
        with open(old, "rb") as f:
            data = zlib.compress(f.read(), 9)
        with open(new, "wb") as f:
            f.write(data)


if __name__ == "__main__":
    main()
