#!/usr/bin/env python3
"""Leaves of data/ what the light edition for phones needs: the centre, with smaller pictures of the materials.

    python3 tools/light_data.py data build-light/data

Everything whose nearest point lies beyond the circle of 380 m (MODEL_RADIUS of the light edition in src/core.h) and a margin is
left out, the textures shrink to a quarter. Needs `pip install pillow`. Files that have not changed since the last time are left alone.
"""

import json
import math
import os
import shutil
import sys
import xml.etree.ElementTree as ET

LAT0, LON0 = 41.64925280, -8.43605065  # the library, as in src/osm.h
KX, KY = 83300.4, 111070.6
REACH = 470.0  # metres; the edition itself ends at 380
TEXTURE = 256


def far(lon, lat):
    return math.hypot((lon - LON0) * KX, (lat - LAT0) * KY)


def near_ring(ring, reach):
    """Does an outline come near the centre, or go round it?"""
    p = [((x - LON0) * KX, (y - LAT0) * KY) for x, y in ring]
    if any(math.hypot(*q) < reach for q in p):
        return True
    inside = False
    for (ax, ay), (bx, by) in zip(p, p[1:] + p[:1]):
        dx, dy = bx - ax, by - ay
        length = dx * dx + dy * dy or 1e-9
        t = max(0.0, min(1.0, -(ax * dx + ay * dy) / length))
        if math.hypot(ax + dx * t, ay + dy * t) < reach:
            return True
        if (ay > 0) != (by > 0) and ax - ay * dx / dy > 0:
            inside = not inside
    return inside


def osm(old, new):
    tree = ET.parse(old)
    root = tree.getroot()
    place = {n.get("id"): (float(n.get("lon")), float(n.get("lat"))) for n in root.iter("node")}
    kept = set()
    ways = [w for w in root.findall("way")
            if near_ring([place[r.get("ref")] for r in w.findall("nd") if r.get("ref") in place], REACH)]
    ids = {w.get("id") for w in ways}
    relations = [r for r in root.findall("relation") if any(m.get("ref") in ids for m in r.findall("member"))]
    for r in relations:  # keep them whole
        for m in r.findall("member"):
            if m.get("type") == "way" and m.get("ref") not in ids:
                ids.add(m.get("ref"))
                ways += [w for w in root.findall("way") if w.get("id") == m.get("ref")]
    for w in ways:
        kept |= {r.get("ref") for r in w.findall("nd")}
    for n in root.findall("node"):
        if n.get("id") not in kept and not (n.find("tag") is not None and far(*place[n.get("id")]) < REACH):
            root.remove(n)
    alive = {id(w) for w in ways} | {id(r) for r in relations}
    for kind in ("way", "relation"):
        for e in root.findall(kind):
            if id(e) not in alive:
                root.remove(e)
    tree.write(new, encoding="utf-8", xml_declaration=True)


def rings(geometry):
    c, kind = geometry["coordinates"], geometry["type"]
    if kind == "Point":
        return [[c]]
    if kind == "LineString":
        return [c]
    if kind == "Polygon":
        return c[:1]
    if kind == "MultiPolygon":
        return [p[0] for p in c]
    return c


def geojson(old, new):
    with open(old, encoding="utf-8") as f:
        d = json.load(f)
    d["features"] = [f for f in d["features"] if any(near_ring([q[:2] for q in r], REACH) for r in rings(f["geometry"]))]
    with open(new, "w", encoding="utf-8") as f:
        json.dump(d, f, ensure_ascii=False, separators=(",", ":"))


def heights(old, new):
    with open(old, encoding="utf-8") as f:
        rows = f.read().splitlines()
    keep = [r for k, r in enumerate(rows) if not k or far(*map(float, r.split(",")[:2])) < REACH + 200]
    with open(new, "w", encoding="utf-8") as f:
        f.write("\n".join(keep) + "\n")


def texture(old, new):
    from PIL import Image
    im = Image.open(old)
    if max(im.size) > TEXTURE:
        im = im.resize((im.width * TEXTURE // max(im.size), im.height * TEXTURE // max(im.size)), Image.LANCZOS)
        im.save(new, quality=84, subsampling=0 if old.endswith(("_n.jpg", "_h.jpg")) else 2)
    else:
        shutil.copy(old, new)


def main():
    source, target = sys.argv[1], sys.argv[2]
    for folder, _, files in os.walk(source):
        to = os.path.join(target, os.path.relpath(folder, source))
        os.makedirs(to, exist_ok=True)
        for name in files:
            old, new = os.path.join(folder, name), os.path.join(to, name)
            newest = max(os.path.getmtime(old), os.path.getmtime(__file__))
            if os.path.exists(new) and os.path.getmtime(new) >= newest:
                continue
            if name.endswith(".osm"):
                osm(old, new)
            elif name.endswith(".geojson"):
                geojson(old, new)
            elif name == "heights.csv":
                heights(old, new)
            elif name.endswith(".jpg"):
                texture(old, new)
            else:
                shutil.copy(old, new)


if __name__ == "__main__":
    main()
