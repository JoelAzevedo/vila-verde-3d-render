#!/usr/bin/env python3
"""Cut the two real-world inputs of the model out of larger public datasets.

  python3 tools/clip_region.py osm  <region.osm.pbf>  data/vila_verde.osm
  python3 tools/clip_region.py dem  <N41W009.hgt>     data/terrain_srtm1.asc

* OSM: any OpenStreetMap extract that contains Vila Verde works, for example
  https://download.geofabrik.de/europe/portugal-latest.osm.pbf  (needs `pip install osmium`).
  Every way or multipolygon that touches the circle is kept whole. User names,
  changesets and timestamps are dropped, the geometry and tags are untouched.
* DEM: NASA SRTM 1 arc-second tile N41W009 (3601 x 3601 big-endian int16).
  The clip is written as a plain ESRI ASCII grid, readable by any GIS.
"""

import math, sys
from xml.sax.saxutils import quoteattr

LAT0, LON0 = 41.64925280, -8.43605065  # centroid of the library footprint (OSM way 347382497)
KEEP_RADIUS = 2150.0  # metres; the model itself is cut at exactly 2000


def metres_per_degree(lat):
    a, f = 6378137.0, 1 / 298.257223563
    e2 = f * (2 - f)
    w = 1 - e2 * math.sin(math.radians(lat)) ** 2
    return (math.radians(1) * a / math.sqrt(w) * math.cos(math.radians(lat)), math.radians(1) * a * (1 - e2) / w**1.5)


KX, KY = metres_per_degree(LAT0)


def clip_osm(src, dst):
    import osmium

    near = lambda la, lo: math.hypot((lo - LON0) * KX, (la - LAT0) * KY) < KEEP_RADIUS
    hit, ways, rels, need = set(), set(), set(), set()

    class Pass1(osmium.SimpleHandler):
        def node(s, n):
            if near(n.location.lat, n.location.lon):
                hit.add(n.id)

        def way(s, w):
            if any(x.ref in hit for x in w.nodes):
                ways.add(w.id)

        def relation(s, r):
            t = r.tags
            if t.get('type') in ('multipolygon', 'building') and 'boundary' not in t and any(m.type == 'w' and m.ref in ways for m in r.members):
                rels.add(r.id)

    Pass1().apply_file(src)

    class Pass2(osmium.SimpleHandler):
        def relation(s, r):
            if r.id in rels:
                ways.update(m.ref for m in r.members if m.type == 'w')

    Pass2().apply_file(src)

    class Pass3(osmium.SimpleHandler):
        def way(s, w):
            if w.id in ways:
                need.update(x.ref for x in w.nodes)

    Pass3().apply_file(src)

    out = open(dst, 'w', encoding='utf-8')
    out.write(
        '<?xml version="1.0" encoding="UTF-8"?>\n<osm version="0.6" generator="vila-verde clip_region.py" '
        'copyright="OpenStreetMap contributors" license="http://opendatacommons.org/licenses/odbl/1-0/">\n'
    )
    tags = lambda t: ''.join(f'  <tag k={quoteattr(x.k)} v={quoteattr(x.v)}/>\n' for x in t)
    count = dict(node=0, way=0, relation=0)

    class Pass4(osmium.SimpleHandler):
        def node(s, n):
            if n.id not in need and not (n.id in hit and len(n.tags)):
                return
            count['node'] += 1
            t = tags(n.tags)
            head = f' <node id="{n.id}" lat="{n.location.lat:.7f}" lon="{n.location.lon:.7f}"'
            out.write(head + ('>\n' + t + ' </node>\n' if t else '/>\n'))

        def way(s, w):
            if w.id not in ways:
                return
            count['way'] += 1
            out.write(f' <way id="{w.id}">\n' + ''.join(f'  <nd ref="{x.ref}"/>\n' for x in w.nodes) + tags(w.tags) + ' </way>\n')

        def relation(s, r):
            if r.id not in rels:
                return
            count['relation'] += 1
            kind = dict(n='node', w='way', r='relation')
            out.write(f' <relation id="{r.id}">\n' + ''.join(f'  <member type="{kind[m.type]}" ref="{m.ref}" role={quoteattr(m.role)}/>\n' for m in r.members) + tags(r.tags) + ' </relation>\n')

    Pass4().apply_file(src)
    out.write('</osm>\n')
    out.close()
    print(dst, count)


def clip_dem(src, dst):
    import array

    n = 3601
    a = array.array('h')
    a.frombytes(open(src, 'rb').read())
    if sys.byteorder == 'little':
        a.byteswap()
    assert len(a) == n * n, 'expected a 1 arc-second .hgt tile'
    step = 1 / 3600
    m = 2600.0
    c0 = math.floor((LON0 - m / KX + 9) / step)
    c1 = math.ceil((LON0 + m / KX + 9) / step)
    r0 = math.floor((42 - LAT0 - m / KY) / step)
    r1 = math.ceil((42 - LAT0 + m / KY) / step)
    with open(dst, 'w') as f:
        f.write(f'ncols {c1-c0+1}\nnrows {r1-r0+1}\nxllcenter {-9+c0*step:.10f}\nyllcenter {42-r1*step:.10f}\n' f'cellsize {step:.12f}\nNODATA_value -32768\n')
        for r in range(r0, r1 + 1):
            f.write(' '.join(str(a[r * n + c]) for c in range(c0, c1 + 1)) + '\n')
    print(dst, c1 - c0 + 1, 'x', r1 - r0 + 1)


if __name__ == '__main__':
    if len(sys.argv) != 4 or sys.argv[1] not in ('osm', 'dem'):
        sys.exit(__doc__)
    (clip_osm if sys.argv[1] == 'osm' else clip_dem)(sys.argv[2], sys.argv[3])
