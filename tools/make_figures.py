#!/usr/bin/env python3
"""Makes data/figures.bin, the figures of bronze, stone and painted plastic that stand in the town, and data/textures/doll_c.jpg
and dollback_c.jpg, the paint of the doll in the playground.

    git clone --depth 1 https://github.com/makehumancommunity/makehuman
    pip install numpy scipy scikit-image matplotlib opencv-python-headless cairocffi libigl fast-simplification
    python3 tools/make_figures.py makehuman [--look]

They are figures of our own: of the real ones only the place, the size, the material and the subject were taken over. The bodies
are the basic shapes of MakeHuman (CC0), bent into a pose with its skeleton. Robes, capes, hair and whatever they hold are
modelled as distance fields round them, everything is merged and turned into one skin, which is then thinned out."""

import json
import math
import os
import struct
import sys

import fast_simplification as fs
import igl
import numpy as np
from scipy.ndimage import gaussian_filter, grey_closing, map_coordinates, spline_filter
from skimage.measure import marching_cubes

ROOT = os.path.join(sys.argv[1] if len(sys.argv) > 1 else 'makehuman', 'makehuman', 'data', '')
if not os.path.exists(ROOT + '3dobjs/base.obj'):
    sys.exit('give the folder of MakeHuman, see the top of this file')
HERE = os.path.dirname(os.path.abspath(__file__))


# ---------------------------------------------------------------- bodies
def load_base():
    V, F, G, g = [], [], [], ''
    for line in open(ROOT + '3dobjs/base.obj'):
        p = line.split()
        if not p:
            continue
        if p[0] == 'v':
            V.append([float(x) for x in p[1:4]])
        elif p[0] == 'g':
            g = p[1]
        elif p[0] == 'f':
            q = [int(a.split('/')[0]) - 1 for a in p[1:]]
            F += [(q[0], q[k], q[k + 1]) for k in range(1, len(q) - 1)]
            G += [g] * (len(q) - 2)
    return np.array(V), np.array(F), np.array(G)


class Base:
    V, F, G = load_base()


RIG = json.load(open(ROOT + 'rigs/default.mhskel'))
WEIGHTS = json.load(open(ROOT + 'rigs/default_weights.mhw'))['weights']


def turn(axis, a):
    x, y, z = np.asarray(axis, float) / np.linalg.norm(axis)
    c, s, C = math.cos(a), math.sin(a), 1 - math.cos(a)
    return np.array([[c + x * x * C, x * y * C - z * s, x * z * C + y * s], [y * x * C + z * s, c + y * y * C, y * z * C - x * s], [z * x * C - y * s, z * y * C + x * s, c + z * z * C]])


def towards(a, b):
    a, b = a / np.linalg.norm(a), b / np.linalg.norm(b)
    v = np.cross(a, b)
    s = np.linalg.norm(v)
    return np.eye(3) if s < 1e-7 else turn(v, math.atan2(s, a @ b))


class Body:
    """A figure of a given height; x to its left, y up, z to its front, feet on y = 0."""

    def __init__(self, mix, height):
        V = Base.V.copy()
        for name, w in mix:
            for line in open(ROOT + 'targets/macrodetails/' + name + '.target'):
                p = line.split()
                if len(p) == 4 and line[0] != '#':
                    V[int(p[0])] += w * np.array([float(x) for x in p[1:]])
        V[:, 1] -= V[:13380, 1].min()
        self.V = V * (height / V[:13380, 1].max())
        self.J = {k: self.V[v].mean(0) for k, v in RIG['joints'].items()}
        self.bones = RIG['bones']
        order, left = [], list(self.bones)
        while left:
            for b in list(left):
                if self.bones[b]['parent'] in order or not self.bones[b]['parent']:
                    order.append(b)
                    left.remove(b)
        self.order = order

    def bend(self, pose):
        """pose: bone -> a direction it points to, (direction, twist), or a turn given as ('turn', axis, degrees)"""
        R, T = {}, {}
        for b in self.order:
            up = self.bones[b]['parent']
            r, t = (R[up], T[up]) if up else (np.eye(3), np.zeros(3))
            h, e = self.J[self.bones[b]['head']], self.J[self.bones[b]['tail']]
            if b in pose:
                q = pose[b]
                if isinstance(q[0], str):
                    m = turn(q[1], math.radians(q[2]))
                else:
                    d, tw = (q[0], q[1]) if len(q) == 2 else (q, 0)
                    d = np.asarray(d, float)
                    m = turn(d, math.radians(tw)) @ towards(r @ (e - h), d)
                at = r @ h + t
                r = m @ r
                t = at - r @ h
            R[b], T[b] = r, t
        out, sum_ = np.zeros_like(self.V), np.zeros(len(self.V))
        for b, l in WEIGHTS.items():
            if b not in R or not l:
                continue
            i = np.array([a for a, _ in l], int)
            w = np.array([a for _, a in l])
            np.add.at(out, i, (self.V[i] @ R[b].T + T[b]) * w[:, None])
            np.add.at(sum_, i, w)
        k = sum_ > 1e-6
        out[k] /= sum_[k][:, None]
        out[~k] = self.V[~k]
        self.P = out
        self.at = lambda j: R[j] @ self.J[self.bones[j]['head']] + T[j]
        self.tip = lambda j: R[j] @ self.J[self.bones[j]['tail']] + T[j]
        return self

    def mesh(self):
        k = np.isin(Base.G, ['body', 'helper-l-eye', 'helper-r-eye'])
        F = Base.F[k]
        u, i = np.unique(F, return_inverse=True)
        return self.P[u], i.reshape(-1, 3)


# ---------------------------------------------------------------- fields
class Field:
    """Distances on a grid of points; below zero is inside."""

    def __init__(self, lo, hi, step):
        self.lo, self.step = np.array(lo, float), step
        n = np.ceil((np.array(hi) - lo) / step).astype(int) + 1
        self.shape = tuple(n)
        ax = [np.float32(lo[k] + step * np.arange(n[k])) for k in range(3)]
        self.x, self.y, self.z = ax[0][:, None, None], ax[1][None, :, None], ax[2][None, None, :]
        self.d = np.full(self.shape, 9, 'f4')

    def points(self, mask):
        i = np.argwhere(mask)
        return i, self.lo + i * self.step

    def body(self, V, F, where, grow=0.0):
        """the distance from a skin, worked out only where it is needed"""
        out = np.full(self.shape, 0.09, 'f4')
        w = np.broadcast_to(where, self.shape)
        lo, hi = V.min(0) - 0.05, V.max(0) + 0.05
        w = w & (self.x > lo[0]) & (self.x < hi[0]) & (self.y > lo[1]) & (self.y < hi[1]) & (self.z > lo[2]) & (self.z < hi[2])
        i, p = self.points(w)
        d = igl.signed_distance(np.asarray(p, 'f8'), np.asarray(V, 'f8'), np.asarray(F, 'i8'), igl.SIGNED_DISTANCE_TYPE_FAST_WINDING_NUMBER)[0]
        out[i[:, 0], i[:, 1], i[:, 2]] = np.clip(d, -0.09, 0.09) - grow
        return out


def join(a, b, k=0.0):
    if k <= 0:
        return np.minimum(a, b)
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1)
    return b + (a - b) * h - k * h * (1 - h)


def cut(a, b, k=0.0):
    return -join(-a, b, k)


def ramp(y, *pts):
    """a smooth line through (height, value) pairs"""
    from scipy.interpolate import PchipInterpolator

    p = sorted(pts)
    f = PchipInterpolator([a for a, _ in p], [b for _, b in p], extrapolate=False)
    v = f(np.clip(np.asarray(y, 'f8'), p[0][0], p[-1][0]))
    return np.float32(v)


def pleats(t, y, seed, n=13, sharp=0.6, drift=0.5):
    """folds of cloth over the angle t: round backs, narrow valleys, about -1..1"""
    g = np.random.RandomState(seed)
    o = 0
    for k in range(4):
        f = n + int(g.randint(-3, 4)) + k * 2
        ph = g.uniform(0, 6.3)
        wave = np.sin(f * t / 2 + ph + drift * np.sin(y * g.uniform(1.2, 2.8) + g.uniform(0, 6)))
        o = o + (1 - 2 * np.abs(wave) ** sharp) * g.uniform(0.6, 1)
    return -o / 2.6


def segment(F, a, b, ra, rb):
    a, b = np.asarray(a, float), np.asarray(b, float)
    d = b - a
    l2 = d @ d
    px, py, pz = F.x - a[0], F.y - a[1], F.z - a[2]
    t = np.clip((px * d[0] + py * d[1] + pz * d[2]) / l2, 0, 1)
    qx, qy, qz = px - t * d[0], py - t * d[1], pz - t * d[2]
    return np.sqrt(qx * qx + qy * qy + qz * qz) - (ra + (rb - ra) * t), t


def around(F, a, b):
    """the angle round a line from a to b"""
    a, b = np.asarray(a, float), np.asarray(b, float)
    d = (b - a) / np.linalg.norm(b - a)
    u = np.cross(d, [0.3, 0.2, 1])
    u /= np.linalg.norm(u)
    v = np.cross(d, u)
    px, py, pz = F.x - a[0], F.y - a[1], F.z - a[2]
    return np.arctan2(px * v[0] + py * v[1] + pz * v[2], px * u[0] + py * u[1] + pz * u[2])


def skirt(F, ax, az, cz, folds, amp, cx=0.0):
    """cloth that hangs round the body: half widths, middle and depth of the folds change with the height"""
    x, z = F.x - cx, F.z - cz
    r = np.sqrt((x / ax) ** 2 + (z / az) ** 2)
    return (r - 1) * np.minimum(ax, az) - amp * folds


def grain(F, f, seed):
    g = np.random.RandomState(seed)
    o = 0
    for _ in range(5):
        k = g.normal(size=3)
        k *= f * g.uniform(0.7, 1.4) / np.linalg.norm(k)
        o = o + np.sin(F.x * k[0] + F.y * k[1] + F.z * k[2] + g.uniform(0, 6.3))
    return o / 3


# ---------------------------------------------------------------- from a field to a skin
def soft(F, d, s):
    """rounds off; s in points of a grid of 8 mm"""
    return gaussian_filter(d, s * 0.008 / F.step)


def skin(F, d, soft=0.0):
    if soft:
        d = gaussian_filter(d, soft)
    V, T, N, _ = marching_cubes(np.ascontiguousarray(d, 'f4'), 0.0, spacing=(F.step,) * 3)
    V = V + F.lo
    return V, T


def shade(F, d, V, N):
    """how open to the sky each point is, from the distances round it"""
    s = 0
    for h, w in ((0.015, 0.3), (0.04, 0.3), (0.09, 0.25), (0.17, 0.15)):
        q = (V + N * h - F.lo) / F.step
        s = s + w * np.clip(map_coordinates(d, q.T, order=1, mode='nearest') / h, 0, 1)
    return np.clip(s, 0, 1)


def normals(V, T):
    n = np.zeros_like(V)
    a = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]])
    for k in range(3):
        np.add.at(n, T[:, k], a)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)


def thinned(F, d, faces):
    V, T = skin(F, d)
    N = normals(V, T)
    c = V.mean(0)
    if ((V - c) * N).sum() < 0:
        T = T[:, ::-1]
    v, t = fs.simplify(np.asarray(V, 'f4'), np.asarray(T, 'i4'), target_count=faces, agg=4)
    # normals from the field itself, so that the thin skin still looks as finely cut as the thick one
    g = np.stack(np.gradient(gaussian_filter(d, 0.7), F.step), -1)
    q = ((v - F.lo) / F.step).T
    n = np.stack([map_coordinates(g[..., k], q, order=1, mode='nearest') for k in range(3)], 1)
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    return v, t, n, shade(F, d, v, n)


def close_up(V, T, mid, half, make, step=0.0029):
    """a head or a hand worked out by itself on a finer grid"""
    F = Field(np.asarray(mid) - half, np.asarray(mid) + half, step)
    return F, make(F, F.body(V, T, F.y > -9))


def hand_(b, V, T, s, base=0.0, keep=None):
    """one hand up to the wrist"""
    w, tip = b.at('wrist.' + s), b.tip('finger3-3.' + s)
    d = (tip - w) / np.linalg.norm(tip - w)

    def make(F, body):
        off = (F.x - w[0]) * d[0] + (F.y - w[1]) * d[1] + (F.z - w[2]) * d[2]
        return np.maximum(body, base - off)

    return close_up(V, T, (w + tip) / 2, (0.12, 0.12, 0.12), make, 0.003)


def picture(name, F, d):
    """a quick look at a field from the front, for the workshop"""
    import cv2

    a = d
    hit = np.argmax(a[:, :, ::-1] < 0, 2)
    some = (a < 0).any(2)
    k = a.shape[2] - 1 - hit
    gx, gy, gz = np.gradient(a)
    i, j = np.indices(some.shape)
    n = np.stack([g[i, j, k] for g in (gx, gy, gz)], -1)
    n /= np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-9)
    l = np.clip(n @ np.array([-0.45, 0.62, 0.64]), 0, 1) * 200 + 40
    im = np.where(some, l, 20).astype('u1').T[::-1]
    cv2.imwrite('/tmp/fig_%s.png' % name, im)


FIGURES = {}


def figure(f):
    FIGURES[f.__name__] = f
    return f


# ---------------------------------------------------------------- the figures
OLD = [('caucasian-male-old', 1), ('universal-male-old-averagemuscle-averageweight', 0.55), ('universal-male-old-averagemuscle-maxweight', 0.45)]
MAN = [('caucasian-male-young', 0.6), ('caucasian-male-old', 0.4), ('universal-male-young-averagemuscle-averageweight', 0.6), ('universal-male-old-averagemuscle-averageweight', 0.4)]
WOMAN = [('caucasian-female-young', 1), ('universal-female-young-averagemuscle-averageweight', 1)]


def curl(s, a):
    """fingers closing by an angle in degrees; s is L or R"""
    p = {}
    for f in range(2, 6):
        for j in (1, 2, 3):
            p['finger%d-%d.%s' % (f, j, s)] = ('turn', (1.0, 0, 0), a * (0.7 if j == 1 else 1))
    return p


def hair(F, b, base, seed, up=0.009, waves=70):
    """short hair: a thin layer over the scalp, combed to the back"""
    h = b.at('head')
    y, z = F.y - h[1], F.z - h[2]
    side = np.abs(F.x) / 0.08
    line = y - 0.075 - z * 0.62 + 0.03 * np.clip(side - 0.6, 0, 1) * (z > -0.02)  # above this plane hair grows
    m = np.clip(line / 0.035, 0, 1)
    t = np.arctan2(F.x, y + 0.25)
    comb = np.abs(np.sin(t * waves + 6 * z / 0.1 + grain(F, 30, seed) * 0.8))
    return base - up * m * (0.75 + 0.35 * comb)


def lips(F, b, base):
    """behind the lips the basic shape is hollow: fill it, and smooth the folds round the mouth away"""
    m = (b.at('oris05') + b.at('oris01')) / 2
    n = F.shape[2]
    hit = np.argmax(base[:, :, ::-1] < 0, 2)
    front = np.where((base < 0).any(2), F.z[0, 0, n - 1 - hit], -9.0)
    k = 2 * int(round(0.016 / F.step)) + 1
    front = grey_closing(front, (k, k))
    near = np.maximum(np.abs(F.x - m[0]) - 0.045, np.abs(F.y - m[1] + 0.002) - 0.05)
    fill = np.maximum(np.maximum(F.z - front[:, :, None] + 0.001, b.at('head')[2] - 0.02 - F.z), near)
    d = np.minimum(base, fill)
    w = np.sqrt(((F.x - m[0]) / 0.034) ** 2 + ((F.y - m[1]) / 0.02) ** 2 + ((F.z - m[2]) / 0.05) ** 2)
    w = np.clip(1.6 - w, 0, 1)
    line = 0.004 * np.exp(-(((F.y - m[1] - 0.002) / 0.004) ** 2)) * (np.abs(F.x - m[0]) < 0.024)
    return d * (1 - w) + (soft(F, d, 0.9) + line) * w


def lids(F, b, base, open_=0.0):
    """eyelids let down over the eyes, as sculptors of quiet faces like them; open_: how far they are still open (m)"""
    out = base
    for e in 'LR':
        c = b.at('eye.' + e)
        ball = np.sqrt((F.x - c[0]) ** 2 + (F.y - c[1]) ** 2 + (F.z - c[2]) ** 2) - 0.0152
        out = join(out, ball, 0.006)
        y = c[1] - 0.0045 + 18 * (F.x - c[0]) ** 2 + open_
        lash = np.maximum(np.abs(ball) - 0.0032, np.maximum(np.abs(F.y - y) - 0.0016 - open_ / 2, np.maximum(c[2] - F.z, np.abs(F.x - c[0]) - 0.0145)))
        out = cut(out, lash, 0.0015)
    return out


@figure
def professor():
    """a man of law in the dress of a doctor of Coimbra: long gown, short cape with fringes, the tasselled cap in his hands"""
    F = Field((-0.5, -0.03, -0.36), (0.5, 1.84, 0.46), 0.0078)
    b = Body(OLD, 1.74)
    pose = {
        'upperarm01.L': (0.36, -0.93, 0.05),
        'upperarm01.R': (-0.36, -0.93, 0.05),
        'lowerarm01.L': ((-0.62, -0.36, 0.86), -30),
        'lowerarm01.R': ((0.62, -0.36, 0.86), 30),
        'wrist.L': ((-0.62, -0.05, 0.6), -25),
        'wrist.R': ((0.62, -0.05, 0.6), 25),
        'head': ('turn', (1, 0, 0), 5),
    }
    pose.update(curl('L', 16)), pose.update(curl('R', 16))
    b.bend(pose)
    V, T = b.mesh()
    near = (F.y > 0.86) | (F.y < 0.14)
    man = F.body(V, T, near)
    X, Y, Z = F.x, F.y, F.z
    y = F.y[0, :, 0]
    col = lambda v: v[None, :, None]
    t = np.arctan2(X, Z - 0.0)  # 0 in front
    # the dress below: closed, with a row of buttons and long folds
    ax, az, cz = (
        col(ramp(y, (0.02, 0.25), (0.5, 0.215), (0.95, 0.2), (1.25, 0.2), (1.46, 0.16))),
        col(ramp(y, (0.02, 0.2), (0.5, 0.165), (0.95, 0.165), (1.2, 0.15), (1.46, 0.1))),
        col(ramp(y, (0.02, 0.03), (0.6, 0.03), (1.1, 0.02), (1.46, 0.005))),
    )
    amp = col(ramp(y, (0.02, 0.011), (0.7, 0.008), (0.95, 0.002), (1.5, 0.0)))
    dress = skirt(F, ax, az, cz, pleats(t, Y, 5, 22), amp)
    dress = np.maximum(dress, np.maximum(0.075 - Y, Y - 1.36))
    for k in range(26):
        yb = 1.42 - 0.036 * k
        i = np.argmin(np.abs(y - yb))
        zf = float(cz[0, i, 0] + az[0, i, 0])
        ball = np.sqrt(X**2 + (Y - yb) ** 2 + ((Z - zf) * 1.2) ** 2) - 0.0095
        dress = join(dress, ball, 0.003)
    # the gown over it, open in front, wide sleeves
    ax, az, cz = (
        col(ramp(y, (0.02, 0.345), (0.45, 0.31), (0.9, 0.29), (1.2, 0.262), (1.36, 0.225), (1.47, 0.12))),
        col(ramp(y, (0.02, 0.27), (0.45, 0.235), (0.9, 0.2), (1.2, 0.18), (1.36, 0.15), (1.47, 0.1))),
        col(ramp(y, (0.02, 0.0), (0.6, 0.005), (1.1, 0.0), (1.47, -0.005))),
    )
    amp = col(ramp(y, (0.02, 0.026), (0.5, 0.02), (1.0, 0.011), (1.3, 0.004), (1.5, 0.0)))
    f = pleats(t + 0.12 * np.sin(Y * 2.2), Y, 11, 15, 0.7)
    gown = skirt(F, ax, az, cz, f, amp)
    trunk = np.where(np.abs(X) + 0.6 * np.clip(1.32 - Y, 0, 1) < 0.27, man, 0.09)  # shoulders without the arms
    trunk = gaussian_filter(trunk, 2.2) - 0.026
    gown = np.maximum(gown, Y - 1.33)
    gown = join(gown, np.maximum(trunk, 1.1 - Y), 0.07)
    hem = 0.055 + 0.012 * np.sin(t * 5 + 1) + 0.01 * np.cos(t * 3)
    gown = np.maximum(gown, np.maximum(hem - Y, Y - 1.475))
    w = col(ramp(y, (0.02, 0.125), (0.5, 0.085), (0.95, 0.062), (1.2, 0.05), (1.45, 0.03))) + 0.008 * np.sin(Y * 9)
    wedge = np.maximum(np.abs(X) - w - 0.18 * np.clip(Z - cz - az * 0.75, -0.1, 0.1), 0.05 - Z)
    gown = cut(gown, wedge, 0.012)
    edge = np.maximum(np.abs(np.abs(X) - w - 0.012) - 0.012, np.maximum(np.abs(skirt(F, ax, az, cz, f, amp)) - 0.013, 0.05 - Z))  # turned-back edges
    edge = np.maximum(edge, np.maximum(0.06 - Y, Y - 1.3))
    gown = join(gown, edge, 0.012)
    for s in ('L', 'R'):
        a, e, h = b.at('upperarm01.' + s), b.at('lowerarm01.' + s), b.at('wrist.' + s)
        d1, u1 = segment(F, a + [0, -0.02, 0], e, 0.085, 0.092)
        d2, u2 = segment(F, e, h * 0.92 + e * 0.08, 0.086, 0.098)
        q = around(F, e, h)
        d2 = d2 - 0.009 * pleats(q, u2 * 3, 7, 9) * np.clip(u2 * 1.4, 0, 1)
        low, _ = segment(F, e + [0, -0.05, 0.02], h * 0.9 + e * 0.1 + [0, -0.13, -0.02], 0.055, 0.04)  # the cuff hangs down
        arm = join(join(d1, d2, 0.05), low, 0.05)
        inner, _ = segment(F, e, h + (h - e) * 0.3, 0.02, 0.066)
        arm = cut(arm, np.maximum(inner, (0.8 - u2) * 0.2), 0.006)
        gown = join(gown, arm, 0.035)
    body = join(dress, gown, 0.006)
    # the short cape: over shoulders and upper arms, a border of fringes along its edge
    sh = join(gown, man, 0.05)
    lay = gaussian_filter(np.clip(sh, -0.08, 0.09), 3.2) - 0.017
    down = 1.185 + 0.03 * np.cos(2 * t) - 0.018 * np.sin(np.abs(t) * 3)
    gap = np.abs(X) - (0.018 + 0.42 * np.clip(1.40 - Y, 0, 1)) - 9 * (Z < 0.02)
    cape = np.maximum(lay, np.maximum(down - Y, Y - 1.51 + 0.12 * np.clip(np.abs(X) - 0.075, 0, 1) + 0.25 * np.clip(Z, 0, 0.2)))
    cape = cut(cape, np.maximum(gap, 0.02 - Z), 0.01)
    band = np.clip(1 - np.abs(Y - down - 0.03) / 0.034, 0, 1) + np.clip(1 - np.abs(gap - 0.026) / 0.028, 0, 1) * (Z > 0.02) * (Y > 1.2)
    row2 = np.clip(1 - np.abs(Y - down - 0.095) / 0.016, 0, 1)
    tuft = 0.5 + 0.5 * np.sin(t * 95) * np.sin(Y * 260 + 2 * np.sin(t * 40))
    cape = cape - np.clip(band, 0, 1) * (0.008 + 0.012 * tuft) - row2 * (0.004 + 0.008 * tuft) - 0.0025 * grain(F, 60, 3)
    fringe = np.maximum(np.abs(lay + 0.004) - 0.0085, np.maximum(down - 0.045 - 0.01 * np.abs(np.sin(t * 60)) - Y, Y - down - 0.01)) - 0.006 * np.sin(t * 75)
    cape = join(cape, fringe, 0.006)
    body = join(body, cape, 0.004)
    # a collar, the head, the hands, the shoes
    neck, _ = segment(F, (0, 1.42, -0.005), (0, 1.505, 0.012), 0.078, 0.064)
    body = join(body, np.maximum(neck, Y - 1.505), 0.008)
    h = b.at('head')

    def crest(F, man):
        head = np.where(F.y > 1.44, man, 0.09)
        return np.where(F.y > h[1] - 0.06, hair(F, b, lips(F, b, head), 4), head)

    parts = [('head', *close_up(V, T, (h[0], h[1] + 0.035, h[2] + 0.02), (0.13, 0.19, 0.15), crest), 14000)]
    parts += [(s, *hand_(b, V, T, s), 5000) for s in 'LR']
    shoes = np.where(Y < 0.13, gaussian_filter(man, 1.4) - 0.014, 0.09)
    body = join(body, np.maximum(shoes, -Y), 0.006)
    # the cap between his hands: a drum with threads that hang from its top
    hl, hr = b.tip('finger3-1.L'), b.tip('finger3-1.R')
    c = (hl + hr) / 2 + [0, 0.012, 0.055]
    r = np.sqrt((X - c[0]) ** 2 + ((Z - c[2])) ** 2)
    q = np.arctan2(X - c[0], Z - c[2])
    drum = np.maximum(r - 0.098 - 0.006 * np.sin(q * 34) * np.clip((c[1] + 0.05 - Y) / 0.03, 0, 1), np.abs(Y - c[1]) - 0.052)
    dome = np.sqrt((X - c[0]) ** 2 + ((Y - c[1] - 0.045) * 1.5) ** 2 + (Z - c[2]) ** 2) - 0.082 - 0.004 * np.sin(q * 26)
    knob = np.sqrt((X - c[0]) ** 2 + (Y - c[1] - 0.115) ** 2 + (Z - c[2]) ** 2) - 0.026
    cap = join(join(drum - 0.004, dome, 0.01), knob, 0.012)
    body = join(body, cap, 0.004)
    foot = np.maximum(np.maximum(np.abs(X) - 0.36, np.abs(Z - 0.02) - 0.3), np.maximum(Y - 0.012, -0.03 - Y))
    body = join(body, foot, 0.004)
    return F, body, 26000, parts


def tunic(F, b, man, seed, belt, half, deep, foot, n=17, amp=0.02, neck=1.44, wide=0.27):
    """a long robe with a girdle: loose over the chest, straight folds below"""
    X, Y, Z = F.x - b.dx, F.y, F.z
    y = F.y[0, :, 0]
    col = lambda v: v[None, :, None]
    t = np.arctan2(X, Z)
    ax = col(ramp(y, (0.0, half + 0.055), (belt * 0.5, half + 0.02), (belt - 0.05, half - 0.012), (belt, half - 0.035), (belt + 0.06, half - 0.005), (1.28, half - 0.02), (1.46, 0.13)))
    az = col(ramp(y, (0.0, deep + 0.05), (belt * 0.5, deep + 0.02), (belt - 0.05, deep), (belt, deep - 0.02), (belt + 0.06, deep + 0.012), (1.28, deep), (1.46, 0.09)))
    am = col(ramp(y, (0.0, amp), (belt * 0.6, amp * 0.8), (belt - 0.04, amp * 0.35), (belt, amp * 0.25), (belt + 0.08, amp * 0.4), (1.3, amp * 0.25), (1.5, 0.0)))
    f = pleats(t + 0.05 * np.sin(Y * 3 + seed), Y, seed, n, 0.62)
    d = np.maximum(skirt(F, ax, az, 0.01, f, am, b.dx), Y - 1.34)
    body = np.where(np.abs(X) + 0.55 * np.clip(1.3 - Y, 0, 1) < wide, man, 0.09)
    d = join(d, np.maximum(gaussian_filter(body, 2.0) - 0.022, belt + 0.1 - Y), 0.06)
    d = np.maximum(d, np.maximum(foot + 0.012 * np.sin(t * 4 + seed) - Y, Y - neck + 0.25 * np.clip(Z, 0, 0.2) + 0.3 * np.clip(np.abs(X) - 0.08, 0, 1)))
    cord = np.sqrt(np.maximum(np.abs(skirt(F, ax, az, 0.01, 0, 0, b.dx)) - 0.012, 0) ** 2 + np.maximum(np.abs(Y - belt) - 0.012, 0) ** 2) - 0.01
    return join(d, cord, 0.004)


def sleeve(F, b, s, seed, r=(0.075, 0.078, 0.085), length=0.95, drop=0.1):
    a, e, h = b.at('upperarm01.' + s), b.at('lowerarm01.' + s), b.at('wrist.' + s)
    d1, _ = segment(F, a + [0, -0.015, 0], e, r[0], r[1])
    d2, u2 = segment(F, e, h * length + e * (1 - length), r[1] * 0.95, r[2])
    d2 = d2 - 0.008 * pleats(around(F, e, h), u2 * 3, seed, 9) * np.clip(u2 * 1.4, 0, 1)
    low, _ = segment(F, e + [0, -0.04, 0], h * 0.92 + e * 0.08 + [0, -drop, 0], 0.05, 0.036)
    arm = join(join(d1, d2, 0.05), low, 0.05)
    inner, _ = segment(F, e, h + (h - e) * 0.3, 0.02, r[2] * 0.72)
    return cut(arm, np.maximum(inner, (0.84 - u2) * 0.2), 0.006)


@figure
def justice():
    """two robed figures side by side for the wall of the courthouse: a woman who holds out a balance, a bearded man with a wheel of stone"""
    F = Field((-0.74, -0.15, -0.02), (0.66, 1.84, 0.46), 0.0072)
    X, Y, Z = F.x, F.y, F.z
    # ---- the woman, on the left of whoever looks at them
    b = Body(WOMAN, 1.70)
    pose = {
        'upperarm01.R': (-0.36, -0.9, 0.22),
        'lowerarm01.R': ((-0.2, 0.5, 0.84), 20),
        'wrist.R': ((-0.1, 0.35, 0.93), 0),
        'upperarm01.L': (0.2, -0.97, 0.05),
        'lowerarm01.L': ((-0.7, 0.02, 0.62), -30),
        'wrist.L': ((-0.85, 0.05, 0.3), -20),
        'head': ('turn', (0, 1, 0), 12),
        'neck01': ('turn', (0, 1, 0), 6),
    }
    pose.update(curl('L', 14)), pose.update(curl('R', 42))
    b.bend(pose)
    b.dx = 0.0
    V, T = b.mesh()
    b.P = b.P + [-0.21, 0, 0.0]
    V = V + [-0.21, 0, 0.0]
    at0, tip0 = b.at, b.tip
    b.at, b.tip = (lambda j: at0(j) + [-0.21, 0, 0]), (lambda j: tip0(j) + [-0.21, 0, 0])
    b.dx = -0.21
    she = F.body(V, T, (Y > 0.8) & (X < 0.12))
    robe = tunic(F, b, she, 21, 1.04, 0.205, 0.17, 0.03)
    for s in 'LR':
        robe = join(robe, sleeve(F, b, s, 31), 0.03)
    h = b.at('head')
    head = np.where((Y > 1.36), lips(F, b, she), 0.09)
    head = hair(F, b, head, 8, 0.016, 46)
    knot = np.sqrt((X - h[0] + 0.0) ** 2 + ((Y - h[1] - 0.15) * 1.25) ** 2 + (Z - h[2] + 0.035) ** 2) - 0.056 - 0.004 * np.sin(np.arctan2(X - h[0], Z - h[2]) * 9 + (Y - h[1]) * 60)
    plait = (
        np.sqrt((np.sqrt((X - h[0]) ** 2 + (Z - h[2] - 0.005) ** 2) - 0.083) ** 2 + (Y - h[1] - 0.088 - 0.5 * (Z - h[2])) ** 2)
        - 0.0165
        - 0.0028 * np.sin(np.arctan2(X - h[0], Z - h[2]) * 20 + (Y - h[1]) * 130)
    )
    head = join(join(head, knot, 0.01), plait, 0.006)
    hands = np.where((Y > 0.85) & (Y < 1.5) & (Z > 0.08) & ((X < -0.36) | (Y < 1.2)), she, 0.09)
    a = join(join(robe, head, 0.004), hands, 0.003)
    # her balance: a beam, two pans on three threads each, drawn close to the ground of the relief
    g = b.tip('finger3-1.R')
    g = np.array([g[0], g[1], min(g[2], 0.36)])
    beam, u = segment(F, g + [-0.15, 0.028, 0], g + [0.15, 0.028, 0], 0.011, 0.011)
    post, _ = segment(F, g + [0, -0.06, 0], g + [0, 0.075, 0], 0.013, 0.013)
    a = join(a, join(beam, post, 0.008), 0.003)
    for e in (-1, 1):
        q = g + [0.145 * e, 0.028, 0]
        c = q + [0, -0.27, 0]
        for w in (-0.062, 0.062, 0.0):
            thr, _ = segment(F, q, c + [w, 0, 0.03 * (w == 0)], 0.0062, 0.0062)
            a = join(a, thr, 0.002)
        pan = np.maximum(np.sqrt((X - c[0]) ** 2 + ((Y - c[1] - 0.055) * 1.0) ** 2 + (Z - c[2]) ** 2) - 0.089, Y - c[1] - 0.006)
        a = join(a, pan, 0.003)
    # ---- the man with a wheel of stone that he holds by its rim
    b = Body(MAN, 1.76)
    pose = {
        'upperarm01.L': (0.27, -0.95, 0.12),
        'lowerarm01.L': ((0.04, -0.48, 0.87), -20),
        'wrist.L': ((-0.05, -0.62, 0.78), -40),
        'upperarm01.R': (-0.12, -0.96, 0.2),
        'lowerarm01.R': ((0.5, 0.42, 0.72), 40),
        'wrist.R': ((0.55, 0.6, 0.4), 60),
        'head': ('turn', (0, 1, 0), -10),
        'neck01': ('turn', (0, 1, 0), -5),
    }
    pose.update(curl('L', 26)), pose.update(curl('R', 22))
    b.bend(pose)
    V, T = b.mesh()
    off = np.array([0.2, 0, -0.035])
    V = V + off
    at1, tip1 = b.at, b.tip
    b.at, b.tip = (lambda j: at1(j) + off), (lambda j: tip1(j) + off)
    b.dx = 0.2
    he = F.body(V, T, (Y > 0.8) & (X > -0.16))
    robe = tunic(F, b, he, 47, 0.99, 0.225, 0.165, 0.03, 15, 0.022, wide=0.3)
    for s in 'LR':
        robe = join(robe, sleeve(F, b, s, 53), 0.03)
    h = b.at('head')
    head = np.where((Y > 1.4), lips(F, b, he), 0.09)
    head = hair(F, b, head, 12, 0.015, 38)
    chin = np.sqrt(((X - h[0]) / 0.062) ** 2 + ((Y - h[1] + 0.045) / 0.085) ** 2 + ((Z - h[2] - 0.058) / 0.058) ** 2)
    beard = (chin - 1) * 0.055 - 0.004 * np.sin((X - h[0]) * 240 + 2 * np.sin(Y * 60))
    beard = np.maximum(beard, Y - h[1] - 0.012 + 0.16 * np.clip(0.035 - np.abs(X - h[0]), 0, 1))
    head = join(head, beard, 0.006)
    g = b.tip('finger3-1.L')
    c = np.array([g[0] - 0.09, g[1] - 0.262, g[2] - 0.02])
    scroll, us = segment(F, b.tip('finger3-1.R') + [-0.1, -0.075, -0.004], b.tip('finger3-1.R') + [0.085, 0.1, -0.004], 0.031, 0.031)
    scroll = np.maximum(scroll, np.maximum(0.004 - us, us - 0.996) * 0.24)
    r = np.sqrt((X - c[0]) ** 2 + (Y - c[1]) ** 2)
    q = np.arctan2(X - c[0], Y - c[1])
    wheel = np.maximum(r - 0.275, np.abs(Z - c[2]) - 0.026)
    wheel = join(wheel, np.sqrt((r - 0.258) ** 2 + (Z - c[2] - 0.022) ** 2) - 0.019, 0.004)
    wheel = join(wheel, np.sqrt((r - 0.088) ** 2 + (Z - c[2] - 0.022) ** 2) - 0.012, 0.004)
    rays = np.maximum(np.abs(np.sin(q * 5)) * r / 5 - 0.006 - 0.012 * (r / 0.25), np.maximum(np.maximum(0.092 - r, r - 0.24), np.abs(Z - c[2]) - 0.034))
    wheel = join(wheel, rays, 0.004)
    hands = np.where((Y > 0.8) & (Y < 1.42) & (Z > 0.1), he, 0.09)
    m = join(join(join(robe, head, 0.004), wheel, 0.003), scroll, 0.003)
    m = join(m, hands, 0.003)
    out = join(a, m, 0.004)
    ledge = np.maximum(np.maximum(np.abs(X + 0.04) - 0.66, Y - 0.028), np.maximum(-0.14 - Y, Z - 0.3 - 0.03 * np.clip(-Y * 20, 0, 1)))
    out = join(out, ledge - 0.006, 0.006)
    out = np.maximum(out, 0.0 - Z)
    return F, out, 24000, []


@figure
def madonna():
    """Our Lady with the Child on her left arm, a veil over her head, her mantle gathered at the hip; she stands on clouds"""
    F = Field((-0.44, -0.40, -0.34), (0.48, 1.70, 0.42), 0.0072)
    X, Y, Z = F.x, F.y, F.z
    y = F.y[0, :, 0]
    col = lambda v: v[None, :, None]
    b = Body(WOMAN, 1.60)
    pose = {
        'upperarm01.L': (0.30, -0.94, 0.02),
        'lowerarm01.L': ((-0.12, 0.16, 0.95), -30),
        'wrist.L': ((-0.40, 0.10, 0.90), -40),
        'upperarm01.R': (-0.38, -0.90, 0.02),
        'lowerarm01.R': ((0.52, -0.52, 0.68), 20),
        'wrist.R': ((0.72, -0.40, 0.45), 30),
        'neck01': ('turn', (0.2, 0.6, -0.8), 9),
        'head': ('turn', (0.35, 0.7, -0.6), 11),
    }
    pose.update(curl('L', 20)), pose.update(curl('R', 34))
    b.bend(pose)
    b.dx = 0.0
    V, T = b.mesh()
    she = F.body(V, T, Y > 0.72)
    t = np.arctan2(X, Z)
    robe = tunic(F, b, she, 71, 1.03, 0.19, 0.15, 0.0, 13, 0.028, 1.40, 0.24)
    knee = np.sqrt(((X + 0.085) / 0.085) ** 2 + ((Y - 0.50) / 0.20) ** 2 + ((Z - 0.115) / 0.085) ** 2)  # her right knee comes forward
    robe = join(robe, (knee - 1) * 0.08 - 0.004 * pleats(t, Y, 5, 12), 0.09)
    for s in 'LR':
        robe = join(robe, sleeve(F, b, s, 61, (0.07, 0.072, 0.078)), 0.03)
    # ---- the child: he sits on her forearm and blesses
    kid = Body([('caucasian-male-baby', 0.8), ('caucasian-male-child', 0.2), ('universal-male-baby-averagemuscle-averageweight', 0.8), ('universal-male-child-averagemuscle-averageweight', 0.2)], 0.70)
    kid.bend({
        'upperleg01.L': (0.30, -0.35, 0.90), 'lowerleg01.L': (0.05, -0.97, 0.22),
        'upperleg01.R': (-0.24, -0.30, 0.92), 'lowerleg01.R': (0.10, -0.98, 0.12),
        'upperarm01.R': (-0.62, -0.38, 0.68), 'lowerarm01.R': ((0.20, 0.86, 0.46), 0),
        'upperarm01.L': (0.50, -0.80, 0.35), 'lowerarm01.L': ((0.0, -0.30, 0.95), 0),
        'head': ('turn', (0, 1, 0), -12),
    })
    seat = (b.at('lowerarm01.L') * 0.35 + b.at('wrist.L') * 0.65)
    hip = (kid.at('upperleg01.L') + kid.at('upperleg01.R')) / 2
    m = turn((0, 1, 0), math.radians(-24)) @ turn((0, 0, 1), math.radians(-4))
    big = 1.0
    move = lambda p: (np.asarray(p) - hip) @ m.T * big + seat + [0.005, 0.075, -0.045]
    kV, kT = kid.mesh()
    kV = move(kV)
    boy = F.body(kV, kT, (Y > 0.80) & (X > -0.12))
    kat, ktip = (lambda j: move(kid.at(j))), (lambda j: move(kid.tip(j)))
    c0, c1 = kat('spine05'), kat('neck01')
    shirt, u = segment(F, c0 + [0, -0.03, 0.01], c1 + [0, -0.03, 0], 0.088, 0.060)
    lap = np.minimum(segment(F, kat('upperleg01.L'), kat('lowerleg01.L') + [0, 0.0, 0], 0.066, 0.058)[0], segment(F, kat('upperleg01.R'), kat('lowerleg01.R'), 0.066, 0.058)[0])
    shirt = join(shirt, lap, 0.05) - 0.005 * pleats(around(F, c0, c1), Y * 3, 9, 11)
    for s in 'LR':
        shirt = join(shirt, segment(F, kat('upperarm01.' + s), kat('lowerarm01.' + s), 0.038, 0.042)[0], 0.02)
    kh = kat('head')
    curls = np.sqrt((X - kh[0]) ** 2 + (Y - kh[1] - 0.052) ** 2 + (Z - kh[2] + 0.012) ** 2) - 0.083 - 0.006 * np.sin(X * 210 + 2 * np.sin(Y * 90)) * np.sin(Y * 190) * np.sin(Z * 200 + 1)
    curls = np.maximum(curls, (Z - kh[2] - 0.030) - 1.0 * np.clip(Y - kh[1] - 0.055, -0.05, 0.12))
    boy = join(join(boy, shirt, 0.006), curls, 0.006)
    # ---- the mantle: over the shoulders to the ground behind her, drawn across to her right hand in front
    ax, az, cz = (
        col(ramp(y, (-0.02, 0.275), (0.45, 0.25), (0.90, 0.238), (1.14, 0.225), (1.30, 0.185), (1.42, 0.10))),
        col(ramp(y, (-0.02, 0.215), (0.45, 0.195), (0.90, 0.178), (1.14, 0.165), (1.30, 0.13), (1.42, 0.09))),
        col(ramp(y, (-0.02, -0.005), (0.60, 0.0), (1.10, -0.01), (1.42, -0.015))),
    )
    amp = col(ramp(y, (0.0, 0.030), (0.5, 0.025), (0.95, 0.013), (1.25, 0.004), (1.45, 0.0)))
    g = b.at('wrist.R') + [0.05, -0.05, 0.0]
    fan = np.arctan2(Y - g[1], X - g[0] + 0.02)
    r = np.sqrt((X - g[0] + 0.02) ** 2 + (Y - g[1]) ** 2)
    cross = np.sin(fan * 21 + 2.4 * np.sin(r * 9)) * np.clip(r / 0.12, 0, 1)  # folds that spread from the hand
    front = (Z > 0.02) & (X > g[0] - 0.02) & (Y < g[1] + 0.12)
    folds = np.where(front, 0.75 * cross, pleats(t + 0.1 * np.sin(Y * 2.4), Y, 83, 13, 0.66))
    cloak = skirt(F, ax, az, cz, folds, np.maximum(amp, 0.015 * front))
    trunk = np.where(np.abs(X) + 0.55 * np.clip(1.24 - Y, 0, 1) < 0.24, she, 0.09)
    cloak = join(np.maximum(cloak, Y - 1.24), np.maximum(gaussian_filter(trunk, 2.4) - 0.028, 1.04 - Y), 0.06)
    hem = 0.30 + 0.62 * np.clip(0.21 - X, 0, 0.42) + 0.02 * np.sin(X * 26 + 1)  # its lower edge in front climbs to the hand
    turned_ = np.clip((np.abs(t - 0.12) - 1.05) / 0.62, 0, 1)  # from the front to the sides it falls to the ground
    turned_ = turned_ * turned_ * (3 - 2 * turned_)
    low = hem * (1 - turned_) + (0.045 + 0.012 * np.sin(t * 5)) * turned_
    cloak = np.maximum(cloak, np.maximum(low - Y, Y - 1.37))
    chest = np.maximum(np.abs(X - 0.01) - (0.062 + 0.16 * np.clip(1.36 - Y, 0, 0.5)), np.maximum(0.03 - Z, g[1] + 0.045 + 0.25 * np.clip(X - g[0], 0, 0.5) - Y))
    cloak = cut(cloak, chest, 0.012)
    thick = skirt(F, ax, az, cz, folds, np.maximum(amp, 0.015 * front))
    roll = np.maximum(np.abs(Y - low - 0.004) - 0.009, np.abs(thick) - 0.012)  # a turned hem
    cloak = join(cloak, np.maximum(roll, -0.02 - Y), 0.01)
    # ---- the head under its veil
    h = b.at('head')
    head = lids(F, b, lips(F, b, np.where(Y > 1.30, she, 0.09)), 0.002)
    crown = np.array([h[0], h[1] + 0.052, h[2] - 0.012])
    skull = np.sqrt(((X - crown[0]) / 0.088) ** 2 + ((Y - crown[1]) / 0.122) ** 2 + ((Z - crown[2]) / 0.108) ** 2)
    waves = (skull - 1) * 0.092 + 0.005 - 0.0035 * np.sin((Y + 0.9 * np.abs(X - crown[0])) * 230)  # hair parted in the middle
    face = np.maximum(np.sqrt(((X - crown[0]) / 0.060) ** 2 + ((Y - crown[1] + 0.034) / 0.084) ** 2) - 1, 0.0) * 0.06
    waves = np.maximum(waves, 0.012 - face - 0.4 * np.clip(crown[2] + 0.02 - Z, 0, 1))
    head = join(head, waves, 0.004)
    fall, _ = segment(F, crown + [0, -0.03, -0.03], (h[0] * 0.4, 1.23, -0.045), 0.088, 0.142)
    veil = join((skull - 1) * 0.1 - 0.013, fall, 0.05)
    veil = veil - 0.006 * pleats(t * 1.0, Y * 1.4, 19, 17) * np.clip((crown[1] + 0.02 - Y) / 0.12, 0, 1)
    open_ = np.maximum(np.sqrt(((X - crown[0]) / (0.074 + 0.10 * np.clip(crown[1] - 0.10 - Y, 0, 0.3))) ** 2 + (np.minimum(Y - crown[1] + 0.012, 0.0) * 0 + np.maximum(Y - crown[1] + 0.012, 0) / 0.098) ** 2) - 1, 0.0) * 0.07
    veil = cut(veil, np.maximum(open_ - 0.0, crown[2] + 0.028 - Z), 0.008)
    veil = np.maximum(veil, 1.16 + 0.03 * np.sin(t * 6) - Y)
    veil = cut(veil, np.maximum((skull - 1) * 0.1 - 0.002, crown[2] - 0.2 - Z) + 0.004, 0.004)
    # ---- clouds under her feet
    q = np.random.RandomState(12)
    cloud = np.maximum(np.maximum(np.sqrt((X / 0.23) ** 2 + (Z / 0.20) ** 2) - 1, 0) * 0.2 + 0.0, np.abs(Y + 0.17) - 0.15)
    for k in range(34):
        a, hgt = k * 2.399, q.uniform(-0.31, -0.02)
        rr = q.uniform(0.055, 0.10)
        wide = 0.255 - 0.10 * abs(hgt + 0.15) / 0.17
        p = (wide * math.sin(a), hgt, 0.87 * wide * math.cos(a))
        s = np.sqrt((X - p[0]) ** 2 + ((Y - p[1]) * 1.15) ** 2 + (Z - p[2]) ** 2)
        w = np.arctan2(Y - p[1], (X - p[0]) * math.cos(a) - (Z - p[2]) * math.sin(a))
        cloud = join(cloud, s - rr - 0.0035 * np.sin(w + s * 150), 0.012)
    plate = np.maximum(np.maximum(np.abs(X) - 0.24, np.abs(Z) - 0.215), np.maximum(-0.36 - Y, Y + 0.29))
    hands = np.where((Y > 0.72) & (Z > 0.06), she, 0.09)
    out = join(join(robe, cloak, 0.004), hands, 0.003)
    out = join(out, head, 0.003)
    out = join(out, veil, 0.003)
    out = join(out, boy, 0.003)
    out = join(out, join(cloud, plate, 0.01), 0.006)

    def close(F, man):
        X, Y, Z = F.x, F.y, F.z
        return lids(F, b, lips(F, b, np.where((Y > 1.33) & (Z > crown[2] + 0.035), man, 0.09)), 0.002)

    parts = [('head', *close_up(V, T, (h[0], h[1] + 0.02, h[2] + 0.055), (0.075, 0.105, 0.075), close), 6000)]
    return F, out, 22000, parts


@figure
def fireman():
    """a volunteer fireman in parade dress: helmet with a crest, buttoned tunic, belt, the axe over his left shoulder"""
    F = Field((-0.42, -0.03, -0.3), (0.42, 1.62, 0.44), 0.0076)
    X, Y, Z = F.x, F.y, F.z
    b = Body(MAN, 1.74)
    pose = {
        'upperarm01.L': (0.2, -0.97, -0.02),
        'lowerarm01.L': ((-0.5, -0.02, 0.87), -10),
        'wrist.L': ((-0.838, 0.524, 0.157), -10),
        'upperleg01.L': (-0.185, -0.97, 0.17),
        'upperleg01.R': (0.185, -0.97, 0.17),
        'lowerleg01.L': (0.0, -1, -0.03),
        'lowerleg01.R': (0.0, -1, -0.03),
        'foot.L': (0.16, -0.42, 0.9),
        'foot.R': (-0.16, -0.42, 0.9),
        'upperarm01.R': (-0.2, -0.98, 0.0),
        'lowerarm01.R': ((-0.05, -0.97, 0.2), 0),
        'wrist.R': ((0.0, -0.98, 0.18), 20),
    }
    # the left hand closes round the shaft: d along it, h where the hand points, n out of the palm
    d, h = np.array([0.478, 0.842, -0.249]), np.array([-0.838, 0.524, 0.157])
    n = np.cross(h, d)
    pose.update(curl('R', 24))
    for f in range(2, 6):
        for q, a in ((1, 58), (2, 92), (3, 58)):
            pose['finger%d-%d.L' % (f, q)] = ('turn', tuple(-d), a)
    pose.update({'finger1-1.L': tuple(0.45 * h + 0.6 * d + 0.5 * n), 'finger1-2.L': tuple(0.85 * h + 0.15 * d + 0.5 * n), 'finger1-3.L': tuple(0.95 * h - 0.25 * d + 0.2 * n)})
    b.bend(pose)
    V, T = b.mesh()
    man = F.body(V, T, F.y > -1)
    hip = (b.at('upperleg01.L') + b.at('upperleg01.R')) / 2
    neck, head = b.at('neck01'), b.at('head')
    y = F.y[0, :, 0]
    col = lambda v: v[None, :, None]
    # trousers with a crease and a stripe down the seam, boots
    legs = 9.0
    for s, e in (('L', 1), ('R', -1)):
        h, k, a = b.at('upperleg01.' + s), b.at('lowerleg01.' + s), b.at('foot.' + s)
        d1, _ = segment(F, h + [-0.008 * e, 0, 0], k, 0.094, 0.077)
        d2, u = segment(F, k, a + [0, 0.02, 0.0], 0.076, 0.074)
        d2 = d2 + creases(F, k, a, 2.4, 6 + e, 0.006) * np.clip(u * 1.6 - 0.3, 0.1, 1)
        front = 0.0045 * np.exp(-(((X - k[0]) / 0.01) ** 2)) * (Z > k[2]) * (Y < hip[1] - 0.12)
        stripe = np.maximum(np.maximum(np.abs(Z - k[2] + 0.004) - 0.011, np.abs(np.minimum(d1, d2)) - 0.0045), (h[0] - X) * e + 0.03)
        leg = join(join(d1 - front * 0.8, np.maximum(d2 - front, 0.06 - Y), 0.012), stripe, 0.002)
        legs = join(legs, leg, 0.018) if not np.isscalar(legs) else leg
    # the tunic, close at the waist, its skirt flared
    w = np.clip(neck[1] - 0.1 - Y, 0, 1)
    trunk = np.where(np.abs(X) + 0.3 * w < 0.26, man, 0.09)
    trunk = np.where(Y > hip[1] + 0.02, trunk, 0.09)
    reach, _ = segment(F, b.at('lowerarm01.L'), b.tip('finger3-1.L'), 0.07, 0.075)
    trunk = np.where((reach < 0) & (Z > 0.158), 0.09, trunk)  # not the hand in front of it
    trunk = gaussian_filter(trunk, 2.0) - 0.021
    trunk = np.maximum(trunk, Y - neck[1] - 0.004 + 0.28 * np.clip(np.abs(X) - 0.075, 0, 1))
    pull = 0.012 * np.exp(-(((Y - hip[1] - 0.155) / 0.05) ** 2))  # the belt draws it in
    trunk = np.maximum(trunk + pull, hip[1] + 0.04 - Y)
    belt = hip[1] + 0.155
    ax = col(ramp(y, (hip[1] - 0.17, 0.224), (hip[1] - 0.05, 0.212), (belt, 0.186), (belt + 0.12, 0.17), (belt + 0.26, 0.13)))
    az = col(ramp(y, (hip[1] - 0.17, 0.172), (hip[1] - 0.05, 0.164), (belt, 0.148), (belt + 0.12, 0.13), (belt + 0.26, 0.08)))
    q = np.arctan2(X, Z)
    tail = skirt(F, ax, az, hip[2] + 0.004, np.sin(q * 6 + 1.4 * np.sin(Y * 9)), col(ramp(y, (hip[1] - 0.17, 0.006), (belt, 0.0015), (belt + 0.3, 0.0))))
    tail = np.maximum(tail, np.maximum(hip[1] - 0.165 + 0.006 * np.sin(q * 3) - Y, Y - belt - 0.24))
    tunic_ = join(trunk, tail, 0.035)
    edge = np.maximum(np.maximum(np.abs(X - 0.018) - 0.0028, 0.03 - Z), -tunic_ - 0.007)  # where it closes in front
    tunic_ = cut(tunic_, edge, 0.002)
    surface = lambda f, x, yy: F.z[0, 0, np.where(f[np.argmin(np.abs(F.x[:, 0, 0] - x)), np.argmin(np.abs(y - yy))] < 0)[0].max()]
    base = tunic_
    for k in range(5):
        yb = neck[1] - 0.075 - 0.072 * k
        tunic_ = join(tunic_, np.sqrt(X**2 + (Y - yb) ** 2 + ((Z - surface(base, 0.0, yb)) * 1.4) ** 2) - 0.0108, 0.002)
    for e in (-1, 1):
        for x0, y0, hx, hy in ((0.094, neck[1] - 0.175, 0.046, 0.05), (0.108, hip[1] - 0.045, 0.056, 0.062)):  # pockets with flaps
            pk = np.maximum(np.maximum(np.abs(X * e - x0) - hx, np.abs(Y - y0) - hy), np.maximum(np.abs(base) - 0.0065, 0.02 - Z))
            flap = np.maximum(np.maximum(np.abs(X * e - x0) - hx - 0.004, np.abs(Y - y0 - hy + 0.012 + 0.1 * np.abs(X * e - x0)) - 0.017), np.maximum(np.abs(base) - 0.011, 0.02 - Z))
            tunic_ = join(join(tunic_, pk, 0.002), flap, 0.002)
            yb = y0 + hy - 0.02
            tunic_ = join(tunic_, np.sqrt((X * e - x0) ** 2 + (Y - yb) ** 2 + ((Z - surface(base, x0 * e, yb) - 0.008) * 1.3) ** 2) - 0.0075, 0.002)
    strap = np.maximum(np.maximum(np.abs(np.abs(X) - 0.115) - 0.042, np.abs(Z - neck[2] - 0.012) - 0.019), np.abs(trunk) - 0.0085)  # on the shoulders
    tunic_ = join(tunic_, np.maximum(strap, neck[1] - 0.12 - Y), 0.002)
    girdle = np.maximum(np.abs(base - 0.002) - 0.0085, np.abs(Y - belt) - 0.025)
    buckle = np.maximum(np.maximum(np.abs(X) - 0.034, np.abs(Y - belt) - 0.03), np.abs(Z - surface(tunic_, 0.0, belt) - 0.004) - 0.011)
    tunic_ = join(join(tunic_, girdle, 0.003), buckle, 0.002)
    for s, e in (('L', 1), ('R', -1)):
        a, el, h = b.at('upperarm01.' + s), b.at('lowerarm01.' + s), b.at('wrist.' + s)
        d1, _ = segment(F, a + [0, -0.012, 0], el, 0.069, 0.06)
        d2, _ = segment(F, el, h * 0.95 + el * 0.05, 0.058, 0.047)
        d1, d2 = d1 + creases(F, a, el, 2.2, 4 + e, 0.0034), d2 + creases(F, el, h, 2.6, 2 + e, 0.0032)
        cuff, _ = segment(F, h * 0.95 + el * 0.05, h * 0.72 + el * 0.28, 0.0505, 0.0545)
        r = (h - el) / np.linalg.norm(h - el)
        off = (X - h[0]) * r[0] + (Y - h[1]) * r[1] + (Z - h[2]) * r[2]
        arm = np.maximum(join(join(d1, d2, 0.012), cuff, 0.003), off + 0.006)  # cut off at the wrist
        tunic_ = join(tunic_, arm, 0.018)
    collar, _ = segment(F, neck + [0, -0.03, -0.004], neck + [0, 0.036, 0.01], 0.072, 0.066)
    collar = np.maximum(collar, np.maximum(Y - neck[1] - 0.03 + 0.3 * np.clip(Z - neck[2], -0.05, 0.1), neck[1] - 0.05 - Y))
    body = join(join(tunic_, collar, 0.003), legs, 0.004)
    boots = np.where(Y < 0.14, gaussian_filter(man, 1.3) - 0.013, 0.09)
    sole = np.maximum(boots - 0.006, np.abs(Y - 0.008) - 0.01)
    body = join(body, join(np.maximum(boots, -Y), sole, 0.002), 0.006)
    plinth = np.maximum(np.maximum(np.abs(X) - 0.27, np.abs(Z - 0.03) - 0.24), np.abs(Y + 0.006) - 0.016)
    body = join(body, plinth, 0.006)
    # the axe: its shaft through the left hand, over the shoulder; the blade looks away from him
    g = b.at('finger3-1.L') * 0.65 + b.tip('finger3-1.L') * 0.35 + n * 0.024
    top = np.array([b.at('upperarm01.L')[0] - 0.012, b.at('upperarm01.L')[1] + 0.105, b.at('upperarm01.L')[2] + 0.095])
    d = (top - g) / np.linalg.norm(top - g)
    low, high = g - d * 0.13, top + d * 0.36

    def axe(F):
        shaft, _ = segment(F, low, high, 0.0165, 0.0135)
        c = high - d * 0.035
        side = np.cross(d, [0, 0, 1.0])
        side = side / np.linalg.norm(side)
        out = np.cross(side, d)
        p = [(F.x - c[0]) * v[0] + (F.y - c[1]) * v[1] + (F.z - c[2]) * v[2] for v in (side, d, out)]
        wide = 0.036 + 0.05 * np.clip((p[0] - 0.02) / 0.13, 0, 1) ** 1.4
        blade = np.maximum(np.maximum(np.abs(p[0] - 0.06) - 0.085 - 0.012 * np.cos(np.clip(p[1] / 0.09, -1, 1) * 1.5), np.abs(p[1]) - wide), np.abs(p[2]) - 0.017 + 0.105 * np.clip(p[0], 0, 0.2) * 0.8)
        spike = np.sqrt((p[1] / 1.0) ** 2 + p[2] ** 2) - 0.02 * np.clip((p[0] + 0.12) / 0.1, 0, 1)
        spike = np.maximum(spike, np.maximum(p[0], -0.12 - p[0]))
        return join(join(shaft, blade, 0.004), spike, 0.006)

    def crest(F, man):
        X, Y, Z = F.x, F.y, F.z
        face = lids(F, b, np.where(Y > neck[1] - 0.075, lips(F, b, man), 0.09), 0.003)
        face = hair(F, b, face, 5, 0.006, 60)
        t = np.array([head[0], V[:, 1].max(), head[2] + 0.014])
        hx, hz = X - t[0], Z - t[2]
        hy = Y - t[1] + 0.075 + 0.10 * hz  # it sits level with the brow
        dome = (np.sqrt((hx / 0.098) ** 2 + (hz / 0.122) ** 2 + (np.maximum(hy, 0) / 0.116) ** 2) - 1) * 0.1
        shell = np.maximum(dome, -hy)
        r = np.sqrt((hx / 0.1) ** 2 + (hz / 0.124) ** 2)
        drop = 0.03 * np.clip((r - 1) / 0.35, 0, 1) + 0.035 * np.clip(-hz / 0.16, 0, 1) * np.clip((r - 0.98) / 0.3, 0, 1)
        brim = np.maximum((np.sqrt((hx / 0.128) ** 2 + ((hz - 0.004) / 0.168) ** 2) - 1) * 0.13, np.abs(hy + drop - 0.002) - 0.0058)
        band = np.maximum((r - 1.045) * 0.1, np.abs(hy - 0.016) - 0.014)
        comb = np.maximum(np.maximum(np.abs(hx) - 0.0095 - 0.004 * np.clip(hy / 0.12, 0, 1), (np.sqrt((hz / 0.128) ** 2 + (np.maximum(hy, 0) / 0.158) ** 2) - 1) * 0.12), 0.04 - hy)
        rib = np.maximum(dome - 0.0042, np.maximum(np.abs(np.sin(np.arctan2(hx, hz) * 3)) * r * 0.1 - 0.0055, 0.03 - hy))
        shield = np.maximum(np.maximum(np.sqrt((hx / 0.036) ** 2 + ((hy - 0.058) / 0.046) ** 2) - 1, 0) * 0.036, np.maximum(np.abs(dome - 0.004) - 0.0062, 0.02 - hz))
        helm = join(join(join(join(join(shell, brim, 0.01), band, 0.002), comb, 0.005), rib, 0.003), shield, 0.002)
        face = np.maximum(face, hy - 0.002)
        chin = []
        for e in (-1, 1):  # the strap
            j = b.at('oris05')
            line, _ = segment(F, (0.088 * e, t[1] - 0.085, t[2] + 0.01), (0.034 * e, j[1] - 0.052, j[2] - 0.012), 0.0062, 0.0062)
            chin.append(line)
        return join(join(join(face, helm, 0.003), chin[0], 0.002), chin[1], 0.002)

    parts = [('head', *close_up(V, T, (head[0], head[1] + 0.075, head[2] + 0.0), (0.17, 0.215, 0.215), crest), 20000)]
    parts += [(s, *hand_(b, V, T, s), 5000) for s in 'LR']
    c = (low + high) / 2
    A_ = Field(c - np.abs(high - low) / 2 - [0.13, 0.12, 0.09], c + np.abs(high - low) / 2 + [0.18, 0.12, 0.09], 0.0042)
    parts.append(('axe', A_, axe(A_), 3000))
    return F, body, 32000, parts


def seated(mix, height, pose, seat):
    """a body that sits: its thighs lie at the height of the seat, its feet on y = 0"""
    b = Body(mix, height)
    p = {}
    for s, e in (('L', 1), ('R', -1)):
        p['upperleg01.' + s] = (0.13 * e, -0.03, 0.99)
        p['lowerleg01.' + s] = (0.03 * e, -0.995, 0.04)
        p['foot.' + s] = (0.16 * e, -0.42, 0.9)
    p.update(pose)
    b.bend(p)
    V, T = b.mesh()
    low = V[:, 1].min()
    b.P = b.P - [0, low, 0]
    at, tip = b.at, b.tip
    b.at, b.tip = (lambda j: at(j) - [0, low, 0]), (lambda j: tip(j) - [0, low, 0])
    return b, V - [0, low, 0], T


def creases(F, a, b, n, seed, k=0.006):
    """folds across a sleeve or a trouser leg"""
    _, t = segment(F, a, b, 0.1, 0.1)
    q = around(F, a, b)
    return k * np.sin(t * n * 6.28 + 1.3 * np.sin(q + seed) + 0.8 * np.sin(2 * q + 2 * seed)) * (0.45 + 0.55 * np.sin(q * 1.0 + seed))


@figure
def suitor():
    """a man of the country about 1900, in his good suit and hat, sits with his hands on his knees"""
    F = Field((-0.42, -0.02, -0.3), (0.42, 1.6, 0.74), 0.0078)
    X, Y, Z = F.x, F.y, F.z
    pose = {
        'upperarm01.L': (0.2, -0.86, 0.46),
        'upperarm01.R': (-0.22, -0.88, 0.42),
        'lowerarm01.L': ((-0.1, -0.7, 0.71), 55),
        'lowerarm01.R': ((0.08, -0.72, 0.69), -55),
        'wrist.L': ((0.05, -0.34, 0.94), 65),
        'wrist.R': ((-0.05, -0.34, 0.94), -65),
        'head': ('turn', (0, 1, 0), 9),
        'neck01': ('turn', (0, 1, 0), 5),
        'spine03': ('turn', (1, 0, 0), 3),
    }
    pose.update(curl('L', 20)), pose.update(curl('R', 20))
    b, V, T = seated(MAN, 1.72, pose, 0.5)
    man = F.body(V, T, F.y > -1)
    hip = (b.at('upperleg01.L') + b.at('upperleg01.R')) / 2
    neck, head = b.at('neck01'), b.at('head')
    # trousers
    legs = 9.0
    for s, e in (('L', 1), ('R', -1)):
        h, k, a = b.at('upperleg01.' + s), b.at('lowerleg01.' + s), b.at('foot.' + s)
        d1, _ = segment(F, h, k + [0, 0.005, 0], 0.1, 0.078)
        d2, u = segment(F, k, a + [0, 0.035, 0.0], 0.074, 0.074)
        d2 = d2 + creases(F, k, a, 2.2, 2 + e, 0.006) * np.clip(1.15 - u * 1.3, 0.25, 1)
        d1 = d1 + creases(F, h, k, 3, 5 + e, 0.006)
        front = 0.0045 * np.exp(-(((X - k[0]) / 0.01) ** 2)) * (Z > a[2]) * np.clip(u * 3 - 0.4, 0, 1)  # the crease ironed into them
        leg = join(d1, np.maximum(d2 - front, 0.075 - Y), 0.03)
        legs = join(legs, leg, 0.02) if not np.isscalar(legs) else leg
    # the jacket: loose round the trunk, open in front, its tails spread over the seat
    w = 0.6 * np.clip(neck[1] - 0.1 - Y, 0, 1)
    trunk = np.where(np.abs(X) + w * 0.42 < 0.27, man, 0.09)
    trunk = np.where((Y > hip[1] - 0.02) & (Z < 0.32), trunk, 0.09)
    trunk = gaussian_filter(trunk, 2.0) - 0.024
    trunk = np.maximum(trunk, Y - neck[1] - 0.012 + 0.28 * np.clip(np.abs(X) - 0.075, 0, 1) + 0.32 * np.clip(Z - neck[2] + 0.01, 0, 0.2))
    y = F.y[0, :, 0]
    ax = ramp(y, (hip[1] - 0.1, 0.235), (hip[1] + 0.05, 0.222), (hip[1] + 0.22, 0.166), (hip[1] + 0.36, 0.11))[None, :, None]
    az = ramp(y, (hip[1] - 0.1, 0.19), (hip[1] + 0.05, 0.172), (hip[1] + 0.22, 0.12), (hip[1] + 0.36, 0.05))[None, :, None]
    tail = skirt(F, ax, az, hip[2] + 0.015, np.sin(np.arctan2(X, Z) * 7 + 3 * np.sin(Y * 8)), 0.006)
    tail = np.maximum(tail, np.maximum(hip[1] - 0.085 - 0.012 * np.sin(X * 14) - Y, Y - hip[1] - 0.36))
    jacket = join(trunk, tail, 0.06)
    t = np.clip((neck[1] - 0.02 - Y) / 0.42, 0, 1)  # from the collar down to the button
    vee = 0.088 * (1 - t) ** 0.9 - 9 * (Y < neck[1] - 0.44)
    inside = np.maximum(np.abs(X) - vee, 0.03 - Z)
    waist = jacket + 0.018 + 0.003 * np.sin(X * 0)
    jacket = cut(jacket, inside, 0.004)
    lapel = np.maximum(
        np.abs(np.abs(X) - vee - 0.026 - 0.02 * np.sin(np.clip(t, 0, 1) * 3.0)) - 0.026 - 0.016 * np.sin(np.clip(t * 1.1, 0, 1) * 3.0), np.maximum(np.abs(jacket + 0.002) - 0.0085, 0.03 - Z)
    )
    lapel = np.maximum(lapel, np.maximum(neck[1] - 0.43 - Y, Y - neck[1] + 0.0))
    jacket = join(jacket, lapel, 0.003)
    seam = np.maximum(np.maximum(np.abs(X - 0.006) - 0.0035, 0.05 - Z), Y - neck[1] + 0.42)
    jacket = cut(jacket, np.maximum(seam, -jacket - 0.012), 0.002)
    for yb in (0.45, 0.54, 0.62):
        i = np.argmin(np.abs(F.y[0, :, 0] - (neck[1] - yb)))
        k = np.argmin(np.abs(F.x[:, 0, 0] - 0.028))
        z = F.z[0, 0, np.where(jacket[k, i] < 0)[0].max()]
        jacket = join(jacket, np.sqrt((X - 0.028) ** 2 + (Y - neck[1] + yb) ** 2 + ((Z - z) * 1.4) ** 2) - 0.0115, 0.002)
    for e in (-1, 1):  # flaps of the pockets
        q = np.maximum(np.maximum(np.abs(np.abs(X - 0.135 * e) - 0) - 0.055, np.abs(Y - hip[1] - 0.1 + 0.05 * (X * e - 0.135)) - 0.022), np.abs(jacket) - 0.0085)
        jacket = join(jacket, np.maximum(q, 0.0 - Z), 0.003)
    for s, e in (('L', 1), ('R', -1)):
        a, el, h = b.at('upperarm01.' + s), b.at('lowerarm01.' + s), b.at('wrist.' + s)
        d1, _ = segment(F, a + [0, -0.012, 0], el, 0.07, 0.062)
        d2, u = segment(F, el, h * 0.95 + el * 0.05, 0.06, 0.05)
        d1 = d1 + creases(F, a, el, 2.5, 3 + e, 0.006)
        d2 = d2 + creases(F, el, h, 3, 1 + e, 0.006)
        jacket = join(jacket, join(d1, d2, 0.025), 0.022)
    # waistcoat with its buttons, collar and tie
    waist = np.maximum(waist, np.maximum(np.abs(X) - 0.12, 0.02 - Z))
    waist = np.maximum(waist, neck[1] - 0.5 - Y)
    for k in range(5):
        yb = neck[1] - 0.17 - 0.055 * k
        i = np.argmin(np.abs(F.y[0, :, 0] - yb))
        z = F.z[0, 0, np.where(waist[F.shape[0] // 2, i] < 0)[0].max()]
        waist = join(waist, np.sqrt(X**2 + (Y - yb) ** 2 + ((Z - z) * 1.3) ** 2) - 0.0085, 0.002)
    collar, _ = segment(F, neck + [0, -0.03, -0.004], neck + [0, 0.035, 0.008], 0.071, 0.064)
    collar = np.maximum(collar, np.maximum(Y - neck[1] - 0.022 + 0.3 * np.clip(Z - neck[2], -0.05, 0.1), neck[1] - 0.05 - Y))
    knot = np.sqrt((X / 1.0) ** 2 + ((Y - neck[1] + 0.045) / 1.2) ** 2 + ((Z - neck[2] - 0.068) / 0.8) ** 2) - 0.016
    suit = join(join(jacket, waist, 0.002), join(collar, knot, 0.004), 0.003)
    body = join(suit, legs, 0.006)

    # head: short hair, a moustache, the hat with its band
    def crest(F, man):
        X, Y, Z = F.x, F.y, F.z
        face = lids(F, b, np.where(Y > neck[1] - 0.075, lips(F, b, man), 0.09), 0.002)
        face = hair(F, b, face, 5, 0.007, 60)
        m = b.at('oris05')
        c, s = math.cos(math.radians(14)), math.sin(math.radians(14))
        u, v = (X - m[0]) * c - (Z - m[2]) * s, (X - m[0]) * s + (Z - m[2]) * c
        must = np.sqrt((u / 0.034) ** 2 + ((Y - m[1] - 0.007 + 0.16 * np.abs(u)) / 0.009) ** 2 + ((v + 0.002) / 0.014) ** 2) - 1
        face = join(face, must * 0.009 + 0.0011 * np.sin(u * 620), 0.004)
        top = np.array([head[0], V[:, 1].max(), head[2] + 0.012])
        hx, hz = X - top[0], Z - top[2]
        hu, hv = hx * c - hz * s, hx * s + hz * c
        lean = 0.10 * hv
        hy = Y - top[1] + 0.058 + lean
        r = np.sqrt((hu / 0.1) ** 2 + (hv / 0.122) ** 2)
        taper = 1 - 0.95 * np.clip(hy, 0, 0.13)
        crown = np.maximum((r - taper) * 0.1, np.abs(hy - 0.055) - 0.055)
        dent = np.sqrt((hu / 0.028) ** 2 + ((hy - 0.118) / 0.032) ** 2) - 1
        crown = cut(soft(F, crown, 1.2), np.maximum(dent * 0.026, np.abs(hv + 0.01) - 0.085), 0.018)
        band = np.maximum((r - 1.055) * 0.1, np.abs(hy - 0.018) - 0.017)
        curl_ = 0.03 * np.clip(r - 1.1, 0, 1) ** 1.3 * (1 + 0.9 * np.abs(hu) / 0.17) - 0.012 * np.clip(hv / 0.2, 0, 1)
        brim = np.maximum((np.sqrt((hu / 0.152) ** 2 + (hv / 0.176) ** 2) - 1) * 0.152, np.abs(hy - curl_) - 0.0062)
        hat = join(join(crown, band, 0.002), brim, 0.008)
        face = np.maximum(face, hy - 0.004)
        return join(face, soft(F, hat, 0.45), 0.003)

    parts = [('head', *close_up(V, T, (head[0], head[1] + 0.07, head[2] + 0.02), (0.2, 0.2, 0.22), crest), 18000)]
    parts += [(s, *hand_(b, V, T, s), 5000) for s in 'LR']
    shoes = np.where(Y < 0.12, gaussian_filter(man, 1.3) - 0.011, 0.09)
    sole = np.maximum(shoes - 0.006, np.abs(Y - 0.008) - 0.009)
    body = join(body, join(np.maximum(shoes, -Y), sole, 0.002), 0.006)
    return F, body, 30000, parts


@figure
def sweetheart():
    """a young woman in long skirts, shawl and headscarf, embroiders a handkerchief in her lap"""
    F = Field((-0.56, -0.02, -0.4), (0.56, 1.5, 0.78), 0.0082)
    X, Y, Z = F.x, F.y, F.z
    pose = {
        'upperarm01.L': (0.3, -0.94, 0.12),
        'upperarm01.R': (-0.3, -0.94, 0.12),
        'lowerarm01.L': ((-0.55, 0.0, 0.83), -30),
        'lowerarm01.R': ((0.55, 0.06, 0.83), 30),
        'wrist.L': ((-0.7, -0.05, 0.7), -25),
        'wrist.R': ((0.62, 0.08, 0.78), 35),
        'head': ('turn', (1, 0, 0), 13),
        'neck01': ('turn', (1, 0, 0), 7),
        'upperleg01.L': (0.1, -0.03, 0.99),
        'upperleg01.R': (-0.1, -0.03, 0.99),
    }
    pose.update(curl('L', 24)), pose.update(curl('R', 30))
    for s, e in (('L', -1), ('R', 1)):
        pose.update({'finger1-1.' + s: (0.3 * e, 0.5, 0.8), 'finger1-2.' + s: (0.62 * e, 0.1, 0.78), 'finger1-3.' + s: (0.72 * e, -0.15, 0.68)})
    b, V, T = seated(WOMAN, 1.62, pose, 0.48)
    she = F.body(V, T, F.y > 0.5)
    hip = (b.at('upperleg01.L') + b.at('upperleg01.R')) / 2
    knee = (b.at('lowerleg01.L') + b.at('lowerleg01.R')) / 2
    neck, head = b.at('neck01'), b.at('head')
    y = F.y[0, :, 0]
    col = lambda v: v[None, :, None]
    # the skirt: over the knees, then in deep folds to the ground
    lap = hip[1] + 0.105
    ax = col(ramp(y, (0.0, 0.5), (0.16, 0.44), (0.36, 0.345), (lap - 0.04, 0.27), (lap + 0.06, 0.2), (lap + 0.2, 0.15)))
    az = col(ramp(y, (0.0, 0.43), (0.16, 0.39), (0.36, 0.345), (lap - 0.04, 0.29), (lap + 0.06, 0.18), (lap + 0.2, 0.11)))
    mid = (hip[2] + knee[2]) / 2
    cz = col(ramp(y, (0.0, mid + 0.02), (0.36, mid + 0.03), (lap - 0.04, mid + 0.005), (lap + 0.06, hip[2] + 0.07), (lap + 0.2, hip[2] + 0.02)))
    amp = col(ramp(y, (0.0, 0.03), (0.2, 0.025), (0.4, 0.014), (lap, 0.005), (1.0, 0.0)))
    t = np.arctan2(X / 0.45, (Z - mid - 0.02) / 0.4)
    skirt_ = skirt(F, ax, az, cz, pleats(t + 0.1 * np.sin(Y * 5), Y, 23, 17, 0.62, 0.9), amp)
    hem = 0.022 + 0.01 * np.sin(t * 7)
    skirt_ = np.maximum(skirt_, np.maximum(hem - Y, Y - lap - 0.16))
    for s in ('L', 'R'):
        d1, _ = segment(F, b.at('upperleg01.' + s) + [0, 0.02, 0], b.at('lowerleg01.' + s) + [0, 0.03, 0], 0.11, 0.095)
        skirt_ = join(skirt_, d1, 0.09)
    line = np.maximum(np.abs(Y - 0.1 - 0.01 * np.sin(t * 7)) - 0.006, np.abs(skirt_) - 0.012)  # a braid along the hem
    skirt_ = join(skirt_, np.maximum(line, 0.02 - Y), 0.004)
    apron = np.maximum(np.abs(X) - 0.17 - 0.12 * np.clip(0.55 - Y, 0, 1), np.maximum(np.maximum(0.17 - Y, 0.12 - Z), np.abs(skirt_ - 0.002) - 0.008))
    apron = np.maximum(apron, Y - lap - 0.08) - 0.0025 * np.sin(X * 210) * (Y < 0.5)
    skirt_ = join(skirt_, apron, 0.003)
    # bodice and sleeves
    trunk = np.where(np.abs(X) + 0.5 * np.clip(neck[1] - 0.12 - Y, 0, 1) < 0.25, she, 0.09)
    trunk = np.where(Z < 0.165, trunk, 0.09)  # not the hands
    trunk = gaussian_filter(trunk, 1.6) - 0.012
    trunk = np.maximum(trunk, np.maximum(hip[1] - Y, Y - neck[1] - 0.02))
    top = join(trunk, skirt_, 0.02)
    for s, e in (('L', 1), ('R', -1)):
        a, el, h = b.at('upperarm01.' + s), b.at('lowerarm01.' + s), b.at('wrist.' + s)
        d1, _ = segment(F, a + [0, -0.01, 0], el, 0.066, 0.068)
        d2, u = segment(F, el, h * 0.93 + el * 0.07, 0.066, 0.045)
        d1, d2 = d1 + creases(F, a, el, 2.5, 7 + e, 0.006), d2 + creases(F, el, h, 3.2, 4 + e, 0.007)
        cuff, _ = segment(F, h * 0.96 + el * 0.04, h * 0.9 + el * 0.1, 0.043, 0.045)
        top = join(top, join(join(d1, d2, 0.03), cuff, 0.003), 0.025)
    # the shawl: over both shoulders, crossed on the breast, with a fringe
    arms_ = np.where((Y > lap) & (Y < neck[1] + 0.05), top, 0.09)
    lay = gaussian_filter(np.clip(arms_, -0.08, 0.09), 3.0) - 0.014
    q = np.arctan2(X, Z)
    low = neck[1] - 0.29 - 0.13 * np.cos(q) ** 2 * (Z < 0) + 0.14 * np.cos(q) * (Z > 0) + 0.012 * np.sin(q * 6)
    folds = 0.006 * np.sin((np.abs(X) * 0.8 + Y * 0.9) * 70 + 2 * np.sin(X * 9))
    shawl = np.maximum(lay - folds, np.maximum(low - Y, Y - neck[1] - 0.012 + 0.3 * np.clip(np.abs(X) - 0.07, 0, 1) + 0.6 * np.clip(Z - neck[2], 0, 0.2)))
    over = X * 0.8 + (Y - neck[1] + 0.2) * 0.6  # one side lies over the other
    shawl = shawl - 0.006 * (np.clip(over / 0.012, -1, 1) * (Z > 0.03))
    fringe = np.maximum(np.abs(lay + 0.004) - 0.0075, np.maximum(low - 0.05 - Y, Y - low - 0.01)) - 0.0022 * np.sin(q * 96)
    top = join(join(top, shawl, 0.004), fringe, 0.005)

    # the face, a parting under the scarf; the scarf tied behind, its ends over the breast
    def crest(F, she):
        X, Y, Z = F.x, F.y, F.z
        face = lids(F, b, np.where(Y > neck[1] - 0.09, lips(F, b, she), 0.09))
        face = hair(F, b, face, 9, 0.014, 40)
        skull = np.where(Y > neck[1] + 0.02, she, 0.09)
        hood = soft(F, skull, 2.6) - 0.021
        f = b.at('head')
        c, s = math.cos(math.radians(20)), math.sin(math.radians(20))
        fy, fz = (Y - f[1]) * c + (Z - f[2]) * s, -(Y - f[1]) * s + (Z - f[2]) * c  # along the face and out of it
        open_ = np.maximum(np.sqrt((X / 0.07) ** 2 + ((fy - 0.045) / 0.102) ** 2) - 1, (0.035 - fz) / 0.07) * 0.07
        hood = cut(hood, open_, 0.012)
        fall = np.clip(f[1] + 0.06 - Y, 0, 0.5)
        back = np.sqrt((X / (0.1 + 0.3 * fall)) ** 2 + ((Z - f[2] + 0.03 + 0.24 * fall) / (0.085 - 0.06 * fall)) ** 2)
        back = np.maximum((back - 1) * 0.06, np.maximum(Y - f[1] - 0.05, neck[1] - 0.25 + 0.55 * np.abs(X) - Y))
        hood = join(hood, back - 0.005 * np.sin(X * 95 + 3 * np.sin(Y * 12)), 0.03)
        for e in (-1, 1):
            p = [np.array([0.085 * e, f[1] - 0.02, f[2] + 0.02]), np.array([0.092 * e, neck[1] - 0.03, neck[2] + 0.06]), np.array([0.07 * e, neck[1] - 0.17, neck[2] + 0.05])]
            for a_, b_, ra, rb in ((p[0], p[1], 0.024, 0.03), (p[1], p[2], 0.03, 0.036)):
                d_, _ = segment(F, a_, b_, ra, rb)
                hood = join(hood, d_ - 0.0035 * np.sin((X * e * 1.0 + Z * 0.5) * 190), 0.02)
        hem_ = np.maximum(np.abs(open_ - 0.007) - 0.005, np.abs(hood) - 0.009)
        hood = join(hood, hem_, 0.003)
        return join(face, hood, 0.003)

    parts = [('head', *close_up(V, T, (0, neck[1] - 0.02, neck[2] - 0.02), (0.2, 0.31, 0.26), crest, 0.0034), 24000)]
    # the handkerchief over her lap, drawn up by the hand that holds it
    g = (b.tip('finger3-1.L') + b.tip('finger3-1.R')) / 2

    def work(F, she):
        X, Y, Z = F.x, F.y, F.z
        u, w = X - g[0], Z - g[2]
        level = g[1] - 0.012 - 1.35 * np.clip(np.sqrt(u * u + w * w) - 0.03, 0, 0.16) ** 1.25 + 0.007 * np.sin(np.arctan2(u, w) * 7)
        cloth = np.maximum(np.abs(Y - level) * 0.62 - 0.0042, np.maximum(np.abs(u) - 0.17, np.abs(w) - 0.17))
        out = cloth
        for s in 'LR':
            h, tip = b.at('wrist.' + s), b.tip('finger3-3.' + s)
            d = (tip - h) / np.linalg.norm(tip - h)
            off = (X - h[0]) * d[0] + (Y - h[1]) * d[1] + (Z - h[2]) * d[2]
            far = np.sqrt((X - h[0]) ** 2 + (Y - h[1]) ** 2 + (Z - h[2]) ** 2)
            out = join(out, np.where((off > -0.02) & (far < 0.21) & (Z > h[2] - 0.045) & (Y > h[1] - 0.09), she, 0.09), 0.003)
        return out

    parts.append(('hands', *close_up(V, T, g + [0, -0.03, 0.02], (0.2, 0.15, 0.22), work, 0.0034), 16000))
    body = top
    for s in ('L', 'R'):
        a_ = b.at('foot.' + s)
        toe, _ = segment(F, (a_[0] * 0.9, 0.028, mid + 0.34), (a_[0] * 0.95, 0.012, mid + 0.47), 0.038, 0.02)
        body = join(body, np.maximum(toe, -Y), 0.004)
    return F, body, 34000, parts


# ---------------------------------------------------------------- the doll in the playground
DOLL = [
    (0.62, 0.0),
    (0.70, 0.25),
    (0.98, 0.70),
    (1.33, 1.20),
    (1.72, 1.75),
    (2.05, 2.30),
    (2.28, 2.85),
    (2.35, 3.35),
    (2.26, 3.80),
    (1.98, 4.25),
    (1.55, 4.58),
    (1.08, 4.70),
    (0.62, 4.62),
    (0.25, 4.45),
    (0.0, 4.32),
]


def smooth_line(p, n=5):
    p = [np.array(q, float) for q in p]
    g = lambda i: p[min(max(i, 0), len(p) - 1)]
    out = []
    for i in range(len(p) - 1):
        a, b, c, d = g(i - 1), g(i), g(i + 1), g(i + 2)
        for k in range(n):
            t = k / n
            out.append(0.5 * ((2 * b) + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t**3))
    return out + [p[-1]]


class Heart:
    """a heart as if it were blown up: how thick it is at each point of its outline's plane, x to its left, y up"""

    step = 0.025

    def __init__(self, thick=1.24):
        from scipy.interpolate import PchipInterpolator
        from scipy.sparse import coo_matrix
        from scipy.sparse.linalg import spsolve
        from skimage.draw import polygon

        t = np.arange(len(DOLL))
        p = np.array(DOLL)
        u = np.linspace(0, len(DOLL) - 1, 300)
        side = np.stack([PchipInterpolator(t, p[:, k])(u) for k in (0, 1)], 1)
        ring = np.concatenate([[(0.0, -0.9), (0.5, -0.9)], side, side[::-1] * [-1, 1], [(-0.5, -0.9)]])
        self.lo = np.array([-2.6, -1.0])
        n = np.array([209, 237])
        m = np.zeros(n, bool)
        q = (ring - self.lo) / self.step
        i, j = polygon(q[:, 0], q[:, 1], m.shape)
        m[i, j] = True
        k = -np.ones(n, int)
        k[m] = np.arange(m.sum())
        r, c, v = [np.arange(m.sum())], [np.arange(m.sum())], [np.full(m.sum(), 4.0)]
        for di, dj in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            o = np.roll(k, (di, dj), (0, 1))
            a = m & (o >= 0)
            r.append(k[a]), c.append(o[a]), v.append(np.full(a.sum(), -1.0))
        x = spsolve(coo_matrix((np.concatenate(v), (np.concatenate(r), np.concatenate(c)))).tocsc(), np.ones(m.sum()))
        f = np.zeros(n)
        f[m] = x / x.max()
        self.f = spline_filter(gaussian_filter(f, 1.0) - 0.004)
        self.thick = thick

    def fill(self, x, y):
        x, y = np.broadcast_arrays(np.asarray(x, float), np.asarray(y, float))
        q = np.stack([(x - self.lo[0]) / self.step, (y - self.lo[1]) / self.step]).reshape(2, -1)
        return map_coordinates(self.f, q, order=3, mode='constant', cval=-0.02, prefilter=False).reshape(x.shape)

    def z(self, x, y):
        return self.thick * np.sqrt(np.maximum(self.fill(x, y), 0))


def heart(known=[]):
    if not known:
        known.append(Heart())
    return known[0]


def heart_line(s, n=120):
    t = np.linspace(0, 2 * np.pi, n + 1)[:-1]
    return np.stack([16 * np.sin(t) ** 3, 13 * np.cos(t) - 5 * np.cos(2 * t) - 2 * np.cos(3 * t) - np.cos(4 * t) + 2.5], 1) * s / 32


def heart2(x, y, s):
    """a flat heart s wide about the middle of its bounding box, as a distance"""
    p = heart_line(s)
    q = np.stack(np.broadcast_arrays(x, y), -1).reshape(-1, 2)
    from matplotlib.path import Path
    from scipy.spatial import cKDTree

    d = cKDTree(np.concatenate([p + (np.roll(p, -1, 0) - p) * k / 4 for k in range(4)])).query(q)[0]
    return np.where(Path(p).contains_points(q), -d, d).reshape(np.broadcast(x, y).shape)


# openings: middle (x, y), width, which side: 1 front, -1 back, 0 the end to its right
OPENINGS = {'front': (0.55, 3.62, 1.06, 1), 'back': (-1.02, 3.42, 1.08, -1), 'door': (0.02, 0.98, 1.12, -1), 'blue': (1.28, 2.1, 0.86, -1)}


@figure
def doll():
    """a doll to climb inside: her skirt is a heart on its point; her arms go up as in the dances of the Minho"""
    H = heart()
    F = Field((-2.5, -0.03, -1.4), (2.5, 4.85, 1.4), 0.028)
    X, Y, Z = F.x, F.y, F.z
    fill = H.fill(X[:, :, 0], Y[:, :, 0])[:, :, None]
    g = (Z / H.thick) ** 2 - fill
    gr = np.sqrt(sum(np.square(k) for k in np.gradient(np.asarray(g, 'f4'), F.step)))
    d = np.clip(g / np.maximum(gr, 0.12), -0.5, 0.5)
    shell = np.maximum(d, -(d + 0.07))
    frame = 9.0
    for x, y, s, side in OPENINGS.values():
        h = heart2(X[:, :, 0] - x, Y[:, :, 0] - y, s)[:, :, None]
        on = Z * side > 0.0
        a = np.arctan2(X - x, Y - y)
        rim_ = np.maximum(np.maximum(h - 0.1 - 0.022 * np.cos(a * 26), -h - 0.02), np.abs(d - 0.012) - 0.03)
        frame = np.minimum(frame, np.where(on, rim_, 9.0))
        shell = np.where(on, np.maximum(shell, -h), shell)
    y = 0.78  # at the end beside the door, where the small slide comes out
    hole = (np.sqrt((Z / 0.34) ** 2 + ((Y - y) / 0.44) ** 2) - 1) * 0.34
    shell = np.where(X < -0.35, np.maximum(shell, -hole), shell)
    out = join(shell, frame, 0.02)
    out = np.maximum(out, -Y)
    return F, out, 9000


@figure
def dancer():
    """what stands on it: bodice, arms and neck"""
    F = Field((-1.62, 4.1, -0.42), (1.62, 7.3, 0.42), 0.018)
    X, Y, Z = F.x, F.y, F.z
    y = F.y[0, :, 0]
    col = lambda v: v[None, :, None]
    ax, az = col(ramp(y, (4.1, 0.34), (4.45, 0.35), (4.86, 0.44), (5.05, 0.42), (5.16, 0.27), (5.24, 0.15), (5.6, 0.14))), col(
        ramp(y, (4.1, 0.27), (4.45, 0.275), (4.86, 0.31), (5.05, 0.26), (5.16, 0.19), (5.24, 0.145), (5.6, 0.14))
    )
    trunk = np.maximum((np.sqrt((X / ax) ** 2 + (Z / az) ** 2) - 1) * np.minimum(ax, az), np.maximum(4.12 - Y, Y - 5.62))
    t = np.arctan2(X, Z)
    edge = 4.9 + 0.03 * np.cos(t * 12)
    bodice = np.maximum(trunk - 0.022, np.maximum(4.13 - Y, Y - edge))
    body = join(trunk, bodice, 0.004)
    p = smooth_line([(0.32, 5.04), (0.62, 4.97), (0.98, 5.02), (1.28, 5.24), (1.43, 5.62), (1.38, 6.05), (1.16, 6.5), (0.8, 6.86), (0.42, 7.05), (0.17, 7.1)], 9)
    n = len(p) - 1
    for e in (-1, 1):
        for k in range(n):
            a, b = p[k], p[k + 1]
            r = lambda t: 0.115 - 0.05 * t + 0.02 * np.exp(-(((t - 0.96) / 0.05) ** 2))
            d, _ = segment(F, (a[0] * e, a[1], 0.05 * k / n), (b[0] * e, b[1], 0.05 * (k + 1) / n), r(k / n), r((k + 1) / n))
            body = join(body, d, 0.03 if k > 3 else 0.06)
        thumb, _ = segment(F, (0.38 * e, 7.05, 0.05), (0.27 * e, 6.965, 0.085), 0.036, 0.027)
        body = join(body, thumb, 0.03)
    return F, body, 5200


@figure
def dollhead():
    F = Field((-0.56, 5.36, -0.56), (0.56, 6.5, 0.56), 0.016)
    d = np.sqrt(F.x**2 + (F.y - 5.92) ** 2 + F.z**2) - 0.52
    return F, d, 1400


@figure
def dollhair():
    """dark hair drawn back into a bun, a ribbon round it"""
    F = Field((-0.66, 5.3, -1.12), (0.66, 6.72, 0.66), 0.016)
    X, Y, Z = F.x, F.y - 5.92, F.z
    d = np.sqrt((X / 1.0) ** 2 + (Y - 0.01) ** 2 + (Z + 0.015) ** 2) - 0.558
    comb = 0.007 * np.sin(np.arctan2(X, Y + 0.9) * 46)
    d = d + 0.014 * np.exp(-((X / 0.02) ** 2)) * (Z > -0.35)  # the parting
    line = 0.37 - 0.95 * np.abs(X) ** 1.3  # over the forehead it falls to both sides, at the back it ends at the nape
    k = np.clip((Z + 0.28) / 0.34, 0, 1)
    k = k * k * (3 - 2 * k)
    cap = np.maximum(d - comb, (line * k - 0.34 * (1 - k) - Y) * 0.8)
    cap = np.maximum(cap, -(d + 0.075))
    bun = np.sqrt((X / 1.08) ** 2 + (Y - 0.16) ** 2 + ((Z + 0.71) / 0.95) ** 2) - 0.275 - 0.01 * np.sin(np.arctan2(X, Y - 0.16) * 3 + np.hypot(X, Y - 0.16) * 46)
    return F, join(cap, bun, 0.05), 2600


@figure
def dollribbon():
    F = Field((-0.56, 5.66, -0.72), (0.56, 6.62, -0.36), 0.014)
    X, Y, Z = F.x, F.y - 6.1, F.z + 0.53
    ring = np.sqrt((np.sqrt(X**2 + (Y + 0.02) ** 2) - 0.2) ** 2 + (Z / 1.4) ** 2) - 0.036
    out = ring
    for e in (-1, 1):
        u, v = X * e - 0.05, Y - 0.27
        loop = np.sqrt(((u - 0.12) / 0.17) ** 2 + ((v - 0.02 - 0.25 * u) / (0.05 + 0.33 * np.clip(u, 0, 0.3))) ** 2 + (Z / 0.05) ** 2) - 1
        tail, _ = segment(F, (0.05 * e, 6.3, -0.55), (0.3 * e, 6.02, -0.6), 0.03, 0.045)
        out = join(join(out, loop * 0.05, 0.02), tail, 0.02)
    knot = np.sqrt((X / 1.2) ** 2 + (Y - 0.27) ** 2 + Z**2) - 0.055
    return F, join(out, knot, 0.02), 1800


# Her paint: two pictures, the front of the heart and its back, each unrolled into the lower four fifths, u running round her and
# v upwards. Above, in the first, lie side by side the face, the hair, the cloth of the bodice, the red of the ribbon and plain white.
TALL, PART, HALF = 4.85, 0.8, 0.54


def unroll(x, z, back=False, table=[]):
    """how far round the heart a point lies, 0 to 1 from the left end of the picture of its side to the right one"""
    if not table:
        a = np.linspace(-np.pi, np.pi, 2001)
        l = np.concatenate([[0], np.cumsum(np.hypot(np.diff(2.35 * np.sin(a)), np.diff(1.24 * np.cos(a))))])
        table += [a, l / l[-1] - 0.5]
    w = np.interp(np.arctan2(x / 2.35, z / 1.24), table[0], table[1])
    if back:
        w = np.where(w > 0, w - 0.5, w + 0.5)
    return np.clip(0.5 + w / HALF, 0.001, 0.999)


def spots(kind, v):
    """where in the picture the points of the smaller parts find their colour"""
    x, y = v[:, 0], v[:, 1]
    if kind == 'dollhead':
        return np.stack([0.125 + x / 1.04 * 0.2, 0.9 + (y - 5.92) / 1.04 * 0.16], 1)
    if kind == 'dollhair':
        return np.stack([0.27 + np.clip((x + 0.66) / 1.32, 0, 1) * 0.2, 0.82 + np.clip((y - 5.3) / 1.42, 0, 1) * 0.16], 1)
    if kind == 'dollribbon':
        return np.stack([0.8 + 0 * x, 0.9 + 0 * x], 1)
    return np.stack([0.52 + np.clip((x + 0.5) / 1.0, 0, 1) * 0.21, 0.82 + np.clip((y - 4.1) / 0.86, 0, 1) * 0.16], 1)


def dressed(kind, v, t, n, s):
    """gives every point its place in a picture, u from 1 to 2 in the second; points on a border between two parts are doubled"""
    mid = v[t].mean(1)
    plain = {}
    if kind == 'doll':
        H = heart()
        near = (np.abs(v[:, 2]) - H.z(v[:, 0], v[:, 1]) > -0.045) | (H.fill(v[:, 0], v[:, 1]) < 0.035)
        group = np.where(near[t].sum(1) >= 2, np.where(mid[:, 2] >= 0, 0, 1), 2)
        up = np.clip(v[:, 1] / TALL, 0, 1) * PART
        uv = [np.stack([unroll(v[:, 0], v[:, 2], k > 0) + k, up], 1) for k in (0, 1)]
        plain[2] = (0.93, 0.9)  # inside she is plain
    else:
        uv = [spots(kind, v)] * 2
        group = np.zeros(len(t), int)
        if kind == 'dancer':
            hem = 4.9 + 0.03 * np.cos(np.arctan2(mid[:, 0], mid[:, 2]) * 12)  # as in dancer()
            group = np.where((mid[:, 1] < hem + 0.006) & (np.abs(mid[:, 0]) < 0.46), 0, 1)
            plain[1] = (0.02, 0.83)
    V, N, S, UV, T, off = [], [], [], [], [], 0
    for g in np.unique(group):
        k = np.unique(t[group == g])
        new = np.full(len(v), -1)
        new[k] = off + np.arange(len(k))
        q = np.tile(plain[g], (len(k), 1)) if g in plain else uv[g][k]
        V.append(v[k]), N.append(n[k]), S.append(s[k]), UV.append(q), T.append(new[t[group == g]])
        off += len(k)
    return tuple(np.concatenate(a) for a in (V, T, N, S, UV))


INK = {
    'white': (246, 243, 237),
    'red': (204, 38, 44),
    'orange': (233, 108, 40),
    'yellow': (247, 197, 50),
    'blue': (38, 78, 164),
    'sky': (92, 164, 214),
    'green': (32, 116, 62),
    'lime': (124, 180, 70),
    'pink': (214, 58, 120),
    'rose': (240, 150, 170),
    'violet': (112, 66, 154),
    'brown': (120, 66, 40),
}


class Brush:
    """draws in a square of 1.5 x 1.5 about the middle, y upwards"""

    N = 420

    def __init__(self):
        import cairocffi as cairo

        self.sf = cairo.ImageSurface(cairo.FORMAT_ARGB32, self.N, self.N)
        self.c = cairo.Context(self.sf)
        self.c.scale(self.N / 1.5, -self.N / 1.5), self.c.translate(0.75, -0.75)
        self.c.set_line_join(cairo.LINE_JOIN_ROUND), self.c.set_line_cap(cairo.LINE_CAP_ROUND)

    def ink(self, name):
        self.c.set_source_rgb(*(k / 255 for k in INK[name]))

    def shape(self, pts, col, size=1.0, a=0.0, at=(0, 0)):
        ca, sa = math.cos(a) * size, math.sin(a) * size
        for k, (x, y) in enumerate(pts):
            (self.c.line_to if k else self.c.move_to)(at[0] + x * ca - y * sa, at[1] + x * sa + y * ca)
        self.c.close_path(), self.ink(col), self.c.fill()

    def line(self, pts, col, wide):
        for k, (x, y) in enumerate(pts):
            (self.c.line_to if k else self.c.move_to)(x, y)
        self.ink(col), self.c.set_line_width(wide), self.c.stroke()

    def dot(self, x, y, r, col):
        self.c.arc(x, y, r, 0, 7), self.ink(col), self.c.fill()

    def done(self):
        self.sf.flush()
        return np.frombuffer(self.sf.get_data(), 'u1').reshape(self.N, self.N, 4).copy()


def oval(wide, high, n=14):
    """a petal: round at its end, pointed at its foot"""
    t = np.linspace(0, 1, n)
    r = np.sin(np.pi * t**1.35) ** 0.8 * wide / 2
    return [*zip(r, t * high), *zip(-r[::-1], t[::-1] * high)]


def turned(p, a, at=(0, 0)):
    return at[0] + p[0] * math.cos(a) - p[1] * math.sin(a), at[1] + p[0] * math.sin(a) + p[1] * math.cos(a)


def draw_heart(b, g):
    k = [
        ('red', 'white', 'red', 'yellow'),
        ('blue', 'white', 'pink', 'white'),
        ('green', 'yellow', 'red', 'white'),
        ('violet', 'yellow', 'orange', 'red'),
        ('pink', 'white', 'red', 'yellow'),
        ('orange', 'white', 'blue', 'yellow'),
    ]
    k = k[g.randint(len(k))]
    h = heart_line(1.0, 90)
    b.shape(h, k[0]), b.shape(h, k[1], 0.8), b.shape(h, k[2], 0.68)
    kind = g.randint(3)
    if kind == 0:
        b.shape(h, k[3], 0.4), b.shape(h, k[0], 0.24)
    elif kind == 1:
        for i in range(6):
            b.shape(oval(0.1, 0.19), k[3], 1, i * math.pi / 3, (0, 0.04))
        b.dot(0, 0.04, 0.045, k[0])
    else:
        for q in heart_line(0.44, 14):
            b.dot(q[0], q[1], 0.02, k[3])
        b.shape(h, k[3], 0.2)
    for i, q in enumerate(heart_line(1.14, 34)):
        b.dot(q[0], q[1], 0.021, k[0] if i % 2 else k[2])


def draw_flower(b, g):
    k = [('pink', 'rose', 'yellow'), ('red', 'orange', 'yellow'), ('orange', 'yellow', 'red'), ('blue', 'sky', 'yellow'), ('violet', 'rose', 'yellow'), ('yellow', 'orange', 'red')]
    k = k[g.randint(len(k))]
    n = int(g.choice([6, 8, 8, 10]))
    for i in range(n):
        a = i * 2 * math.pi / n
        b.shape(oval(2.35 / n + 0.03, 0.5), k[0], 1, a)
    for i in range(n):
        b.shape(oval(1.2 / n, 0.34), k[1], 1, i * 2 * math.pi / n)
    b.dot(0, 0, 0.125, k[2]), b.dot(0, 0, 0.055, k[0])
    if g.rand() < 0.5:
        for i in range(n):
            x, y = turned((0, 0.55), (i + 0.5) * 2 * math.pi / n)
            b.dot(x * 0.86, y * 0.86, 0.026, 'green')


def draw_clover(b, g):
    h = heart_line(1.0, 50) + [0, 0.52]
    b.line([(0, 0), (0.05, -0.3), (0.18, -0.58)], 'green', 0.045)
    for i in range(4):
        a = math.pi / 4 + i * math.pi / 2
        b.shape(h, 'green', 0.46, a), b.shape(h * [0.62, 0.62] + [0, 0.2], 'lime', 0.46, a)
    b.dot(0, 0, 0.05, 'yellow')


def draw_bird(b, g):
    k = [('blue', 'sky', 'red'), ('red', 'orange', 'pink'), ('green', 'lime', 'red'), ('sky', 'blue', 'red')][g.randint(4)]
    body = smooth_line(
        [
            (-0.6, 0.2),
            (-0.36, 0.06),
            (-0.12, 0.05),
            (0.08, 0.13),
            (0.16, 0.27),
            (0.28, 0.33),
            (0.4, 0.26),
            (0.39, 0.12),
            (0.3, -0.06),
            (0.1, -0.2),
            (-0.16, -0.18),
            (-0.36, -0.08),
            (-0.62, -0.12),
            (-0.5, 0.04),
        ],
        6,
    )
    b.shape(body, k[0])
    b.shape([(0.39, 0.23), (0.52, 0.19), (0.39, 0.15)], 'yellow')
    for i, a in enumerate((0.9, 0.62, 0.34)):
        b.shape(oval(0.17, 0.56 - 0.07 * i), k[1] if i % 2 == 0 else 'white', 1, a, (0.08 - 0.05 * i, 0.02))
    b.dot(0.29, 0.22, 0.032, 'white'), b.dot(0.295, 0.22, 0.015, 'blue')
    b.shape(heart_line(0.2, 40), k[2], 1, 0.0, (0.6, 0.14))
    for x in (-0.2, -0.08, 0.04, 0.16):
        b.dot(x, -0.09 + 0.12 * x * x, 0.02, 'yellow')


def draw_vine(b, g):
    p = smooth_line([(-0.05, -0.72), (0.1, -0.42), (-0.1, -0.12), (0.08, 0.18), (-0.04, 0.44)], 10)
    b.line(p, 'green', 0.032)
    for i in range(4, len(p) - 3, 5):
        d = 1 if (i // 5) % 2 else -1
        b.shape(oval(0.13, 0.27), 'green' if d > 0 else 'lime', 1, -d * 1.05, p[i])
        x, y = p[i + 2]
        b.line([(x, y), (x - d * 0.13, y + 0.05)], 'green', 0.016), b.dot(x - d * 0.15, y + 0.06, 0.042, 'red' if d > 0 else 'orange')
    k = ['red', 'pink', 'violet', 'blue'][g.randint(4)]
    for a in (-0.95, -0.48, 0, 0.48, 0.95):
        b.shape(oval(0.15, 0.27), k, 1, a, p[-1])
    b.dot(p[-1][0], p[-1][1] + 0.05, 0.055, 'yellow')


def draw_key(b, g):
    k = ['blue', 'violet', 'green', 'brown'][g.randint(4)]
    b.shape(heart_line(0.5, 50), k, 1, 0, (0, 0.4)), b.shape(heart_line(0.3, 50), 'white', 1, 0, (0, 0.42))
    b.line([(0, 0.2), (0, -0.62)], k, 0.075), b.line([(-0.09, 0.14), (0.09, 0.14)], k, 0.05)
    for y in (-0.36, -0.52):
        b.line([(0, y), (0.17, y)], k, 0.075)
    b.shape(heart_line(0.16, 40), 'red', 1, 0, (0, 0.42))


def draw_pot(b, g):
    b.shape([(-0.2, -0.32), (0.2, -0.32), (0.14, -0.66), (-0.14, -0.66)], 'orange'), b.line([(-0.23, -0.3), (0.23, -0.3)], 'brown', 0.06)
    b.shape(heart_line(0.15, 40), 'white', 1, 0, (0, -0.48))
    for x, y, k in ((-0.36, 0.2, 'pink'), (0.36, 0.2, 'blue'), (0, 0.4, 'red')):
        b.line(smooth_line([(0, -0.28), (x * 0.45, -0.05), (x, y)], 8), 'green', 0.03)
        for i in range(8):
            b.shape(oval(0.12, 0.21), k, 1, i * math.pi / 4, (x, y))
        b.dot(x, y, 0.055, 'yellow')
    for x, a in ((-0.09, 1.0), (0.09, -1.0), (-0.2, 0.9), (0.2, -0.9)):
        b.shape(oval(0.11, 0.24), 'lime' if abs(x) > 0.1 else 'green', 1, a, (x, -0.16 + abs(x) * 0.6))


def draw_star(b, g):
    k = [('red', 'yellow'), ('blue', 'orange'), ('green', 'pink'), ('pink', 'blue')][g.randint(4)]
    for i in range(8):
        b.shape(oval(0.17, 0.5), k[i % 2], 1, i * math.pi / 4)
    b.dot(0, 0, 0.07, 'white')


# what is painted, how large it is (metres), its radius as a share of that, how often it comes
MOTIFS = [
    (draw_heart, 0.56, 0.62, 6),
    (draw_flower, 0.6, 0.54, 7),
    (draw_vine, 0.78, 0.74, 4),
    (draw_bird, 0.62, 0.68, 2),
    (draw_clover, 0.5, 0.6, 2),
    (draw_key, 0.58, 0.66, 1),
    (draw_pot, 0.74, 0.68, 1),
    (draw_star, 0.42, 0.52, 2),
]


def paint_doll(path):
    """flowers, hearts, birds and tendrils in the manner of the lovers' handkerchiefs, all of our own drawing, laid on her
    skin without stretching them"""
    import cairocffi as cairo
    import cv2

    N, H = 2048, heart()
    n = N // 4
    rows = int(N * PART)
    # where on the skin every fourth dot of the pictures lies: the outermost point in its direction from the axis
    a = np.linspace(-np.pi, np.pi, 4001)
    ys = np.maximum((1 - (np.arange(n) + 0.5) / n) / PART * TALL, 0)[None, :, None].repeat(2, 0)[:, n - rows // 4 :]
    P = []
    for back in (0, 1):
        q = a + np.pi * back
        u = 0.5 + (np.interp(a, a, unroll(np.sin(a) * 2.35, np.cos(a) * 1.24)) - 0.5)
        at = np.interp((np.arange(n) + 0.5) / n, u[1:-1], a[1:-1]) if not back else None
        if back:
            at = np.interp((np.arange(n) + 0.5) / n, unroll(np.sin(q) * 2.35, np.cos(q) * 1.24, True)[1:-1], q[1:-1])
        X, Z = 2.35 * np.sin(at)[None], 1.24 * np.cos(at)[None]
        y = ys[back]
        best = np.zeros((len(y), n))
        for r in np.linspace(0, 1.15, 231):  # the last one that is inside
            inside = H.fill(X * r, y) > (Z * r / H.thick) ** 2
            best = np.where(inside, r + 0.0025, best)
        best[best == 0] = 40
        P.append(np.stack([X * best, np.broadcast_to(y, best.shape), Z * best], -1).astype('f4'))
    normal = lambda p: unit_([-(H.fill(p[0] + 0.03, p[1]) - H.fill(p[0] - 0.03, p[1])) / 0.06, -(H.fill(p[0], p[1] + 0.03) - H.fill(p[0], p[1] - 0.03)) / 0.06, 2 * p[2] / H.thick**2])
    unit_ = lambda v: np.asarray(v, float) / np.linalg.norm(v)
    big = [cv2.resize(p, (N, rows), interpolation=cv2.INTER_LINEAR) for p in P]
    im = [np.full((N, N, 3), INK['white'][::-1], 'u1') for _ in P]

    def stamp(pic, p, size, tilt):
        """lays a drawing on the skin about the point p"""
        o = normal(p)
        up = unit_(np.array([0, 1.0, 0]) - o * o[1])
        side = np.cross(up, o)
        for k in (0, 1):
            q = big[k] - np.float32(p)
            far = np.sqrt((q * q).sum(-1))
            j, i = np.nonzero(far < 0.8 * size * 1.42)
            if not len(j):
                continue
            j0, j1, i0, i1 = j.min(), j.max() + 1, i.min(), i.max() + 1
            q, far = q[j0:j1, i0:i1], far[j0:j1, i0:i1]
            x, y = q @ np.float32(side), q @ np.float32(up)
            s = far / np.maximum(np.hypot(x, y), 1e-6)
            x, y = x * s / size, y * s / size
            x, y = x * math.cos(tilt) + y * math.sin(tilt), y * math.cos(tilt) - x * math.sin(tilt)
            hide = (q @ np.float32(o)) < -0.55 * size - 0.1
            x[hide] = 9
            m = cv2.remap(pic, np.float32((x + 0.75) / 1.5 * len(pic) - 0.5), np.float32((0.75 - y) / 1.5 * len(pic) - 0.5), cv2.INTER_LINEAR, borderValue=(0, 0, 0, 0)).astype('f4')
            part = im[k][N - rows + j0 : N - rows + j1, i0:i1]
            part[:] = np.clip(part * (1 - m[..., 3:] / 255) + m[..., :3] + 0.5, 0, 255).astype('u1')

    g = np.random.RandomState(23)
    # clear of the openings, of the places where the tubes come out and of the end where the small slide does
    keep = [((-1.02, 2.47, 1.1), 0.5), ((1.86, 3.45, -0.75), 0.5), ((-1.3, 0.78, 0.0), 0.5)]
    keep = [(np.array(p), r) for p, r in keep]
    lines = {k: heart_line(s, 40) + [x, y] for k, (x, y, s, _) in OPENINGS.items()}
    todo = [m for m in MOTIFS for _ in range(m[3])]
    first = [MOTIFS[k] for k in (6, 3, 2, 0, 1, 3, 2, 5, 0, 1, 2, 3, 6, 0, 1, 2, 3, 5, 0, 2)]  # one of every kind before the small ones
    count = 0
    for size in (1.2, 1.0, 0.82, 0.66, 0.5, 0.36):
        for _ in range(2600):
            k = g.randint(2)
            p = P[k][g.randint(P[k].shape[0]), g.randint(n)].astype(float)
            if not 0.2 < p[1] < 4.5 or H.fill(p[0], p[1]) < 0.012 or np.hypot(p[0], p[2]) < 0.25:
                continue
            draw, wide, round_, _n = first[0] if first else todo[g.randint(len(todo))]
            s = wide * size * g.uniform(0.9, 1.1)
            r = s * round_
            if p[1] < r * 0.8 or any(np.linalg.norm(p - q) < 0.93 * (r + w) for q, w in keep):
                continue
            if any(
                (p[2] > 0) == (OPENINGS[i][3] > 0) and np.hypot(*(l - p[:2]).T).min() < 0.16 + r * 0.92 or (p[2] > 0) == (OPENINGS[i][3] > 0) and np.hypot(*(p[:2] - l.mean(0))) < 0.3
                for i, l in lines.items()
            ):
                continue
            keep.append((p, r))
            first = first[1:]
            b = Brush()
            draw(b, g)
            pic = b.done()
            if g.rand() < 0.5:
                pic = pic[:, ::-1].copy()
            stamp(pic, p, s, g.uniform(-0.35, 0.35) if draw not in (draw_flower, draw_star) else g.uniform(0, 6))
            count += 1
    for _ in range(5000):  # what is left between them is strewn with dots and tiny hearts
        k = g.randint(2)
        p = P[k][g.randint(P[k].shape[0]), g.randint(n)].astype(float)
        r = g.uniform(0.035, 0.07)
        if (
            not 0.1 < p[1] < 4.55
            or any(np.linalg.norm(p - q) < 1.0 * (w + r) + 0.02 for q, w in keep)
            or any((p[2] > 0) == (OPENINGS[i][3] > 0) and np.hypot(*(l - p[:2]).T).min() < 0.2 for i, l in lines.items())
        ):
            continue
        if any((p[2] > 0) == (OPENINGS[i][3] > 0) and np.hypot(*(p[:2] - l.mean(0))) < 0.35 for i, l in lines.items()):
            continue
        keep.append((p, r * 2.2))
        b = Brush()
        k = ['red', 'blue', 'green', 'orange', 'pink', 'yellow', 'violet'][g.randint(7)]
        b.shape(heart_line(1.0, 40), k) if g.rand() < 0.4 else b.dot(0, 0, 0.4, k)
        stamp(b.done(), p, r * 2, g.uniform(-0.5, 0.5))
    print('  %d drawings on the doll' % count)
    # the frames of the openings
    for key, (x, y, s, side) in OPENINGS.items():
        col = {'front': 'orange', 'back': 'red', 'door': 'yellow', 'blue': 'blue'}[key]
        k = 0 if side > 0 else 1
        p = big[k]
        near = (np.abs(p[..., 0] - x) < s) & (np.abs(p[..., 1] - y) < s)
        j, i = np.nonzero(near)
        j0, j1, i0, i1 = j.min(), j.max() + 1, i.min(), i.max() + 1
        q = p[j0:j1:2, i0:i1:2]
        d = heart2(q[..., 0] - x, q[..., 1] - y, s)
        e = np.arctan2(q[..., 0] - x, q[..., 1] - y)
        d, wave = [cv2.resize(np.float32(v), (i1 - i0, j1 - j0)) for v in (d, 0.022 * np.cos(e * 26))]
        part = im[k][N - rows + j0 : N - rows + j1, i0:i1]
        for lim, c in ((d < 0.135 + wave, 'white'), (d < 0.112 + wave, col), (np.abs(d - 0.045) < 0.012, 'white'), (d < 0.0, col)):
            shade_ = np.array(INK[c][::-1]) * (0.72 if c == col and lim is not None and d[lim].size and d[lim].max() <= 0 else 1)
            part[lim] = shade_
    # the strip above
    top = N - rows
    sf = cairo.ImageSurface(cairo.FORMAT_RGB24, N, top)
    c = cairo.Context(sf)
    c.set_line_cap(cairo.LINE_CAP_ROUND)
    ink = lambda q: c.set_source_rgb(*(k / 255 for k in q))
    ink(INK['white']), c.paint()
    for x0, x1, col in ((0, 0.25, (238, 200, 166)), (0.25, 0.5, (34, 34, 48)), (0.5, 0.75, (232, 122, 150)), (0.75, 0.86, INK['red']), (0.86, 1, (104, 99, 93))):
        c.rectangle(x0 * N, 0, (x1 - x0) * N, top), ink(col), c.fill()
    for k in range(60):  # combed hair
        x = (0.25 + 0.25 * k / 60) * N
        c.move_to(x, 0), c.curve_to(x + 14, top * 0.3, x - 14, top * 0.6, x + 6, top)
        ink((58, 58, 78) if k % 3 == 0 else (22, 22, 32)), c.set_line_width(2.4), c.stroke()
    for j in range(13):  # rings on the cloth
        for i in range(16):
            x, y = (0.5 + 0.25 * (i + 0.5 + 0.5 * (j % 2)) / 16.5) * N, (j + 0.5) / 13 * top
            for r, col in ((12, INK['white']), (7.5, INK['red'])):
                c.arc(x, y, r, 0, 7), ink(col), c.set_line_width(3), c.stroke()
    fx, fy = lambda x: (0.125 + x / 1.04 * 0.2) * N, lambda y: (1 - (0.9 + y / 1.04 * 0.16)) * N
    for e in (-1, 1):  # eyes that smile, lashes, cheeks
        c.move_to(fx(0.29 * e), fy(-0.01)), c.curve_to(fx(0.25 * e), fy(0.06), fx(0.15 * e), fy(0.06), fx(0.11 * e), fy(-0.01)), ink((70, 44, 40)), c.set_line_width(7), c.stroke()
        for k in range(3):
            t = 0.5 + 0.35 * k
            q = (0.2 + 0.09 * math.cos(t), -0.012 + 0.075 * math.sin(t))
            c.move_to(fx(q[0] * e), fy(q[1])), c.line_to(fx((q[0] + 0.035 * math.cos(t)) * e), fy(q[1] + 0.04 * math.sin(t))), c.set_line_width(4), c.stroke()
        p = cairo.RadialGradient(fx(0.28 * e), fy(-0.13), 0, fx(0.28 * e), fy(-0.13), 34)
        p.add_color_stop_rgba(0, 0.9, 0.42, 0.42, 0.62), p.add_color_stop_rgba(1, 0.9, 0.42, 0.42, 0)
        c.set_source(p), c.arc(fx(0.28 * e), fy(-0.13), 34, 0, 7), c.fill()
    q = heart_line(0.13, 60)
    for k, (x, y) in enumerate(q):
        (c.line_to if k else c.move_to)(fx(x), fy(y - 0.17))
    c.close_path(), ink((196, 44, 56)), c.fill()
    sf.flush()
    im[0][:top] = np.frombuffer(sf.get_data(), 'u1').reshape(top, sf.get_stride())[:, : N * 4].reshape(top, N, 4)[:, :, :3]
    for k, name in enumerate(('doll', 'dollback')):
        cv2.imwrite(path + name + '_c.jpg', cv2.resize(im[k], (N // 2, N // 2), interpolation=cv2.INTER_AREA), [cv2.IMWRITE_JPEG_QUALITY, 90])
        cv2.imwrite(path + name + '_h.jpg', np.full((16, 16), 128, 'u1'))


# ---------------------------------------------------------------- the file
def pack(name, F, d, faces):
    """name, box, then twice (for close by and for further off) places, normals, how open each point is, where it lies in
    the picture if there is one, and the triangles"""
    out = struct.pack('<16s', name.encode())
    lo, hi = None, None
    for n in (faces, max(faces // 12, 1600) if faces > 8000 else faces // 8):
        v, t, nn, s = thinned(F, d, n)
        uv = None
        if name.startswith('doll') or name == 'dancer':
            v, t, nn, s, uv = dressed(name, v, t, nn, s)
        if lo is None:
            lo, hi = v.min(0) - 1e-4, v.max(0) + 1e-4
            out += struct.pack('<6f', *lo, *(hi - lo))
        q = np.clip((v - lo) / (hi - lo) * 65535 + 0.5, 0, 65535).astype('<u2')
        out += struct.pack('<3I', len(v), len(t), uv is not None) + q.tobytes()
        out += np.clip(np.round(nn * 127), -127, 127).astype('i1').tobytes() + np.uint8(np.clip(s, 0, 1) * 255).tobytes()
        if uv is not None:
            out += np.clip(uv / 2 * 65535 + 0.5, 0, 65535).astype('<u2').tobytes()  # up to 2, for what crosses a seam
        out += t.astype('<u2').tobytes()
        print('  %s: %d points, %d triangles' % (name, len(v), len(t)))
    return out


if __name__ == '__main__':
    data = os.path.join(HERE, '..', 'data')
    parts = []
    for name, f in FIGURES.items():
        F, d, faces, *more = f()
        for part, F, d, faces in [('', F, d, faces)] + [('.' + p[0], *p[1:]) for p in (more[0] if more else [])]:
            if '--look' in sys.argv:
                picture(name + part, F, d)
            parts.append(pack(name + part, F, np.asarray(d, 'f4'), faces))
    with open(os.path.join(data, 'figures.bin'), 'wb') as o:
        o.write(b'VVF2' + struct.pack('<I', len(parts)) + b''.join(parts))
    print(os.path.getsize(os.path.join(data, 'figures.bin')), 'bytes')
    paint_doll(os.path.join(data, 'textures', ''))
