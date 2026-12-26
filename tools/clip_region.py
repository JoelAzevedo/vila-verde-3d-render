#!/usr/bin/env python3
"""Cut the real-world inputs of the model out of larger public datasets.

  python3 tools/clip_region.py osm    <region.osm.pbf>            data/vila_verde.osm
  python3 tools/clip_region.py cover  <region.osm.pbf>            data
  python3 tools/clip_region.py dem    <EU-DEM.tif> <N41W009.hgt>  data

* OSM: any OpenStreetMap extract that contains Vila Verde works, for example
  https://download.geofabrik.de/europe/portugal-latest.osm.pbf  (needs `pip install osmium`).
  Every way or multipolygon that touches the circle is kept whole. User names,
  changesets and timestamps are dropped, the geometry and tags are untouched.
* Cover: what grows on the land that one sees from the model but cannot walk on, from the same extract, as two grey
  pictures of 1024 x 1024 cells, north at the top: cover_near.png 8 km across, cover_far.png 72 km. The numbers are those
  of COVER below; 0 is land that nobody has mapped. Needs `pip install osmium numpy opencv-python`.
* DEM: three plain ESRI ASCII grids of ground heights, readable by any GIS, each wider and coarser than the one before:
    relief_near.asc   7 km across, every arc second (25-30 m): EU-DEM v1.1 of the Copernicus programme, any GeoTIFF of it
    relief_mid.asc   24 km across, every 3 arc seconds, and
    relief_far.asc   72 km across, every 12 arc seconds: NASA SRTM, 1 arc-second tile N41W009 (3601 x 3601 big-endian int16)
  Needs `pip install rasterio pyproj scipy`.
"""
import math, sys
from xml.sax.saxutils import quoteattr

LAT0, LON0 = 41.64925280, -8.43605065      # centroid of the library footprint (OSM way 347382497)
KEEP_RADIUS = 2850.0                       # metres; the model itself ends at exactly 2750

def metres_per_degree(lat):
    a, f = 6378137.0, 1 / 298.257223563
    e2 = f * (2 - f); w = 1 - e2 * math.sin(math.radians(lat)) ** 2
    return (math.radians(1) * a / math.sqrt(w) * math.cos(math.radians(lat)),
            math.radians(1) * a * (1 - e2) / w ** 1.5)
KX, KY = metres_per_degree(LAT0)

def clip_osm(src, dst):
    import osmium
    near = lambda la, lo: math.hypot((lo - LON0) * KX, (la - LAT0) * KY) < KEEP_RADIUS
    hit, ways, rels, need = set(), set(), set(), set()

    class Pass1(osmium.SimpleHandler):
        def node(s, n):
            if near(n.location.lat, n.location.lon): hit.add(n.id)
        def way(s, w):
            if any(x.ref in hit for x in w.nodes): ways.add(w.id)
        def relation(s, r):
            t = r.tags
            if t.get('type') in ('multipolygon', 'building') and 'boundary' not in t \
               and any(m.type == 'w' and m.ref in ways for m in r.members):
                rels.add(r.id)
    Pass1().apply_file(src)

    class Pass2(osmium.SimpleHandler):
        def relation(s, r):
            if r.id in rels: ways.update(m.ref for m in r.members if m.type == 'w')
    Pass2().apply_file(src)

    class Pass3(osmium.SimpleHandler):
        def way(s, w):
            if w.id in ways: need.update(x.ref for x in w.nodes)
    Pass3().apply_file(src)

    out = open(dst, 'w', encoding='utf-8')
    out.write('<?xml version="1.0" encoding="UTF-8"?>\n<osm version="0.6" generator="vila-verde clip_region.py" '
              'copyright="OpenStreetMap contributors" license="http://opendatacommons.org/licenses/odbl/1-0/">\n')
    tags = lambda t: ''.join(f'  <tag k={quoteattr(x.k)} v={quoteattr(x.v)}/>\n' for x in t)
    count = dict(node=0, way=0, relation=0)

    class Pass4(osmium.SimpleHandler):
        def node(s, n):
            if n.id not in need and not (n.id in hit and len(n.tags)): return
            count['node'] += 1; t = tags(n.tags)
            head = f' <node id="{n.id}" lat="{n.location.lat:.7f}" lon="{n.location.lon:.7f}"'
            out.write(head + ('>\n' + t + ' </node>\n' if t else '/>\n'))
        def way(s, w):
            if w.id not in ways: return
            count['way'] += 1
            out.write(f' <way id="{w.id}">\n' + ''.join(f'  <nd ref="{x.ref}"/>\n' for x in w.nodes) + tags(w.tags) + ' </way>\n')
        def relation(s, r):
            if r.id not in rels: return
            count['relation'] += 1; kind = dict(n='node', w='way', r='relation')
            out.write(f' <relation id="{r.id}">\n' + ''.join(
                f'  <member type="{kind[m.type]}" ref="{m.ref}" role={quoteattr(m.role)}/>\n' for m in r.members)
                + tags(r.tags) + ' </relation>\n')
    Pass4().apply_file(src)
    out.write('</osm>\n'); out.close(); print(dst, count)

COVER = dict(forest=1, scrub=2, rock=3, grass=4, farm=5, vines=6, homes=7, works=8, water=9, road=10)
def cover_of(t):
    use, nature, leisure, stream = (t.get(k) for k in ('landuse', 'natural', 'leisure', 'waterway'))
    if nature == 'water' or use in ('reservoir', 'basin') or stream in ('riverbank', 'dock'): return 'water'
    for name, uses, natures in (('forest', ('forest',), ('wood',)), ('scrub', (), ('scrub', 'heath')),
            ('rock', (), ('bare_rock', 'scree', 'sand', 'shingle', 'rock')),
            ('grass', ('meadow', 'grass', 'village_green', 'recreation_ground'), ('grassland', 'fell')),
            ('farm', ('farmland', 'farmyard', 'allotments', 'greenhouse_horticulture', 'plant_nursery'), ()),
            ('vines', ('vineyard', 'orchard'), ()), ('homes', ('residential', 'cemetery', 'construction'), ()),
            ('works', ('industrial', 'commercial', 'retail', 'quarry', 'railway', 'landfill', 'brownfield'), ())):
        if use in uses or nature in natures: return name
    return 'grass' if leisure in ('park', 'golf_course', 'garden') else None

def clip_cover(src, folder):
    import osmium, os, numpy as np, cv2
    areas, lines, far = {}, [], 36500
    flat = lambda ring: np.array([((x.lon - LON0) * KX, (x.lat - LAT0) * KY) for x in ring])
    near = lambda r, m: r[:, 0].min() < m and r[:, 0].max() > -m and r[:, 1].min() < m and r[:, 1].max() > -m
    class Pass(osmium.SimpleHandler):
        def area(s, a):
            k = cover_of(a.tags)
            for o in a.outer_rings() if k else ():
                r = flat(o)
                if near(r, far): areas.setdefault(k, []).append([r] + [flat(i) for i in a.inner_rings(o)])
        def way(s, w):
            road, river = w.tags.get('highway') in ('motorway', 'trunk', 'primary', 'secondary'), w.tags.get('waterway') == 'river'
            if road or river:
                try: r = flat(w.nodes)
                except osmium.InvalidLocationError: return
                if near(r, far): lines.append(('water' if river else 'road', r, 40 if river else 10))
    Pass().apply_file(src, locations=True, idx='flex_mem')
    for name, cell in (('near', 7.8125), ('far', 70.3125)):
        half = 512 * cell; grid = np.zeros((1024, 1024), np.uint8)
        spot = lambda r: np.round(np.stack([(r[:, 0] + half) / cell, (half - r[:, 1]) / cell], 1) * 16 - 8).astype(np.int32)
        for k in ('homes', 'grass', 'farm', 'vines', 'scrub', 'forest', 'rock', 'works', 'water'):
            for rings in areas.get(k, ()):
                if near(rings[0], half):
                    one = np.zeros_like(grid); cv2.fillPoly(one, [spot(r) for r in rings], 1, shift=4); grid[one > 0] = COVER[k]
        for k, r, wide in lines:
            if name == 'near' or k == 'water':
                cv2.polylines(grid, [spot(r)], False, COVER[k], max(1, round(wide / cell)), shift=4)
        cv2.imwrite(os.path.join(folder, f'cover_{name}.png'), grid, [cv2.IMWRITE_PNG_COMPRESSION, 9])
        print(f'cover_{name}.png', {k: round(float((grid == v).mean()), 3) for k, v in COVER.items()})

def clip_dem(eu, hgt, folder):
    import numpy as np, os, rasterio
    from pyproj import Transformer
    from scipy.ndimage import map_coordinates
    tile = np.fromfile(hgt, '>i2').reshape(3601, 3601).astype(float)          # north-west corner 42 N, 9 W
    box = lambda m, step: (math.floor((LON0 - m / KX) / step), math.ceil((LON0 + m / KX) / step),
                           math.floor((LAT0 - m / KY) / step), math.ceil((LAT0 + m / KY) / step))
    def write(name, z, west, south, step, digits):
        with open(os.path.join(folder, name), 'w') as f:
            f.write(f'ncols {z.shape[1]}\nnrows {z.shape[0]}\nxllcenter {west * step:.10f}\nyllcenter {south * step:.10f}\n'
                    f'cellsize {step:.12f}\nNODATA_value -32768\n')
            for row in z: f.write(' '.join(f'{v:.{digits}f}' for v in row) + '\n')
        print(name, z.shape, f'{z.min():.1f} to {z.max():.1f} m')
    # near: EU-DEM, going over into SRTM along the rim so that no step is left between the files
    step = 1 / 3600; w, e, s, n = box(3500, step)
    lon, lat = np.meshgrid(np.arange(w, e + 1) * step, np.arange(n, s - 1, -1) * step)
    r = rasterio.open(eu); a = r.read(1).astype(float)
    x, y = Transformer.from_crs(4326, r.crs, always_xy=True).transform(lon.ravel(), lat.ravel())
    c, q = (np.array(x) - r.bounds.left) / r.res[0] - .5, (r.bounds.top - np.array(y)) / r.res[1] - .5
    c0, c1, q0, q1 = int(c.min()) - 8, int(c.max()) + 9, int(q.min()) - 8, int(q.max()) + 9
    z = map_coordinates(a[q0:q1, c0:c1], [q - q0, c - c0], order=3).reshape(lon.shape)
    old = map_coordinates(tile, [(42 - lat) * 3600, (lon + 9) * 3600], order=1)
    out = np.maximum(abs((lon - LON0) * KX), abs((lat - LAT0) * KY)); t = np.clip((out - 3000) / 450, 0, 1)
    write('relief_near.asc', z + (old - z) * t * t * (3 - 2 * t), w, s, step, 1)
    # farther out: the mean of what lies in a cell, a little of its highest point added so that ridges keep their height
    for name, m, k in (('relief_mid.asc', 12000, 3), ('relief_far.asc', 36000, 12)):
        step = k / 3600; w, e, s, n = box(m, step); z = np.zeros((n - s + 1, e - w + 1))
        for j, la in enumerate(range(n, s - 1, -1)):
            for i, lo in enumerate(range(w, e + 1)):
                y, x, h = round((42 - la * step) * 3600), round((lo * step + 9) * 3600), k // 2
                p = tile[max(y - h, 0):y + h + 1, max(x - h, 0):x + h + 1]
                z[j, i] = p.mean() + .3 * (p.max() - p.mean())
        write(name, z, w, s, step, 0)

if __name__ == '__main__':
    if len(sys.argv) == 4 and sys.argv[1] == 'osm': clip_osm(*sys.argv[2:])
    elif len(sys.argv) == 4 and sys.argv[1] == 'cover': clip_cover(*sys.argv[2:])
    elif len(sys.argv) == 5 and sys.argv[1] == 'dem': clip_dem(*sys.argv[2:])
    else: sys.exit(__doc__)
