#!/usr/bin/env python3
"""Makes data/figures.bin, the figures of bronze and stone that stand in the town.

    git clone --depth 1 https://github.com/makehumancommunity/makehuman
    pip install numpy scipy scikit-image libigl fast-simplification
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
from scipy.ndimage import gaussian_filter, grey_closing, map_coordinates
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
    g = np.stack(np.gradient(gaussian_filter(d, 0.8), F.step), -1)
    q = ((v - F.lo) / F.step).T
    n = np.stack([map_coordinates(g[..., k], q, order=1, mode='nearest') for k in range(3)], 1)
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    return v, t, n, shade(F, d, v, n)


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
    front = grey_closing(front, (5, 5))
    near = np.maximum(np.abs(F.x - m[0]) - 0.045, np.abs(F.y - m[1] + 0.002) - 0.05)
    fill = np.maximum(np.maximum(F.z - front[:, :, None] + 0.001, b.at('head')[2] - 0.02 - F.z), near)
    d = np.minimum(base, fill)
    w = np.sqrt(((F.x - m[0]) / 0.034) ** 2 + ((F.y - m[1]) / 0.02) ** 2 + ((F.z - m[2]) / 0.05) ** 2)
    w = np.clip(1.6 - w, 0, 1)
    line = 0.004 * np.exp(-(((F.y - m[1] - 0.002) / 0.004) ** 2)) * (np.abs(F.x - m[0]) < 0.024)
    return d * (1 - w) + (gaussian_filter(d, 0.9) + line) * w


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
    head = np.where(Y > 1.44, man, 0.09)
    head = np.where(Y > h[1] - 0.06, hair(F, b, lips(F, b, head), 4), head)
    body = join(body, head, 0.004)
    hands = np.where((Y > 0.8) & (Y < 1.25) & (Z > 0.1), man, 0.09)
    body = join(body, hands, 0.003)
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
    return F, body, 15000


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
    return F, out, 16000


# ---------------------------------------------------------------- the file
def pack(name, F, d, faces):
    """name, box, then twice (for close by and for further off) places, normals, how open each point is, and the triangles"""
    out = struct.pack('<16s', name.encode())
    lo, hi = None, None
    for n in (faces, faces // 9):
        v, t, nn, s = thinned(F, d, n)
        if lo is None:
            lo, hi = v.min(0) - 1e-4, v.max(0) + 1e-4
            out += struct.pack('<6f', *lo, *(hi - lo))
        q = np.clip((v - lo) / (hi - lo) * 65535 + 0.5, 0, 65535).astype('<u2')
        out += struct.pack('<2I', len(v), len(t)) + q.tobytes()
        out += np.clip(np.round(nn * 127), -127, 127).astype('i1').tobytes() + np.uint8(np.clip(s, 0, 1) * 255).tobytes() + t.astype('<u2').tobytes()
        print('  %s: %d points, %d triangles' % (name, len(v), len(t)))
    return out


if __name__ == '__main__':
    path = os.path.join(HERE, '..', 'data', 'figures.bin')
    parts = []
    for name, f in FIGURES.items():
        F, d, faces = f()
        if '--look' in sys.argv:
            picture(name, F, d)
        parts.append(pack(name, F, np.asarray(d, 'f4'), faces))
    with open(path, 'wb') as o:
        o.write(b'VVF1' + struct.pack('<I', len(parts)) + b''.join(parts))
    print(os.path.getsize(path), 'bytes')
