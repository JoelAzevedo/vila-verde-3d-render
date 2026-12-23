#!/usr/bin/env python3
"""Builds data/textures from free photo scans (see docs/DATA.md for the list and the licences).

    pip install numpy scipy opencv-python-headless
    python3 tools/make_textures.py SCANS_DIR [data/textures] [names...]

SCANS_DIR holds one folder per ambientCG material (Bricks008/Bricks008_Color.jpg, ...) and EzTree/ with
the bark and twig pictures. The program itself does not need this script: its output is in the repository.

Every material becomes two pictures, 1024 x 1024, that repeat without a seam:
  NAME_c.jpg  colour, scaled to the average that the tints in the C++ code expect
  NAME_h.jpg  height, from which the program derives the bumps and the shadows in the joints
Leaves become a colour picture and a mask.
"""
import os
import sys

import cv2
import numpy as np
from scipy.spatial import cKDTree

N = 2048  # working size
OUT = 1024
SRC = DST = ""
rng = np.random.default_rng(4730)


# ---------------------------------------------------------------- pictures
def lin(c):
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4).astype(np.float32)


def srgb(c):
    c = np.clip(c, 0, 1)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055).astype(np.float32)


def find(name, kind):
    for ext in ("png", "jpg", "jpeg"):
        p = f"{SRC}/{name}/{name}_{kind}.{ext}"
        if os.path.exists(p):
            return p
    return None


def read(path, flags=cv2.IMREAD_COLOR):
    im = cv2.imread(path, flags)
    if im is None:
        sys.exit("cannot read " + str(path))
    return im


def colour(name):  # linear RGB
    return lin(read(find(name, "Color"))[:, :, ::-1].astype(np.float32) / 255)


def height(name):  # 0..1: the displacement picture, or the normal map integrated
    p = find(name, "Displacement")
    if p:
        h = read(p, cv2.IMREAD_GRAYSCALE).astype(np.float32)
    else:
        n = read(find(name, "Normal"))[:, :, ::-1].astype(np.float32) / 127.5 - 1
        z = np.maximum(n[:, :, 2], 0.2)
        gx, gy = -n[:, :, 0] / z, n[:, :, 1] / z  # OpenGL normals, rows run downwards
        gx, gy = gx - gx.mean(), gy - gy.mean()
        fy, fx = np.meshgrid(np.fft.fftfreq(gx.shape[0]), np.fft.fftfreq(gx.shape[1]), indexing="ij")
        d = (2 * np.pi) ** 2 * (fx**2 + fy**2)
        d[0, 0] = 1
        h = np.real(np.fft.ifft2(-2j * np.pi * (fx * np.fft.fft2(gx) + fy * np.fft.fft2(gy)) / d)).astype(np.float32)
    return unit(h)


def unit(h, lo=0.5, hi=99.5):
    a, b = np.percentile(h[::4, ::4], [lo, hi])
    return np.clip((h - a) / max(b - a, 1e-6), 0, 1).astype(np.float32)


def fit(im, n=N):
    inter = cv2.INTER_AREA if im.shape[0] > n else cv2.INTER_CUBIC
    return np.maximum(cv2.resize(im, (n, n), interpolation=inter), 0)  # cubic overshoots


def blur(im, s):  # wraps around the edges
    small = max(1, int(s / 6))
    h, w = im.shape[:2]
    if small > 1:
        q = cv2.resize(im, (w // small, h // small), interpolation=cv2.INTER_AREA)
        return np.maximum(cv2.resize(wrap_blur(q, s / small), (w, h), interpolation=cv2.INTER_CUBIC), 0)
    return wrap_blur(im, s)


def wrap_blur(im, s):
    p = int(3 * s) + 2
    p = min(p, im.shape[0] - 1, im.shape[1] - 1)
    q = cv2.copyMakeBorder(im, p, p, p, p, cv2.BORDER_WRAP)
    return cv2.GaussianBlur(q, (0, 0), s)[p:-p, p:-p]


def grey(c):
    return c @ np.array([0.2126, 0.7152, 0.0722], np.float32)


def even(c, s, k=1.0):  # takes out large blotches, which would show the repeat
    b = blur(c, s)
    return c * (c.mean((0, 1)) / np.maximum(b, 1e-3)) ** k


def saturate(c, k):
    return np.maximum(grey(c)[..., None] * (1 - k) + c * k, 0)


def contrast(c, k):
    m = c.mean((0, 1))
    return m * np.maximum(c / m, 1e-3) ** k


def paint(c, rgb, k):  # k: 0..1 mask
    return c * (1 - k[..., None]) + np.array(rgb, np.float32) * k[..., None]


def tile(im, times, n=N):  # the scan repeated so many times across the picture
    q = fit(im, max(8, int(round(n / times)))) if times >= 1 else im
    r = int(np.ceil(n / q.shape[0]))
    q = np.tile(q, (r, r) + (1,) * (im.ndim - 2))[:n, :n]
    return q


def noise(cells, octaves=4, n=N):  # smooth random field that repeats, 0..1
    out = np.zeros((n, n), np.float32)
    a, t = 1.0, 0.0
    for _ in range(octaves):
        g = rng.random((cells, cells)).astype(np.float32)
        p = 2
        q = cv2.copyMakeBorder(g, p, p, p, p, cv2.BORDER_WRAP)
        k = n / cells
        m = cv2.warpAffine(q, np.float32([[k, 0, -p * k], [0, k, -p * k]]), (n, n), flags=cv2.INTER_CUBIC)
        out += a * m
        t += a
        a *= 0.5
        cells *= 2
        if cells > n // 2:
            break
    return unit(out / t, 0.1, 99.9)


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def look_up(im, x, y):  # im at x, y (pixels), wrapping
    h, w = im.shape[:2]
    return cv2.remap(im, (x % w).astype(np.float32), (y % h).astype(np.float32), cv2.INTER_LINEAR,
                     borderMode=cv2.BORDER_WRAP)


XY = None


def grid():
    global XY
    if XY is None:
        a = (np.arange(N, dtype=np.float32) + 0.5) / N
        XY = np.meshgrid(a, a)
    return XY


# ---------------------------------------------------------------- blocks: walls and paving put together stone by stone
def courses(metres, rows, stones, joint=0.0, uneven=0.18, wobble=0.0):
    """Rows of stones. Returns stone number, distance to the stone's edge in metres and position in the stone."""
    x, y = grid()
    if wobble:
        x = x + (noise(24, 3) - 0.5) * wobble / metres
        y = y + (noise(24, 3) - 0.5) * wobble / metres
    r = np.floor(y * rows).astype(np.int32) % rows
    fy = (y * rows) % 1.0
    ident = np.zeros((N, N), np.int32)
    left, width = np.zeros((N, N), np.float32), np.ones((N, N), np.float32)
    count = 0
    for k in range(rows):
        n = stones if np.isscalar(stones) else int(rng.integers(stones[0], stones[1] + 1))
        w = 1 + rng.uniform(-uneven, uneven, n) * 2
        e = np.concatenate([[0], np.cumsum(w / w.sum())])
        shift = rng.random()
        m = r == k
        u = (x[m] + shift) % 1.0
        c = np.clip(np.searchsorted(e, u, "right") - 1, 0, n - 1)
        ident[m] = count + c
        left[m], width[m] = (u - e[c]), (e[c + 1] - e[c])
        count += n
    ex = np.minimum(left, width - left) * metres
    ey = np.minimum(fy, 1 - fy) * metres / rows
    d = np.minimum(ex, ey)
    corner = 0.02
    q = np.hypot(np.maximum(corner - ex, 0), np.maximum(corner - ey, 0))
    d = np.where((ex < corner) & (ey < corner), corner - q, d)
    return ident, d - joint / 2, left / width, fy, count


def pick(count, lo, hi):
    return rng.uniform(lo, hi, count).astype(np.float32)


def faces(im, ident, count, metres, px_per_metre, turn=False):
    """Every stone gets its own piece of the scan."""
    x, y = grid()
    ox, oy = pick(count, 0, im.shape[1]), pick(count, 0, im.shape[0])
    X, Y = x * metres * px_per_metre, y * metres * px_per_metre
    if turn:
        a = pick(count, 0, 2 * np.pi)[ident]
        X, Y = X * np.cos(a) - Y * np.sin(a), X * np.sin(a) + Y * np.cos(a)
    return look_up(im, X + ox[ident], Y + oy[ident])


def granite(metres, grain=0.005):
    """Granite: a shell scan at crystal size is the right mosaic of white, grey and black."""
    c = even(fit(colour("Shells001")), 60)
    t = metres / (N / (30 / grain) * 1.0)  # 30 pixels of the scan make one crystal
    q = tile(c, max(1, t))
    q = contrast(saturate(q, 0.4), 0.72)
    return q / q.mean((0, 1)), grey(q)


# ---------------------------------------------------------------- the materials
def plaster():
    c = saturate(even(fit(colour("Plaster002")), 90), 0.5)
    d = saturate(even(tile(colour("Plaster003"), 2), 120), 0.35)
    st = fit(colour("Concrete032"))
    st = grey(st) / grey(st).mean()
    c = c / c.mean() * (0.65 + 0.35 * d / d.mean())
    c *= (1 + 0.22 * (blur(st, 3) - 1))[..., None]
    h = 0.55 * tile(height("Plaster002"), 2) + 0.45 * tile(height("Plaster003"), 2)
    return c, h


def ashlar():  # squared granite in 30 cm courses, thin joints
    S = 2.4
    ident, d, fx, fy, n = courses(S, 8, (4, 5), 0.008, 0.2, 0.004)
    g, gh = granite(S, 0.006)
    tone = pick(n, 0.8, 1.14)[ident]
    warm = np.clip(rng.normal(0.35, 0.35, n), 0, 1).astype(np.float32)[ident]
    c = g * tone[..., None] * (1 + warm[..., None] * np.array([0.12, 0.0, -0.2], np.float32))
    st = faces(fit(colour("Concrete032")), ident, n, S, 700)
    st = saturate(st / st.mean((0, 1)), 0.6)
    c *= st**0.8
    j = step(0.0, 0.006, d + (noise(200, 2) - 0.5) * 0.006)
    mortar = fit(colour("Plaster003"))
    mortar = mortar / mortar.mean() * 0.95
    c = c * j[..., None] + mortar * 0.72 * (1 - j[..., None])
    c *= (0.72 + 0.28 * step(-0.002, 0.03, d))[..., None]
    h = j * (0.72 + 0.16 * step(0, 0.02, d) + 0.06 * (pick(n, 0, 1)[ident] - 0.5)) + 0.1 * unit(gh) * j
    return c, h


def granite_face():  # window frames, steps, kerbs
    g, gh = granite(1.2, 0.0045)
    st = fit(colour("Concrete032"))
    c = g * saturate(st / st.mean((0, 1)), 0.5) ** 0.7
    return c, 0.75 * unit(gh) + 0.25 * height_of("Concrete032")


def height_of(name, times=1):
    return tile(height(name), times)


def split_granite():  # "perpianho": split-faced granite blocks, the usual wall of the region
    c = fit(colour("Bricks076C"))
    h = fit(height("Bricks076C"))
    y = np.clip((c[..., 1] - c[..., 2]) / np.maximum(grey(c), 0.01), 0, 2)  # moss is yellow-green
    moss = step(0.55, 1.1, y)
    c = saturate(c, 0.42)
    c = contrast(c / c.mean((0, 1)), 0.62)
    c *= (1 - 0.25 * moss)[..., None]
    g, _ = granite(2.4, 0.007)
    c = c * g**0.6 * np.array([1.05, 1.0, 0.9], np.float32)
    tone = blur(noise(12, 2), 30)
    c *= (0.86 + 0.28 * tone)[..., None]
    c *= (0.62 + 0.38 * step(0.12, 0.5, h))[..., None]
    return c, h


def roof_tiles():  # clay tiles with a rolled edge, 22 cm wide and 36 cm showing
    src, sh = fit(colour("RoofingTiles013A"), 2080), fit(height("RoofingTiles013A"), 2080)
    k = 160  # 13 x 13 tiles in the scan
    y0 = 62
    cut = lambda im: cv2.resize(np.roll(im, -y0, 0)[: 8 * k], (N, N), interpolation=cv2.INTER_CUBIC)
    c, h = cut(src), unit(cut(sh))
    x, y = grid()
    ident = (np.floor(y * 8) * 13 + np.floor((x * 13 + 0.02) % 13)).astype(np.int32)
    tone = np.clip(rng.normal(1, 0.1, 104), 0.72, 1.24).astype(np.float32)[ident]
    hue = rng.normal(0, 0.05, 104).astype(np.float32)[ident][..., None]
    c = even(np.minimum(c, np.percentile(c[::4, ::4], 98, (0, 1))), 200, 0.7)  # the scan has bright specks
    c = saturate(c / c.mean((0, 1)), 0.6)
    c = contrast(c, 1.5) * tone[..., None] * (1 + hue * np.array([0.3, -0.2, -1.2], np.float32))
    old = fit(colour("Concrete032"))
    old = grey(old) / grey(old).mean()
    lichen = step(0.52, 0.74, noise(18, 5)) * step(0.35, 0.7, noise(5, 3))
    c = c * (0.7 + 0.3 * old[..., None] ** 1.4)
    c = paint(c, (0.62, 0.72, 0.78), lichen * 0.5)
    soot = step(0.5, 0.85, noise(40, 4)) * 0.35
    c *= (1 - soot * step(0.75, 0.2, h))[..., None]
    fy = 1 - (y * 8) % 1.0  # 0 at the lower edge of a tile
    c *= (0.72 + 0.28 * step(0.0, 0.05, fy) * step(0.0, 0.03, 1 - fy))[..., None]
    c *= (0.66 + 0.34 * step(0.0, 0.6, h))[..., None]
    return c, h


def asphalt():
    c = saturate(even(tile(colour("Asphalt010"), 2), 60), 0.35)
    big = fit(colour("Asphalt026C"))
    c = c / c.mean() * (0.55 + 0.45 * grey(big) / grey(big).mean())[..., None]
    g = tile(colour("Gravel004"), 9)
    c *= (0.72 + 0.28 * grey(g) / grey(g).mean())[..., None]
    return c, 0.6 * height_of("Asphalt010", 2) + 0.4 * tile(height("Gravel004"), 9)


def setts():  # granite cubes of the old streets
    c, h = fit(colour("PavingStones033")), fit(height("PavingStones033"))
    stone = step(0.35, 0.6, h)
    g, _ = granite(1.6, 0.005)
    s = saturate(c, 0.35)
    s = s / s.mean((0, 1)) * g**0.7 * np.array([1.04, 1.0, 0.92], np.float32)
    ident = cv2.connectedComponents((stone > 0.5).astype(np.uint8))[1]
    tone = pick(ident.max() + 1, 0.8, 1.2)
    tone[0] = 1
    s *= blur(tone[ident], 3)[..., None]
    j = c / c.mean((0, 1)) * np.array([0.42, 0.38, 0.27], np.float32)
    return s * stone[..., None] + j * (1 - stone[..., None]), h


def voronoi(cells, jitter):
    p = (np.stack(np.meshgrid(np.arange(cells), np.arange(cells)), -1).reshape(-1, 2) + 0.5).astype(np.float64)
    p[:, 0] += 0.5 * (np.arange(len(p)) // cells % 2)
    p = (p + rng.uniform(-jitter, jitter, p.shape)) % cells
    x, y = grid()
    d, k = cKDTree(p, boxsize=cells).query(np.stack([x * cells, y * cells], -1).reshape(-1, 2) % cells, 2,
                                           p=4, workers=2)
    return (k[:, 0].reshape(N, N), (d[:, 1] - d[:, 0]).reshape(N, N).astype(np.float32), len(p))


def calcada():  # Portuguese paving: limestone cubes of 5 cm set in sand
    S = 1.6
    ident, e, n = voronoi(30, 0.24)
    e = e + (noise(220, 2) - 0.5) * 0.12
    stone = step(0.05, 0.19, e)
    c = faces(even(fit(colour("Marble001")), 200), ident, n, S, 900, True)
    t = np.clip(rng.normal(1, 0.075, n), 0.7, 1.2).astype(np.float32)[ident]
    w = pick(n, -1, 1)[ident][..., None]
    c = contrast(c / c.mean((0, 1)), 1.25) * t[..., None] * (1 + w * np.array([0.02, 0.0, -0.05], np.float32))
    grit = fit(colour("Concrete032"))
    c *= (0.6 + 0.4 * grey(grit) / grey(grit).mean())[..., None]
    sand = fit(colour("Ground026"))
    sand = sand / sand.mean((0, 1)) * np.array([0.36, 0.31, 0.24], np.float32)
    c = c * stone[..., None] + sand * (1 - stone[..., None])
    h = stone * (0.72 + 0.28 * step(0.1, 0.5, e)) + 0.12 * (pick(n, 0, 1)[ident] - 0.5) * stone
    return c, unit(h, 0, 100)


def slabs():  # sawn granite slabs, 40 x 40 cm
    S = 1.6
    ident, d, _, _, n = courses(S, 4, 4, 0.005, 0.0, 0.002)
    g, gh = granite(S, 0.0045)
    st = faces(fit(colour("Concrete032")), ident, n, S, 800)
    c = g**0.9 * pick(n, 0.9, 1.1)[ident][..., None] * saturate(st / st.mean((0, 1)), 0.4) ** 0.6
    j = step(0.0, 0.004, d)
    dirt = np.array([0.3, 0.28, 0.23], np.float32)
    c = c * j[..., None] + dirt * (1 - j[..., None])
    c *= (0.86 + 0.14 * step(0, 0.05, d))[..., None]
    return c, j * (0.86 + 0.14 * unit(gh))


def sheet():  # ribbed metal sheet
    x, y = grid()
    c = saturate(even(fit(colour("Metal002")), 200), 0.3)
    c = contrast(c / c.mean((0, 1)), 0.45)
    f = (y * 8) % 1.0
    rib = step(0, 0.1, f) * step(0.44, 0.34, f)
    c *= (0.8 + 0.2 * np.minimum(step(0, 0.05, np.abs(f - 0.05)), step(0, 0.05, np.abs(f - 0.39))))[..., None]
    streak = blur(noise(64, 2), 6)
    c *= (0.93 + 0.14 * streak)[..., None]
    return c, 0.94 * rib + 0.06 * noise(90, 2)


def azulejo():
    c, h = fit(colour("Tiles101")), fit(height("Tiles101"))
    x, y = grid()
    ident = (np.floor(y * 8) * 8 + np.floor(x * 8)).astype(np.int32)
    return c * pick(64, 0.9, 1.05)[ident][..., None], h


def bricks():
    c, h = fit(colour("Bricks029")), fit(height("Bricks029"))
    return saturate(c / c.mean((0, 1)), 0.4), h


def boards():  # painted or oiled boards, 15 cm, upright
    x, y = grid()
    w = np.rot90(fit(colour("Wood049"))).copy()
    wh = np.rot90(fit(height("Wood049"))).copy()
    ident = np.floor(x * 8).astype(np.int32)
    ox = pick(8, 0, N)
    c = look_up(w, x * N * 1.4 + ox[ident], y * N + ox[ident] * 1.7)
    g = look_up(wh, x * N * 1.4 + ox[ident], y * N + ox[ident] * 1.7)
    c = saturate(c / c.mean((0, 1)), 0.4)
    c = contrast(c, 0.8) * pick(8, 0.88, 1.1)[ident][..., None]
    fx = (x * 8) % 1.0
    j = step(0.0, 0.035, np.minimum(fx, 1 - fx))
    return c * (0.35 + 0.65 * j)[..., None], j * (0.75 + 0.25 * g)


def bark():
    c = fit(lin(read(f"{SRC}/EzTree/willow_color.jpg")[:, :, ::-1].astype(np.float32) / 255))
    d = fit(lin(read(f"{SRC}/EzTree/oak_color.jpg")[:, :, ::-1].astype(np.float32) / 255))
    o = fit(read(f"{SRC}/EzTree/oak_ao.jpg", cv2.IMREAD_GRAYSCALE).astype(np.float32) / 255)
    c, d = even(c, 160), even(d, 120)
    c = saturate(c / c.mean((0, 1)), 0.7) * 0.4 + saturate(d / d.mean((0, 1)), 0.6) * 0.6
    return c, unit(o * 0.7 + 0.3 * unit(grey(d)))


def concrete():
    a, b = colour("Concrete034"), fit(colour("Concrete032"))
    a = fit(np.concatenate([a, a]))
    c = a / a.mean((0, 1)) * saturate(b / b.mean((0, 1)), 0.6) ** 0.8
    ah = height("Concrete034")
    return c, 0.5 * fit(np.concatenate([ah, ah])) + 0.5 * height_of("Concrete032")


def meadow():
    a, b = tile(colour("Grass004"), 2), even(fit(colour("Ground037")), 260, 0.6)
    k = 0.5
    c = saturate(a / a.mean((0, 1)), 0.5) ** k * (b / b.mean((0, 1)))
    return c, 0.6 * height_of("Grass004", 2) + 0.4 * height_of("Ground037")


def lawn():
    a = tile(colour("Grass004"), 2)
    b = even(fit(colour("Ground037")), 160)
    return saturate(a / a.mean((0, 1)), 0.4) * (b / b.mean((0, 1))) ** 0.35, height_of("Grass004", 2)


def litter():  # forest floor
    c = even(fit(colour("Ground042")), 300, 0.6)
    g = fit(colour("Ground003"))
    k = step(0.5, 0.72, noise(6, 4))
    c = c / c.mean((0, 1)) * np.array([1.0, 1.0, 1.0], np.float32)
    g = g / g.mean((0, 1)) * np.array([0.72, 1.3, 0.8], np.float32)
    return c * (1 - 0.7 * k[..., None]) + g * 0.7 * k[..., None], 0.7 * height_of("Ground042") + 0.3 * height_of(
        "Ground003")


def furrows():  # ploughed soil, 4 furrows
    x, y = grid()
    f = 0.5 + 0.5 * np.sin((y + (noise(9, 3) - 0.5) * 0.02) * 2 * np.pi * 4)
    clod = blur(tile(height("Gravel004"), 1.5), 3)
    c = tile(colour("Ground026"), 1)
    c = c / c.mean((0, 1)) * (0.62 + 0.55 * clod)[..., None] * (0.7 + 0.45 * f)[..., None]
    d = even(fit(colour("Ground042")), 200)
    c = c * (0.6 + 0.4 * saturate(d / d.mean((0, 1)), 0.4))
    return c, 0.62 * f + 0.38 * clod


def gravel():
    c = even(fit(colour("Gravel004")), 150)
    return saturate(c / c.mean((0, 1)), 0.8), fit(height("Gravel004"))


def rock():
    c = even(fit(colour("Rock034")), 260, 0.7)
    return saturate(c / c.mean((0, 1)), 0.45), fit(height("Rock034"))


# ---------------------------------------------------------------- leaves
def cutouts(name):
    """Single leaves (or whole twigs) of a twig picture: linear RGB and mask."""
    im = read(f"{SRC}/EzTree/{name}.png", cv2.IMREAD_UNCHANGED)
    if im.shape[2] == 3:
        sys.exit(name + " has no mask")
    return lin(im[:, :, 2::-1].astype(np.float32) / 255), im[:, :, 3].astype(np.float32) / 255


def recolour(c, a, rgb, keep=0.35):
    """Keeps the light and shade of the photo and moves its colour to rgb (linear)."""
    g = grey(c)
    m = float((g * a).sum() / max(a.sum(), 1))
    own = c / np.maximum(g[..., None], 1e-3)
    to = np.array(rgb, np.float32)
    want = to / grey(to)
    return (own * keep + want * (1 - keep)) * (g / m * grey(to))[..., None]


class Sheet:
    def __init__(self, n):
        self.c = np.zeros((n, n, 3), np.float32)
        self.a = np.zeros((n, n), np.float32)
        self.h = np.zeros((n, n), np.float32)
        self.n = n

    def put(self, c, a, centre, size, angle, shade=1.0, stretch=1.0, wrap=False, z=0.0, anchor=(0.5, 0.5)):
        """Lays a cut-out down: size is its height on the sheet, in pixels; angle 0 points up."""
        h, w = a.shape
        s = size / h
        m = np.float32([[s * stretch, 0], [0, s]])
        r = np.float32([[np.cos(angle), -np.sin(angle)], [np.sin(angle), np.cos(angle)]]) @ m
        o = np.float32(centre) - r @ np.float32([w * anchor[0], h * anchor[1]])
        cor = np.float32([[0, 0], [w, 0], [0, h], [w, h]]) @ r.T + o
        x0, y0 = np.floor(cor.min(0)).astype(int) - 1
        x1, y1 = np.ceil(cor.max(0)).astype(int) + 1
        if s < 0.5:  # shrink properly first
            k = max(s * 1.3, 0.02)
            c, a = [cv2.resize(q, (max(2, int(w * k)), max(2, int(h * k))), interpolation=cv2.INTER_AREA) for q in (c, a)]
            r = r @ np.float32([[w / a.shape[1], 0], [0, h / a.shape[0]]])
        M = np.concatenate([r, (o - np.float32([x0, y0]))[:, None]], 1)
        pc = cv2.warpAffine(c * a[..., None], M, (x1 - x0, y1 - y0), flags=cv2.INTER_LINEAR)
        pa = cv2.warpAffine(a, M, (x1 - x0, y1 - y0), flags=cv2.INTER_LINEAR)
        for ox in ((-self.n, 0, self.n) if wrap else (0,)):
            for oy in ((-self.n, 0, self.n) if wrap else (0,)):
                X0, Y0, X1, Y1 = max(x0 + ox, 0), max(y0 + oy, 0), min(x1 + ox, self.n), min(y1 + oy, self.n)
                if X1 <= X0 or Y1 <= Y0:
                    continue
                q = np.s_[Y0 - y0 - oy : Y1 - y0 - oy, X0 - x0 - ox : X1 - x0 - ox]
                t = np.s_[Y0:Y1, X0:X1]
                al = pa[q][..., None]
                # a leaf darkens what lies under it
                sh = cv2.GaussianBlur(pa[q], (0, 0), max(1.0, size * 0.03))[..., None] * 0.45
                self.c[t] = self.c[t] * (1 - sh) * (1 - al) + pc[q] * shade
                self.a[t] = np.maximum(self.a[t], pa[q])
                self.h[t] = self.h[t] * (1 - al[..., 0]) + al[..., 0] * z


def leaves_of(name, rgb, keep=0.35):
    """The separate leaves of a twig, upright, cut out of the picture."""
    c, a = cutouts(name)
    c = recolour(c, a, rgb, keep)
    n, lab, st, _ = cv2.connectedComponentsWithStats((a > 0.5).astype(np.uint8), connectivity=4)
    out = []
    for k in range(1, n):
        x, y, w, h, area = st[k]
        if not 900 < area < 12000 or area < 0.45 * w * h:
            continue
        m = (lab[y : y + h, x : x + w] == k).astype(np.float32) * a[y : y + h, x : x + w]
        out.append((c[y : y + h, x : x + w], m))
    return out


def one_leaf(kind, n=256):
    """A drawn leaf outline filled with the surface of a photographed leaf."""
    v, u = np.meshgrid(np.linspace(0, 1, n), np.linspace(-1, 1, n), indexing="ij")
    if kind == "sickle":
        bend = 0.55 * (v - 0.5) ** 2 * 4 - 0.28
        w = 0.42 * np.sin(np.pi * np.clip(1 - v, 0, 1) ** 0.75)
        d = w - np.abs(u - bend)
        mid = np.abs(u - bend)
    elif kind == "lance":
        w = 0.8 * np.sin(np.pi * np.clip(1 - v, 0, 1) ** 0.85)
        d, mid = w - np.abs(u), np.abs(u)
    else:  # lobed, like plane and vine leaves
        x, y = u, (0.62 - v) * 2
        r, t = np.hypot(x, y), np.arctan2(x, y)
        lobe = np.full_like(r, 0.3)  # five pointed lobes with a toothed edge
        for k, size, wide in ((0, 1.0, 0.42), (0.95, 0.88, 0.4), (-0.95, 0.88, 0.4), (1.95, 0.6, 0.42), (-1.95, 0.6, 0.42)):
            lobe = np.maximum(lobe, size * (1 - np.clip(np.abs(t - k) / wide, 0, 1)) ** 0.75)
        lobe = np.maximum(lobe, 0.52 * step(2.6, 2.2, np.abs(t))) + 0.035 * np.abs(np.sin(t * 11))
        d = lobe - r
        mid = np.min([np.where(np.cos(t - k) > 0, np.abs(np.sin(t - k)) * r, 1) for k in (0, 0.95, -0.95, 1.95, -1.95)], 0)
    a = step(-0.02, 0.04, d).astype(np.float32)
    g = 0.86 + 0.2 * step(0, 0.35, d) - 0.12 * step(0.06, 0.0, mid) + 0.22 * u * (1 if kind != "lobed" else 0.5)
    return g.astype(np.float32), a


def spray(kind):
    """One picture of foliage: twigs and leaves around the middle, darker inside and below."""
    n = OUT
    s = Sheet(n)
    mid = n / 2

    def twigs(name, rgb, rings, keep=0.45, stretch=1.0, spread=2 * np.pi, foot=(0.5, 0.98)):
        c, a = cutouts(name)
        c = recolour(c, a, rgb, keep)
        for r0, size, count, shade in rings:
            for k in range(count):
                t = (k + rng.uniform(-0.3, 0.3)) / count * spread + (0 if spread < 6 else rng.random() * 0.3)
                o = (mid + r0 * n * np.sin(t), mid - r0 * n * np.cos(t))
                mir = c if rng.random() < 0.5 else c[:, ::-1]
                ma = a if mir is c else a[:, ::-1]
                f = foot if mir is c else (1 - foot[0], foot[1])
                s.put(mir, ma, o, size * n * rng.uniform(0.86, 1.08), t + rng.uniform(-0.25, 0.25),
                      shade * rng.uniform(0.86, 1.12), stretch, anchor=f)

    def scatter(g, a, rgb, count, size, stretch, turn=None, keep=0.0):
        to = np.array(rgb, np.float32)
        phase = rng.random() * 6
        for k in range(count):
            t, r = rng.random() * 2 * np.pi, rng.random() ** 0.6 * 0.42
            r *= 0.9 + 0.1 * np.sin(5 * t + phase) * np.cos(3 * t)
            o = (mid + r * n * np.cos(t), mid + r * n * np.sin(t))
            f = 0.45 + 0.62 * k / count
            c = to * f * rng.uniform(0.8, 1.2)
            if rng.random() < 0.1:
                c = c * np.array([1.5, 1.2, 0.8], np.float32)
            ang = rng.random() * 2 * np.pi if turn is None else turn + rng.uniform(-0.7, 0.7)
            s.put(g[..., None] * c, a, o, size * n * rng.uniform(0.75, 1.2), ang, 1.0, stretch)

    if kind == "oak":
        twigs("oak", (0.085, 0.13, 0.03), [(-0.04, 0.54, 11, 0.55), (-0.06, 0.5, 9, 0.8), (-0.1, 0.44, 7, 1.0),
                                           (-0.12, 0.34, 5, 1.1)], foot=(0.3, 0.97))
    elif kind == "plane":
        g, a = one_leaf("lobed")
        scatter(g, a, (0.12, 0.18, 0.045), 240, 0.17, 1.0)
        c, m = cutouts("oak")
        c = recolour(c, m, (0.13, 0.19, 0.045), 0.4)
        for k in range(9):
            t = k / 9 * 2 * np.pi + 0.3
            r0 = -0.1 if k % 2 else 0.05
            s.put(c, m, (mid + r0 * n * np.sin(t), mid - r0 * n * np.cos(t)), 0.4 * n, t, 1.0, anchor=(0.3, 0.97))
        scatter(g, a, (0.14, 0.205, 0.05), 90, 0.13, 1.0)
    elif kind == "pine":
        twigs("pine", (0.045, 0.07, 0.025), [(0.0, 0.5, 9, 0.6), (0.03, 0.45, 8, 0.85), (0.0, 0.34, 6, 1.05)])
    elif kind == "eucalypt":
        g, a = one_leaf("sickle")
        scatter(g, a, (0.12, 0.165, 0.085), 520, 0.17, 0.36, np.pi)
    elif kind == "olive":
        g, a = one_leaf("lance")
        scatter(g, a, (0.115, 0.14, 0.075), 900, 0.085, 0.3)
    elif kind == "cypress":
        c, m = cutouts("pine")
        c = recolour(c, m, (0.03, 0.05, 0.02), 0.3)
        for k in range(46):
            t, r = rng.random() * 2 * np.pi, rng.random() ** 0.6 * 0.3
            o = (mid + r * n * np.cos(t), mid + 0.1 * n + r * n * np.sin(t))
            s.put(c, m, o, 0.32 * n, rng.uniform(-0.45, 0.45), 0.5 + 0.6 * k / 46, 0.7, anchor=(0.5, 0.7))
    elif kind == "vine":
        g, a = one_leaf("lobed")
        scatter(g, a, (0.125, 0.19, 0.04), 150, 0.24, 1.0)
    elif kind == "shrub":
        twigs("ash", (0.06, 0.11, 0.025), [(0.0, 0.5, 13, 0.5), (0.03, 0.46, 12, 0.72), (0.0, 0.38, 10, 0.95),
                                           (0.0, 0.26, 8, 1.1)], foot=(0.42, 0.75))
    elif kind == "palm":
        g, a = one_leaf("lance")
        for sd in (-1, 1):
            for k in range(70):
                t = k / 69
                l = 0.47 * np.sin(np.pi * min(1.0, 0.12 + t * 0.86))
                o = ((0.03 + t * 0.92) * n, mid)
                ang = np.pi / 2 - sd * (1.12 - 0.55 * t)
                s.put(g[..., None] * np.array([0.075, 0.115, 0.03], np.float32) * rng.uniform(0.7, 1.25), a, o,
                      max(l, 0.05) * n, ang, 1.0, 0.017 / max(l, 0.08), anchor=(0.5, 0.99))
        cv2.line(s.c, (0, int(mid)), (int(0.97 * n), int(mid)), (0.22, 0.25, 0.08), 9)
        cv2.line(s.a, (0, int(mid)), (int(0.97 * n), int(mid)), 1.0, 9)
    a = np.clip(s.a, 0, 1)
    # colour runs on under the edge, so that no dark rim shows
    c, w = s.c.copy(), a.copy()
    c[a < 0.5] = 0
    w[a < 0.5] = 0
    fill, fw = c.copy(), w.copy()
    for q in (2, 5, 12, 40, 120):
        b, bw = cv2.GaussianBlur(fill, (0, 0), q), cv2.GaussianBlur(fw, (0, 0), q)
        m = (fw < 0.02) & (bw > 1e-4)
        fill[m] = (b / np.maximum(bw, 1e-4)[..., None])[m]
        fw[m] = 1
    solid = a >= 0.5
    out = np.where(solid[..., None], s.c, fill)
    return out, a


def foliage(times, seeds, rgb):
    """Leaves lying over each other all across the picture."""
    s = Sheet(OUT)
    c, a = cutouts("ash")
    c = recolour(c, a, rgb, 0.4)
    for k in range(seeds):
        z = k / seeds
        s.put(c, a, rng.random(2) * OUT, OUT * times * rng.uniform(0.8, 1.2), rng.random() * 2 * np.pi,
              0.3 + 0.8 * z * rng.uniform(0.85, 1.15), 1.0, True, z)
    return s


def hedge():
    s = foliage(0.26, 900, (0.055, 0.1, 0.022))
    c = s.c + (1 - s.a[..., None]) * np.array([0.008, 0.012, 0.004], np.float32)
    return fit(c), fit(s.h)


def crop():  # rows of a leafy crop over soil
    c, h = furrows()
    c, h = fit(c, OUT), fit(h, OUT)
    c = c / c.mean((0, 1)) * np.array([0.17, 0.115, 0.07], np.float32)
    s = Sheet(OUT)
    q, m = cutouts("oak")
    q = recolour(q, m, (0.11, 0.2, 0.035), 0.35)
    e, f = cutouts("ash")
    e = recolour(e, f, (0.12, 0.21, 0.04), 0.35)
    for k in range(520):
        row = rng.integers(0, 3)
        y = (row + 0.5) / 3 + rng.normal(0, 0.055)
        w, a = (q, m) if rng.random() < 0.6 else (e, f)
        s.put(w, a, (rng.random() * OUT, (y % 1) * OUT), OUT * 0.15 * rng.uniform(0.7, 1.2),
              rng.random() * 2 * np.pi, 0.45 + 0.65 * k / 520, 1.0, True, 0.5 + 0.5 * k / 520)
    al = np.clip(s.a, 0, 1)[..., None]
    return fit(c * (1 - al) + s.c), fit(h * 0.35 * (1 - al[..., 0]) + s.h * al[..., 0])


# name: maker, average colour (linear) that the C++ tints expect; one number = brightness only
GREY = 0.7417
MATERIALS = {
    "plaster": (plaster, (GREY, GREY, GREY)),
    "ashlar": (ashlar, (0.531, 0.486, 0.428)),
    "granite": (granite_face, (0.62, 0.585, 0.54)),
    "tile": (roof_tiles, (0.62, 0.56, 0.51)),
    "asphalt": (asphalt, (0.0874, 0.0865, 0.0892)),
    "sett": (setts, (0.31, 0.292, 0.266)),
    "calcada": (calcada, (0.56, 0.535, 0.48)),
    "paver": (slabs, (0.56, 0.542, 0.512)),
    "metal": (sheet, (0.72, 0.72, 0.72)),
    "azulejo": (azulejo, None),
    "brick": (bricks, (0.68, 0.62, 0.58)),
    "wood": (boards, (0.6, 0.6, 0.6)),
    "bark": (bark, (0.4, 0.35, 0.3)),
    "concrete": (concrete, (0.62, 0.606, 0.572)),
    "meadow": (meadow, (0.27, 0.315, 0.13)),
    "forest": (litter, (0.2, 0.165, 0.062)),
    "soil": (furrows, (0.26, 0.168, 0.104)),
    "gravel": (gravel, (0.31, 0.27, 0.21)),
    "crop": (crop, 0.17),
    "hedge": (hedge, (0.078, 0.118, 0.036)),
    "rock": (rock, (0.333, 0.312, 0.277)),
    "turf": (lawn, (0.27, 0.327, 0.134)),
    "split": (split_granite, (0.4, 0.37, 0.32)),
}
LEAVES = ["oak", "plane", "pine", "eucalypt", "olive", "cypress", "palm", "vine", "shrub"]


def save(path, im, q, half=True):
    opt = [cv2.IMWRITE_JPEG_QUALITY, q, cv2.IMWRITE_JPEG_OPTIMIZE, 1]
    if im.ndim == 3 and not half:
        opt += [cv2.IMWRITE_JPEG_SAMPLING_FACTOR, cv2.IMWRITE_JPEG_SAMPLING_FACTOR_444]
    cv2.imwrite(path, im, opt)


def main():
    global SRC, DST, rng
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    SRC = sys.argv[1]
    DST = sys.argv[2] if len(sys.argv) > 2 else "data/textures"
    only = sys.argv[3:]
    os.makedirs(DST, exist_ok=True)
    total = 0
    for k, (name, (make, mean)) in enumerate(MATERIALS.items()):
        if only and name not in only:
            continue
        rng = np.random.default_rng(100 + k)
        c, h = make()
        c, h = fit(c.astype(np.float32), OUT), fit(h.astype(np.float32), OUT)
        if mean:
            for _ in range(3):  # clipping moves the average a little
                now = c.mean((0, 1)) if np.ndim(mean) else grey(c).mean()
                c = np.clip(c * (np.array(mean, np.float32) / now), 0, 1)
        save(f"{DST}/{name}_c.jpg", (srgb(c) * 255 + 0.5).astype(np.uint8)[:, :, ::-1], 84)
        save(f"{DST}/{name}_h.jpg", (unit(h, 0.02, 99.98) * 255 + 0.5).astype(np.uint8), 88)
        size = [os.path.getsize(f"{DST}/{name}_{q}.jpg") for q in "ch"]
        total += sum(size)
        print(f"{name:9s} {size[0] // 1024:4d} + {size[1] // 1024:4d} KB   mean {c.mean((0, 1)).round(3)}")
    for k, name in enumerate(LEAVES):
        if only and "leaf_" + name not in only:
            continue
        rng = np.random.default_rng(200 + k)
        c, a = spray(name)
        save(f"{DST}/leaf_{name}_c.jpg", (srgb(c) * 255 + 0.5).astype(np.uint8)[:, :, ::-1], 84)
        save(f"{DST}/leaf_{name}_a.jpg", (a * 255 + 0.5).astype(np.uint8), 82)
        size = [os.path.getsize(f"{DST}/leaf_{name}_{q}.jpg") for q in "ca"]
        total += sum(size)
        print(f"leaf {name:9s} {size[0] // 1024:4d} + {size[1] // 1024:4d} KB   covered {a.mean():.2f}")
    print("total", total // 1024, "KB")


if __name__ == "__main__":
    main()
