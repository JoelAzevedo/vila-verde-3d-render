#!/usr/bin/env python3
"""Builds data/textures from free photo scans (see docs/DATA.md for the list and the licences).

    pip install numpy scipy opencv-python-headless
    python3 tools/make_textures.py SCANS_DIR [data/textures] [names...]

SCANS_DIR holds one folder per ambientCG material (Bricks008/Bricks008_Color.jpg, ...) and EzTree/ with
the bark and twig pictures. The program itself does not need this script: its output is in the repository.

Every material becomes two pictures, 1024 x 1024, that repeat without a seam:
  NAME_c.jpg  colour, scaled to the average that the tints in the C++ code expect
  NAME_h.jpg  height, from which the program derives the bumps and the shadows in the joints
Leaves become a colour picture, a mask, and a picture of which way each leaf of the twig faces (red: to the right,
green: up) and how much light comes through it (blue).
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


def rubble():  # old granite walls: blocks of every size, small stones in the gaps, sandy joints
    S, n = 3.2, 64  # 5 cm cells
    ident = -np.ones((n, n), np.int32)
    count = 0
    for tries, wide, tall in ((260, (10, 19), (6, 10)), (900, (6, 13), (4, 8)), (4000, (3, 8), (2, 5)), (9000, (1, 4), (1, 3)), (30000, (1, 2), (1, 2))):
        for _ in range(tries):
            w, h = int(rng.integers(wide[0], wide[1] + 1)), int(rng.integers(tall[0], tall[1] + 1))
            x, y = np.ix_((np.arange(h) + rng.integers(n)) % n, (np.arange(w) + rng.integers(n)) % n)
            if (ident[x, y] < 0).all():
                ident[x, y] = count
                count += 1
    for y, x in np.argwhere(ident < 0):
        ident[y, x] = count
        count += 1
    x, y = grid()
    x = x + (noise(12, 3) - 0.5) * 0.09 / S + (noise(60, 2) - 0.5) * 0.02 / S  # no edge is quite straight
    y = y + (noise(12, 3) - 0.5) * 0.09 / S + (noise(60, 2) - 0.5) * 0.02 / S
    ident = ident[(y * n).astype(np.int32) % n, (x * n).astype(np.int32) % n]
    e = np.zeros((N, N), np.uint8)
    for a in (0, 1):
        for s in (1, -1):
            e |= (ident != np.roll(ident, s, a)).astype(np.uint8)
    p = 128
    d = cv2.distanceTransform(1 - cv2.copyMakeBorder(e, p, p, p, p, cv2.BORDER_WRAP), cv2.DIST_L2, 5)[p:-p, p:-p] * S / N
    g, gh = granite(S, 0.007)
    st = faces(fit(colour("Concrete032")), ident, count, S, 620, turn=True)
    st = saturate(st / st.mean((0, 1)), 0.5)
    tone, warm = pick(count, 0.66, 1.2)[ident], np.clip(rng.normal(0.55, 0.3, count), 0, 1.2).astype(np.float32)[ident]
    c = g * st**1.3 * tone[..., None] * (1 + warm[..., None] * np.array([0.16, 0.0, -0.26], np.float32))
    lichen = step(0.62, 0.86, noise(20, 4)) * 0.5
    c = c * (1 - lichen[..., None] * np.array([0.45, 0.42, 0.36], np.float32))
    edge = d + (noise(160, 2) - 0.5) * 0.012
    j = step(0.004, 0.013, edge)
    mortar = fit(colour("Plaster003"))
    mortar = mortar / mortar.mean() * np.array([0.98, 0.84, 0.64], np.float32) * (0.7 + 0.4 * noise(40, 3))[..., None]
    c = c * j[..., None] + mortar * (1 - j[..., None])
    c *= (0.62 + 0.38 * step(0.0, 0.02, np.abs(edge - 0.006)))[..., None]  # dark line where stone and mortar part
    bulge = step(0, 0.09, d) ** 0.7
    h = j * (0.3 + 0.38 * bulge + 0.22 * pick(count, 0, 1)[ident]) + 0.12 * unit(blur(gh, 2)) * j + 0.1 * noise(48, 4) * j
    return c, h


def blocks():  # fronts of old houses: big squared granite blocks in uneven courses, grey joints, a chink stone here and there
    S, n = 4.0, 50  # 8 cm cells
    ident = -np.ones((n, n), np.int32)
    count = 0
    for tries, wide, tall in ((700, (9, 17), (5, 6)), (1500, (6, 13), (4, 5)), (5000, (4, 9), (3, 4)), (9000, (2, 5), (2, 3)), (30000, (1, 3), (1, 2))):
        for _ in range(tries):
            w, h = int(rng.integers(wide[0], wide[1] + 1)), int(rng.integers(tall[0], tall[1] + 1))
            x, y = np.ix_((np.arange(h) + rng.integers(n)) % n, (np.arange(w) + rng.integers(n)) % n)
            if (ident[x, y] < 0).all():
                ident[x, y] = count
                count += 1
    for y, x in np.argwhere(ident < 0):
        ident[y, x] = count
        count += 1
    x, y = grid()
    x = x + (noise(10, 3) - 0.5) * 0.05 / S + (noise(70, 2) - 0.5) * 0.012 / S
    y = y + (noise(10, 3) - 0.5) * 0.05 / S + (noise(70, 2) - 0.5) * 0.012 / S
    ident = ident[(y * n).astype(np.int32) % n, (x * n).astype(np.int32) % n]
    e = np.zeros((N, N), np.uint8)
    for a in (0, 1):
        for s in (1, -1):
            e |= (ident != np.roll(ident, s, a)).astype(np.uint8)
    p = 128
    d = cv2.distanceTransform(1 - cv2.copyMakeBorder(e, p, p, p, p, cv2.BORDER_WRAP), cv2.DIST_L2, 5)[p:-p, p:-p] * S / N
    g, gh = granite(S, 0.008)
    st = faces(fit(colour("Concrete032")), ident, count, S, 460, turn=True)
    st = saturate(st / st.mean((0, 1)), 0.45)
    tone, warm = pick(count, 0.82, 1.14)[ident], np.clip(rng.normal(0.4, 0.28, count), 0, 1.0).astype(np.float32)[ident]
    c = g * st**1.5 * tone[..., None] * (1 + warm[..., None] * np.array([0.13, 0.0, -0.2], np.float32))
    dirt = step(0.55, 0.85, noise(9, 5)) * 0.4  # rain and moss have darkened it in patches
    c = c * (1 - dirt[..., None] * np.array([0.42, 0.4, 0.36], np.float32))
    edge = d + (noise(140, 2) - 0.5) * 0.01
    j = step(0.005, 0.014, edge)
    mortar = fit(colour("Plaster003"))
    mortar = mortar / mortar.mean() * np.array([1.02, 0.97, 0.88], np.float32) * (0.72 + 0.4 * noise(40, 3))[..., None]
    c = c * j[..., None] + mortar * (1 - j[..., None])
    c *= (0.78 + 0.22 * step(0.0, 0.018, np.abs(edge - 0.007)))[..., None]
    bulge = step(0, 0.07, d) ** 0.7
    h = j * (0.45 + 0.28 * bulge + 0.16 * pick(count, 0, 1)[ident]) + 0.14 * unit(blur(gh, 2)) * j + 0.12 * noise(40, 4) * j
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


def laid(S, rows, stones, joint, uneven, wobble, corner, grain, tones, moss, sand):
    """Stones set in courses by hand: every one of its own size, shade and tilt, worn round at the edges."""
    ident, d, fx, fy, n = courses(S, rows, stones, joint, uneven, wobble)
    edge = d + (noise(150, 3) - 0.5) * 0.007
    j = step(-0.002, 0.004, edge)
    g, gh = granite(S, grain)
    st = faces(fit(colour("Concrete032")), ident, n, S, 620, turn=True)
    st = saturate(st / st.mean((0, 1)), 0.45)
    rk = faces(fit(height("Rock034")), ident, n, S, 1500, turn=True)
    tone = np.clip(rng.normal(1.0, tones, n), 0.6, 1.5).astype(np.float32)[ident]
    warm = np.clip(rng.normal(0.12, 0.3, n), -0.6, 0.8).astype(np.float32)[ident][..., None]
    dome = step(0.0, corner, d) ** 0.7
    c = g**0.8 * st**1.1 * tone[..., None] * (1 + warm * np.array([0.09, 0.0, -0.13], np.float32))
    c *= (0.8 + 0.2 * dome + 0.12 * (rk - 0.5))[..., None]  # feet and wheels polish the crown, dirt stays at the rim
    grit = tile(colour("Gravel004"), max(1, S * 2.2))
    grit = saturate(grit / grit.mean((0, 1)), 0.5)
    base = np.array([1.0, 0.91, 0.75], np.float32) * sand * (0.75 + 0.5 * noise(30, 3))[..., None]
    green = step(0.5, 0.72, noise(7, 4)) * moss
    base = base * (1 - green[..., None]) + np.array([0.27, 0.285, 0.15], np.float32) * green[..., None]
    c = c * j[..., None] + grit * base * (1 - j[..., None])
    c *= (0.58 + 0.42 * step(0.0, 0.012, np.abs(edge - 0.001)))[..., None]
    lean = pick(n, -1, 1)[ident] * (fx - 0.5) + pick(n, -1, 1)[ident] * (fy - 0.5)
    h = j * (0.5 + 0.3 * dome + 0.1 * pick(n, 0, 1)[ident] + 0.13 * lean + 0.1 * (rk - 0.5) + 0.04 * unit(gh)) + (1 - j) * 0.16 * noise(180, 2)
    return c, np.clip(h, 0, 1)


def setts():  # the streets of the town: granite, 11 to 12 cm wide and 13 to 19 cm long, in courses
    return laid(2.4, 21, (14, 17), 0.011, 0.17, 0.011, 0.034, 0.004, 0.13, 0.8, 0.42)


def cubes():  # its pavements: granite cubes of 5 to 6 cm in straight rows
    c, h = laid(1.44, 25, (24, 26), 0.007, 0.1, 0.006, 0.016, 0.0035, 0.14, 0.3, 1.15)
    return c, h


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


def lozenge():  # blue and white tiles of 15 cm: medallions in a net of white ribbons. Drawn here, not a scan.
    x, y = grid()
    u, v = x * 2, y * 2  # the pattern repeats every 30 cm; its medallions stand like the pips of a five
    a, b = u - np.round(u), v - np.round(v)
    far = np.abs(a) + np.abs(b) > 0.5
    a, b = np.where(far, u - 0.5 - np.round(u - 0.5), a), np.where(far, v - 0.5 - np.round(v - 0.5), b)
    hi, lo = np.maximum(np.abs(a), np.abs(b)), np.minimum(np.abs(a), np.abs(b))
    r = np.hypot(a, b)
    p, q = (hi + lo) / 2**0.5, (hi - lo) / 2**0.5  # from the middle of a medallion towards a side, and along the side

    def ink(d, soft=0.004):  # 1 where d < 0
        return step(soft, -soft, d)

    white, dark, mid, leaf = (lin(np.float32(c) / 255) for c in
                              ((222, 227, 232), (36, 52, 140), (74, 100, 190), (128, 156, 186)))
    c = np.ones((N, N, 3), np.float32) * white
    body = ink(np.maximum(p - 0.236 - 0.024 * np.abs(np.cos(np.pi * q / 0.118)), hi - 0.375))
    petal = np.minimum(np.hypot(p - 0.17, q), np.hypot(p - 0.175, q - 0.115))
    c = paint(c, mid, body)
    c = paint(c, dark, body * (0.25 + 0.75 * step(0.35, 0.65, 0.5 + 0.5 * np.cos(petal * 2 * np.pi / 0.041))))
    seam = np.maximum(np.abs(q - 0.058) - 0.005, 0.115 - p)  # a light line between two petals
    ray = np.minimum(lo - 0.009, np.minimum(np.hypot(hi - 0.14, lo) - 0.021, np.hypot(hi - 0.23, lo) - 0.019))
    ray = np.maximum(np.minimum(ray, np.hypot(hi - 0.32, lo) - 0.023), np.maximum(0.076 - r, hi - 0.35))
    c = paint(c, white, body * np.maximum(ink(seam) * 0.75, ink(ray)))
    c = paint(c, dark, ink(np.abs(r - 0.05) - 0.013))
    c = paint(c, dark, ink(r - 0.016))
    t = np.arctan2(lo, hi - 0.5)
    k = np.hypot(hi - 0.5, lo)  # the small flower where two ribbons cross
    flower = ink(k - 0.072 * (0.74 + 0.26 * np.abs(np.cos(2 * t))))
    c = paint(c, dark, flower * (1 - ink(np.minimum(np.abs(hi - 0.5), lo) - 0.006)))
    side = 0.5 / 2**0.5 - p  # from the middle of the ribbon; two leaves lie on it near every flower
    k = np.hypot((q - 0.222) / 0.056, (side - 0.024) / 0.015)
    c = paint(c, leaf, ink(k - 1, 0.12))
    c = paint(c, mid, ink(np.abs(k - 0.86) - 0.14, 0.1) * 0.7)
    ident = (np.floor(y * 4) * 4 + np.floor(x * 4)).astype(np.int32)
    c = c * (pick(16, 0.95, 1.04)[ident] * (0.96 + 0.08 * noise(12, 4)))[..., None]
    e = np.minimum(np.minimum((x * 4) % 1, 1 - (x * 4) % 1), np.minimum((y * 4) % 1, 1 - (y * 4) % 1)) * 0.15
    joint = step(0.0012, 0.0004, e)
    c = paint(c, lin(np.float32((172, 176, 178)) / 255), joint * 0.7)
    lean = (rng.random(16) - 0.5)[ident] * ((x * 4) % 1 - 0.5) * 0.3  # none lies quite flat
    return c, 0.8 * step(0.0, 0.0022, e) + 0.1 * lean + 0.04 * noise(20, 3)


def rosette():  # grey-blue and brown tiles of 15 cm: stars, and lozenges between them. Drawn here, not a scan.
    x, y = grid()
    a, b = x * 2 - np.round(x * 2), y * 2 - np.round(y * 2)  # from the middle of the nearest star, which repeat every 30 cm
    r, t = np.hypot(a, b), np.arctan2(b, a)

    def ink(d, soft=0.004):
        return step(soft, -soft, d)

    white, pale, blue, dark, brown = (lin(np.float32(c) / 255) for c in ((206, 205, 197), (176, 187, 189), (120, 140, 150),
                                                                         (84, 102, 116), (118, 92, 80)))
    c = np.ones((N, N, 3), np.float32) * white
    edge = 0.292 + 0.135 * (1 - np.abs(np.sin(4 * t))) ** 1.3
    c = paint(c, dark, ink(r - edge))
    c = paint(c, pale, ink(r - edge + 0.018))
    c = paint(c, blue, ink(np.abs(r - 0.24 - 0.045 * (1 - np.abs(np.sin(4 * t)))) - 0.014))
    c = paint(c, dark, ink(r - 0.13 - 0.055 * np.abs(np.cos(4 * t))))
    c = paint(c, white, ink(r - 0.115 - 0.05 * np.abs(np.cos(4 * t)) ** 1.5))
    c = paint(c, blue, ink(np.abs(np.sin(4 * t)) * r - 0.014) * ink(r - 0.135) * ink(0.05 - r))
    c = paint(c, dark, ink(np.abs(r - 0.042) - 0.01))
    p, q = 0.5 - np.abs(a), 0.5 - np.abs(b)  # from the corner between four stars: four brown lozenges round a small one
    for m, n, s in ((0.142, 0, 0.1), (0, 0.142, 0.1), (0, 0, 0.034)):
        c = paint(c, brown, ink(np.abs(p - m) + np.abs(q - n) - s))
    for m, n in ((0.5, 0.0), (0.0, 0.5)):  # and one more where two stars come close
        k = np.abs(p - m) + np.abs(q - n)
        c = paint(c, brown, ink(k - 0.056))
    c = paint(c, blue, ink(np.abs(np.abs(p - q) - 0.0) - 0.007) * ink(0.2 - p - q) * ink(p + q - 0.3))
    ident = (np.floor(y * 4) * 4 + np.floor(x * 4)).astype(np.int32)
    c = c * (pick(16, 0.93, 1.05)[ident] * (0.92 + 0.16 * noise(10, 4)))[..., None]
    e = np.minimum(np.minimum((x * 4) % 1, 1 - (x * 4) % 1), np.minimum((y * 4) % 1, 1 - (y * 4) % 1)) * 0.15
    c = paint(c, lin(np.float32((150, 146, 136)) / 255), step(0.0013, 0.0004, e) * 0.75)
    lean = (rng.random(16) - 0.5)[ident] * ((x * 4) % 1 - 0.5) * 0.3
    return c, 0.8 * step(0.0, 0.0022, e) + 0.1 * lean + 0.04 * noise(20, 3)


def roughcast():  # render thrown on by hand: lumps of one to four centimetres. Made here, not a scan.
    n, metres = 1024, 1.6
    p = rng.random((9000, 2)) * metres
    r = (0.006 + 0.013 * rng.random(9000) ** 2.2).astype(np.float32)
    q = np.concatenate([p + np.array([i, j]) * metres for i in (-1, 0, 1) for j in (-1, 0, 1)])
    keep = np.all((q > -0.06) & (q < metres + 0.06), 1)
    big = np.tile(r, 9)[keep]
    lift = np.tile(rng.random(9000).astype(np.float32) * 0.006, 9)[keep]
    a = (np.arange(n) + 0.5) / n * metres
    x, y = np.meshgrid(a, a)
    d, k = cKDTree(q[keep]).query(np.stack([x.ravel(), y.ravel()], 1), k=9, workers=-1)
    lump = np.sqrt(np.maximum(big[k] ** 2 - d**2, 0)) * 0.8 + lift[k] * (d < big[k])
    h = fit(blur(lump.max(1).reshape(n, n).astype(np.float32), 1.1) + 0.003 * noise(60, 3, n))
    h = unit(h, 0.5, 99.8)
    pit = np.clip((blur(h, 14) - h) * 1.7, 0, 1)
    c = (0.8 - 0.42 * pit) * (0.96 + 0.08 * noise(9, 4))
    return c[..., None] * np.array([1.0, 0.99, 0.965], np.float32), h


def glazed():  # white glazed tiles, 20 x 12 cm, in straight rows
    x, y = grid()
    ident = (np.floor(y * 10) * 6 + np.floor(x * 6)).astype(np.int32)
    ex = np.minimum((x * 6) % 1, 1 - (x * 6) % 1) * 0.2
    ey = np.minimum((y * 10) % 1, 1 - (y * 10) % 1) * 0.12
    d = np.minimum(ex, ey) - 0.0022
    face = step(0.0, 0.0016, d)
    cloud = noise(20, 4)
    tone = pick(60, 0.93, 1.04)[ident] * (0.95 + 0.1 * cloud)
    grout = 0.3 + 0.16 * noise(60, 3)
    c = (tone * face + grout * (1 - face))[..., None] * np.array([1.0, 0.995, 0.97], np.float32)
    lean = (rng.random(60) - 0.5)[ident] * ((x * 6) % 1 - 0.5) * 0.25  # none lies quite flat
    return c, 0.75 * step(-0.001, 0.004, d) + 0.12 * lean + 0.06 * noise(16, 3)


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
        self.f = np.zeros((n, n, 2), np.float32)  # how far a surface leans to the right and up
        self.layers = np.zeros((n, n), np.float32)  # leaves lying over each other
        self.wood = np.zeros((n, n), np.float32)
        self.n = n

    def put(self, c, a, centre, size, angle, shade=1.0, stretch=1.0, wrap=False, z=0.0, anchor=(0.5, 0.5), face=None,
            tilt=(0.0, 0.0)):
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
            to = (max(2, int(w * k)), max(2, int(h * k)))
            c, a = [cv2.resize(q, to, interpolation=cv2.INTER_AREA) for q in (c, a)]
            if face is not None:
                face = cv2.resize(face, to, interpolation=cv2.INTER_AREA)
            r = r @ np.float32([[w / a.shape[1], 0], [0, h / a.shape[0]]])
        M = np.concatenate([r, (o - np.float32([x0, y0]))[:, None]], 1)
        pc = cv2.warpAffine(c * a[..., None], M, (x1 - x0, y1 - y0), flags=cv2.INTER_LINEAR)
        pa = cv2.warpAffine(a, M, (x1 - x0, y1 - y0), flags=cv2.INTER_LINEAR)
        if face is not None:
            f = cv2.warpAffine(face * a[..., None], M, (x1 - x0, y1 - y0), flags=cv2.INTER_LINEAR)
            cs, sn = np.cos(angle), np.sin(angle)
            pf = np.stack([cs * f[..., 0] + sn * f[..., 1] + tilt[0] * pa, cs * f[..., 1] - sn * f[..., 0] + tilt[1] * pa], -1)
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
                if face is not None:
                    self.f[t] = self.f[t] * (1 - al) + pf[q]
                    self.layers[t] += pa[q]
                    self.wood[t] *= 1 - pa[q]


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


def facing(h, bend=0.3):
    """Which way a leaf faces whose surface stands this high, in half widths. Its tip hangs down a little."""
    n = h.shape[0]
    dy, dx = np.gradient(cv2.GaussianBlur(h.astype(np.float32), (0, 0), n / 90))
    v = np.linspace(1, 0, n)[:, None]
    f = np.stack([-dx * n / 2, dy * n / 2 + bend * (v - 0.35)], -1)
    return np.clip(f, -0.8, 0.8).astype(np.float32)


def one_leaf(kind, n=256):
    """A drawn leaf outline, how light it is, and which way its surface faces."""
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
    g = 0.86 + 0.2 * step(0, 0.35, d) - 0.12 * step(0.06, 0.0, mid)
    h = 0.42 * mid if kind != "lobed" else 0.34 * np.minimum(mid, 0.3) + 0.1 * np.abs(u)
    return g.astype(np.float32), a, facing(h)


def leaf_heart(n=256):
    """Heart-shaped, finely toothed: lime trees."""
    v, u = np.meshgrid(np.linspace(0, 1, n), np.linspace(-1, 1, n), indexing="ij")
    y = 1 - v
    w = np.where(y > 0.3, 0.8 * np.clip(1 - np.clip((y - 0.3) / 0.7, 0, 1) ** 1.6, 0, 1) ** 0.85,
                 0.8 * np.sqrt(np.clip(1 - ((0.3 - y) / 0.3) ** 2, 0, 1))) + 0.02 * np.abs(np.sin(y * 60))
    d = w - np.abs(u)
    a = step(-0.02, 0.05, d).astype(np.float32)
    rib = np.minimum(np.abs(u), np.abs(np.sin((y - np.abs(u) * 0.55) * 14)) * 0.5)
    return (0.9 + 0.16 * step(0, 0.3, d) - 0.13 * step(0.06, 0.0, rib)).astype(np.float32), a, facing(
        0.3 * np.abs(u) + 0.07 * np.minimum(rib, 0.3))


def leaf_fan(n=256):
    """Fan with a notch: ginkgo."""
    v, u = np.meshgrid(np.linspace(0, 1, n), np.linspace(-1, 1, n), indexing="ij")
    y = 1 - v
    r, t = np.hypot(u, y * 1.15), np.abs(np.arctan2(u, y * 1.15 + 1e-6))
    rim = 0.92 + 0.05 * np.sin(t * 17) - 0.3 * step(0.09, 0.0, t)
    d = np.minimum(rim - r, (1.02 - t) * r)
    a = step(-0.01, 0.03, d).astype(np.float32)
    turn = np.arctan2(u, y + 1e-6)
    return (0.94 + 0.12 * np.sin(turn * 46) * 0.4).astype(np.float32), a, facing(0.12 * np.abs(u) + 0.03 * np.cos(turn * 9) * r)


def spray(kind):
    """One leafy branchlet. It grows out of the middle of the lower edge and fills the picture loosely."""
    n = OUT
    s = Sheet(n)
    green = {"oak": (0.085, 0.13, 0.03), "plane": (0.125, 0.185, 0.045), "pine": (0.045, 0.07, 0.025),
             "eucalypt": (0.12, 0.165, 0.085), "olive": (0.125, 0.15, 0.085), "cypress": (0.03, 0.05, 0.02),
             "vine": (0.125, 0.19, 0.04), "shrub": (0.06, 0.11, 0.025), "lime": (0.095, 0.155, 0.032),
             "ginkgo": (0.17, 0.235, 0.05)}

    if kind == "palm":
        g, a, face = one_leaf("lance")
        mid = n / 2
        for sd in (-1, 1):
            for k in range(70):
                t = k / 69
                l = 0.47 * np.sin(np.pi * min(1.0, 0.12 + t * 0.86))
                o = ((0.03 + t * 0.92) * n, mid)
                ang = np.pi / 2 - sd * (1.12 - 0.55 * t)
                s.put(g[..., None] * np.array([0.075, 0.115, 0.03], np.float32) * rng.uniform(0.7, 1.25), a, o,
                      max(l, 0.05) * n, ang, 1.0, 0.017 / max(l, 0.08), anchor=(0.5, 0.99), face=face * 1.4,
                      tilt=(0.15 * (k % 3 - 1), 0.35 * sd))
        cv2.line(s.c, (0, int(mid)), (int(0.97 * n), int(mid)), (0.22, 0.25, 0.08), 9)
        cv2.line(s.a, (0, int(mid)), (int(0.97 * n), int(mid)), 1.0, 9)
        return solid_edges(s)

    # the twigs: a bent stem with side shoots left and right in turn
    #            side shoots, their length, angle off the stem, leaves per shoot, leaf length, leaf width, droop
    plan = {"oak": (8, 0.4, 1.0, 3, 0.21, 1.0, 0.0), "plane": (8, 0.44, 1.1, 4, 0.15, 1.0, 0.1),
            "pine": (10, 0.36, 0.85, 2, 0.26, 1.0, 0.0), "eucalypt": (9, 0.46, 0.95, 7, 0.19, 0.34, 0.65),
            "olive": (13, 0.44, 0.95, 12, 0.095, 0.3, 0.0), "cypress": (16, 0.36, 0.6, 3, 0.26, 0.7, 0.0),
            "vine": (7, 0.4, 1.1, 3, 0.21, 1.0, 0.2), "shrub": (11, 0.44, 0.95, 3, 0.19, 1.0, 0.0),
            "lime": (8, 0.5, 1.15, 5, 0.1, 0.95, 0.3), "ginkgo": (10, 0.44, 1.2, 6, 0.085, 1.0, 0.1)}[kind]
    shoots, length, off, leaves, size, wide, droop = plan
    if kind in ("oak", "pine", "cypress", "shrub"):
        name = {"cypress": "pine", "shrub": "ash"}.get(kind, kind)
        c, a = cutouts(name)
        # the light on the photo tells how the leaves lie
        dy, dx = np.gradient(cv2.GaussianBlur(grey(c) / max(float(grey(c)[a > 0.5].mean()), 1e-3) * a, (0, 0), a.shape[0] / 180))
        face = np.clip(np.stack([-dx, dy], -1) * a.shape[0] / 45, -0.6, 0.6).astype(np.float32)
        cut = [(recolour(c, a, green[kind], 0.4), a, {"oak": (0.3, 0.97), "ash": (0.42, 0.98)}.get(name, (0.5, 0.98)), face)]
        cut.append((cut[0][0][:, ::-1], a[:, ::-1], (1 - cut[0][2][0], cut[0][2][1]), face[:, ::-1] * np.float32([-1, 1])))
    else:
        g, a, face = {"plane": lambda: one_leaf("lobed"), "vine": lambda: one_leaf("lobed"), "lime": leaf_heart,
                "ginkgo": leaf_fan, "eucalypt": lambda: one_leaf("sickle"), "olive": lambda: one_leaf("lance")}[kind]()
        cut = [(g[..., None] * np.array(green[kind], np.float32), a, (0.5, 0.98), face)]
    wood = np.array((0.11, 0.085, 0.05) if kind != "ginkgo" else (0.16, 0.14, 0.1), np.float32)
    down = np.pi  # angle 0 points up

    def stem(p, q, w):
        a0, b0 = (int(p[0] * n), int(p[1] * n)), (int(q[0] * n), int(q[1] * n))
        cv2.line(s.c, a0, b0, [float(x) for x in wood * rng.uniform(0.7, 1.1)], max(1, int(w * n)), cv2.LINE_AA)
        cv2.line(s.a, a0, b0, 1.0, max(1, int(w * n)), cv2.LINE_AA)
        cv2.line(s.wood, a0, b0, 1.0, max(1, int(w * n)), cv2.LINE_AA)
        cv2.line(s.f, a0, b0, (0.0, 0.0), max(1, int(w * n)), cv2.LINE_AA)

    lean = np.random.default_rng(7)  # numbers of its own, so that the twigs keep their shape

    def leaf(p, ang, k, shade):
        c, a, foot, face = cut[rng.integers(len(cut))]
        turn = (down - ang + np.pi) % (2 * np.pi) - np.pi  # hanging leaves turn towards the ground
        ang = ang + turn * droop * rng.uniform(0.6, 1.0)
        tone = shade * rng.choice([0.62, 0.8, 1.0, 1.0, 1.22, 1.42]) ** 0.55 * rng.uniform(0.92, 1.08)  # old and young ones
        hue = np.array([1.35, 1.1, 0.75], np.float32) if rng.random() < 0.08 else np.array([rng.uniform(0.92, 1.1), 1, 1], np.float32)
        s.put(c * hue, a, (p[0] * n, p[1] * n), size * n * k * rng.uniform(0.75, 1.15), ang, tone,
              wide * rng.uniform(0.6, 1.0), anchor=foot, face=face, tilt=np.clip(lean.normal(0, 0.36, 2), -0.8, 0.8))

    stem_at = lambda t: (0.5 + 0.05 * np.sin(t * 3.1), 0.99 - 0.76 * t)
    for depth in (0, 1):  # shoots pointing away from the viewer first, darker
        shade = 0.45 if depth == 0 else 1.0
        for k in range(shoots):
            t = (k + (0.5 if depth else 0.0)) / shoots * 0.92 + 0.05
            sd = 1 if (k + depth) % 2 else -1
            p, ang = stem_at(t), sd * (off * (1 - 0.45 * t) + rng.uniform(-0.2, 0.2))
            L = length * (1 - 0.66 * t) * rng.uniform(0.8, 1.1) * (0.85 if depth == 0 else 1)
            if t < 0.2:
                L *= 0.75
            q = p
            for m in range(leaves):
                u = (m + 1) / leaves
                ang -= sd * 0.09
                e = (q[0] + np.sin(ang) * L / leaves, q[1] - np.cos(ang) * L / leaves)
                stem(q, e, 0.0045 * (1.3 - u))
                q = e
                if kind in ("oak", "pine", "cypress", "shrub"):
                    leaf(q, ang + rng.uniform(-0.6, 0.6), 1.0 - 0.25 * t, shade)
                else:
                    for side in (-1, 1):
                        leaf(q, ang + side * rng.uniform(0.6, 1.2), 1.0, shade * (0.85 if side > 0 else 1))
            leaf(q, ang, 1.0, shade * 1.05)
        if depth == 0:
            for k in range(8):
                stem(stem_at(k / 8), stem_at((k + 1) / 8), 0.011 * (1.15 - k / 8))
    leaf(stem_at(1.0), 0.0, 1.05, 1.05)
    return solid_edges(s)


def solid_edges(s):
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
    f = s.f / np.maximum(1, np.hypot(s.f[..., 0], s.f[..., 1]) / 0.93)[..., None]
    through = 0.4 ** np.maximum(s.layers - 1, 0) * (1 - np.clip(s.wood, 0, 1))
    return np.where(solid[..., None], s.c, fill), a, np.dstack([f * 0.5 + 0.5, through])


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
    "gtile": (glazed, (GREY, GREY, GREY)),
    "rubble": (rubble, (0.46, 0.4, 0.31)),
    "cubes": (cubes, (0.4, 0.375, 0.335)),
    "lozenge": (lozenge, None),
    "rosette": (rosette, None),
    "roughcast": (roughcast, (GREY, GREY, GREY)),
    "blocks": (blocks, (0.47, 0.44, 0.385)),
}
LEAVES = ["oak", "plane", "pine", "eucalypt", "olive", "cypress", "palm", "vine", "shrub", "lime", "ginkgo"]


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
        c, a, f = spray(name)
        save(f"{DST}/leaf_{name}_c.jpg", (srgb(c) * 255 + 0.5).astype(np.uint8)[:, :, ::-1], 84)
        save(f"{DST}/leaf_{name}_a.jpg", (a * 255 + 0.5).astype(np.uint8), 82)
        f = cv2.resize(f.astype(np.float32), (OUT // 2, OUT // 2), interpolation=cv2.INTER_AREA)
        save(f"{DST}/leaf_{name}_n.jpg", (np.clip(f, 0, 1) * 255 + 0.5).astype(np.uint8)[:, :, ::-1], 86, half=False)
        size = [os.path.getsize(f"{DST}/leaf_{name}_{q}.jpg") for q in "can"]
        total += sum(size)
        print(f"leaf {name:9s} {size[0] // 1024:4d} + {size[1] // 1024:4d} + {size[2] // 1024:4d} KB   covered {a.mean():.2f}")
    print("total", total // 1024, "KB")


if __name__ == "__main__":
    main()
