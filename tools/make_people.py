#!/usr/bin/env python3
"""Makes data/people.bin, the people in the streets.

    git clone --depth 1 https://github.com/makehumancommunity/makehuman
    pip install numpy scipy fast-simplification
    python3 tools/make_people.py makehuman

The bodies are blends of the basic shapes that MakeHuman ships with, which are CC0. The clothes are cut out of the loose layer
that lies round its base body, the hair grows out of the scalp and the walk follows the usual curves of the hip, the knee and
the ankle. Every figure keeps a small skeleton of 23 bones, and its movements are stored as finished matrices; src/people.cpp
reads them."""

import json
import os
import struct
import sys

import fast_simplification as fs
import numpy as np
from scipy.spatial import cKDTree

D = os.path.join(sys.argv[1] if len(sys.argv) > 1 else 'makehuman', 'makehuman', 'data', '')
if not os.path.exists(D + '3dobjs/base.obj'):
    sys.exit('give the folder of MakeHuman, see the top of this file')


class Base:
    def __init__(s):
        V = []
        UV = []
        F = []
        FT = []
        G = []
        g = ''
        for l in open(D + '3dobjs/base.obj'):
            p = l.split()
            if not p:
                continue
            if p[0] == 'v':
                V.append([float(x) for x in p[1:4]])
            elif p[0] == 'vt':
                UV.append([float(x) for x in p[1:3]])
            elif p[0] == 'g':
                g = p[1]
            elif p[0] == 'f':
                a = [q.split('/') for q in p[1:]]
                F.append([int(q[0]) - 1 for q in a])
                FT.append([int(q[1]) - 1 if len(q) > 1 and q[1] else 0 for q in a])
                G.append(g)
        s.V = np.array(V)
        s.UV = np.array(UV)
        s.F = F
        s.FT = FT
        s.G = np.array(G)

    def faces(s, *names):
        return [f for f, g in zip(s.F, s.G) if g in names]


def target(name):
    out = {}
    for l in open(D + 'targets/macrodetails/' + name + '.target'):
        if l[0] == '#' or not l.strip():
            continue
        p = l.split()
        out[int(p[0])] = [float(x) for x in p[1:4]]
    return out


def shaped(base, mix):
    V = base.V.copy()
    for name, w in mix:
        t = target(name)
        if not t:
            continue
        i = np.fromiter(t.keys(), int)
        V[i] += w * np.array(list(t.values()))
    return V


def skeleton(V, base):
    j = json.load(open(D + 'rigs/default.mhskel'))
    pos = {k: V[np.array(v)].mean(0) for k, v in j['joints'].items()}
    B = {}
    for n, b in j['bones'].items():
        B[n] = (b['parent'], pos[b['head']], pos[b['tail']])
    return B


def weights():
    return json.load(open(D + 'rigs/default_weights.mhw'))['weights']


def normals(V, T):
    n = np.zeros_like(V)
    a = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]])
    for k in range(3):
        np.add.at(n, T[:, k], a)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)


def tris(F):
    T = []
    for f in F:
        for k in range(1, len(f) - 1):
            T.append((f[0], f[k], f[k + 1]))
    return np.array(T)


BONES = (
    ['pelvis', 'waist', 'chest', 'neck', 'head']
    + [x + s for s in 'LR' for x in ('clav', 'arm', 'fore', 'fore2', 'hand')]
    + [x + s for s in 'LR' for x in ('thigh', 'shin', 'foot', 'toe')]
)
BI = {b: i for i, b in enumerate(BONES)}
SKIN, HAIR, TOP, BOTTOM, SHOE, SOLE, EYE, IRIS, LIPS, BLACK, BAG = range(11)

base = Base()
W_ALL = weights()


def bone_of(n):
    s = n[-1] if n[-2:] in ('.L', '.R') else ''
    k = n[:-2] if s else n
    if k in ('root', 'pelvis'):
        return 'pelvis'
    if k in ('spine05', 'spine04', 'spine03'):
        return 'waist'
    if k in ('spine02', 'spine01', 'breast'):
        return 'chest'
    if k.startswith('neck'):
        return 'neck'
    if k in ('clavicle', 'shoulder01'):
        return 'clav' + s
    if k.startswith('upperarm'):
        return 'arm' + s
    if k == 'lowerarm01':
        return 'fore' + s
    if k == 'lowerarm02':
        return 'fore2' + s
    if k == 'wrist' or k.startswith('finger') or k.startswith('metacarpal'):
        return 'hand' + s
    if k.startswith('upperleg'):
        return 'thigh' + s
    if k.startswith('lowerleg'):
        return 'shin' + s
    if k == 'foot':
        return 'foot' + s
    if k.startswith('toe'):
        return 'toe' + s
    return 'head'


W = np.zeros((len(base.V), len(BONES)), 'f4')
for n, l in W_ALL.items():
    k = BI[bone_of(n)]
    for i, x in l:
        W[i, k] += x
W /= np.maximum(W.sum(1, keepdims=True), 1e-9)

T_BODY, T_TIGHTS, T_SKIRT = (tris(base.faces(g)) for g in ('body', 'helper-tights', 'helper-skirt'))
T_EYES = tris(base.faces('helper-l-eye', 'helper-r-eye'))


class Part:
    def __init__(s, V, T, w, region, shade=None):
        s.V, s.T, s.w, s.r = np.asarray(V, float), np.asarray(T, int), w, region
        s.shade = np.ones(len(s.V)) if shade is None else shade

    def pack(s):  # only the points in use
        u, i = np.unique(s.T, return_inverse=True)
        return Part(s.V[u], i.reshape(-1, 3), s.w[u], s.r, s.shade[u])

    def clip(s, f):
        """Keeps what lies where f >= 0, with a clean edge."""
        V, w, sh, T = list(s.V), list(s.w), list(s.shade), []
        made = {}

        def cut(a, b):
            k = (min(a, b), max(a, b))
            if k not in made:
                t = f[a] / (f[a] - f[b])
                made[k] = len(V)
                V.append(s.V[a] + (s.V[b] - s.V[a]) * t)
                w.append(s.w[a] + (s.w[b] - s.w[a]) * t)
                sh.append(s.shade[a] + (s.shade[b] - s.shade[a]) * t)
            return made[k]

        for t in s.T:
            p = f[t] >= 0
            n = p.sum()
            if n == 3:
                T.append(tuple(t))
            elif n:
                o = []
                for i in range(3):
                    a, b = t[i], t[(i + 1) % 3]
                    if p[i]:
                        o.append(a)
                    if p[i] != p[(i + 1) % 3]:
                        o.append(cut(a, b))
                for i in range(1, len(o) - 1):
                    T.append((o[0], o[i], o[i + 1]))
        return Part(np.array(V), np.array(T).reshape(-1, 3), np.array(w), s.r, np.array(sh)).pack()

    def split(s, near, times=2):
        """Four triangles for one wherever `near` holds at a corner."""
        for _ in range(times):
            m = near(s.V)
            V, w, sh, T = list(s.V), list(s.w), list(s.shade), []
            mid = {}
            hit = m[s.T].any(1)
            ed = lambda a, b: (min(a, b), max(a, b))
            for t in s.T[hit]:
                for i in range(3):
                    k = ed(t[i], t[(i + 1) % 3])
                    if k not in mid:
                        a, b = k
                        mid[k] = len(V)
                        V.append((s.V[a] + s.V[b]) / 2)
                        w.append((s.w[a] + s.w[b]) / 2)
                        sh.append((s.shade[a] + s.shade[b]) / 2)
            for t in s.T:
                e = [mid.get(ed(t[i], t[(i + 1) % 3])) for i in range(3)]
                n = sum(x is not None for x in e)
                if n == 3:
                    T += [(t[0], e[0], e[2]), (e[0], t[1], e[1]), (e[2], e[1], t[2]), (e[0], e[1], e[2])]
                elif n == 0:
                    T.append(tuple(t))
                else:  # the neighbours of the split ones stay without gaps
                    o = []
                    for i in range(3):
                        o.append(t[i])
                        if e[i] is not None:
                            o.append(e[i])
                    j = max(range(len(o)), key=lambda q: 0 if o[q] in t else 1)
                    o = o[j:] + o[:j]
                    for i in range(1, len(o) - 1):
                        T.append((o[0], o[i], o[i + 1]))
            s = Part(np.array(V), T, np.array(w), s.r, np.array(sh))
        return s

    def smooth(s, n, k=0.5, where=None):
        i = np.concatenate([s.T[:, [0, 1]], s.T[:, [1, 2]], s.T[:, [2, 0]]])
        i = np.concatenate([i, i[:, ::-1]])
        d = np.bincount(i[:, 0], minlength=len(s.V)).astype(float)
        e = s.T[:, [0, 1, 1, 2, 2, 0]].reshape(-1, 2)
        key = np.sort(e, 1)
        u, inv, c = np.unique(key, axis=0, return_inverse=True, return_counts=True)
        rim = np.zeros(len(s.V), bool)
        rim[u[c == 1].ravel()] = True
        a = np.where(rim, 0, k) if where is None else np.where(rim, 0, k) * where
        for _ in range(n):
            m = (
                np.stack([np.bincount(i[:, 0], s.V[i[:, 1], j], len(s.V)) for j in range(3)], 1)
                / np.maximum(d, 1)[:, None]
            )
            s.V = s.V + (m - s.V) * a[:, None]
        return s

    def lift(s, d):  # out along the surface
        s.V = s.V + normals(s.V, s.T) * np.broadcast_to(d, len(s.V))[:, None]
        return s


def merged(ps):
    o = 0
    V = []
    T = []
    w = []
    r = []
    sh = []
    for p in ps:
        V.append(p.V)
        T.append(p.T + o)
        w.append(p.w)
        r.append(np.full(len(p.V), p.r))
        sh.append(p.shade)
        o += len(p.V)
    return np.vstack(V), np.vstack(T), np.vstack(w), np.concatenate(r), np.concatenate(sh)


def ss(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def noise(p, f, seed=0):  # soft, about -1..1
    r = np.random.RandomState(seed)
    o = 0
    for _ in range(6):
        d = r.normal(size=3)
        d /= np.linalg.norm(d)
        o = o + np.sin(p @ d * f * r.uniform(0.6, 1.6) + r.uniform(0, 6.3))
    return o / 3


def rot(axis, a):
    x, y, z = axis / np.linalg.norm(axis)
    c, s = np.cos(a), np.sin(a)
    C = 1 - c
    return np.array(
        [
            [c + x * x * C, x * y * C - z * s, x * z * C + y * s],
            [y * x * C + z * s, c + y * y * C, y * z * C - x * s],
            [z * x * C - y * s, z * y * C + x * s, c + z * z * C],
        ]
    )


class Body:
    def __init__(s, name, mix, height, **o):
        s.name = name
        V = shaped(base, mix) / 10
        y0 = V[:13380, 1].min()
        h = V[:13380, 1].max() - y0
        V[:, 1] -= y0
        V *= height / h
        s.k = height / 1.75  # size against a man of 1.75 m
        s.height = height
        s.V = s.curl(V)
        sk = skeleton(s.V, base)
        g = lambda n: sk[n][1]
        s.sk = sk
        s.P = {
            'pelvis': g('root'),
            'waist': g('spine05'),
            'chest': g('spine02'),
            'neck': g('neck01'),
            'head': g('head'),
        }
        for x in 'LR':
            s.P.update(
                {
                    'clav' + x: g('clavicle.' + x),
                    'arm' + x: g('upperarm01.' + x),
                    'fore' + x: g('lowerarm01.' + x),
                    'fore2' + x: g('lowerarm02.' + x),
                    'hand' + x: g('wrist.' + x),
                    'thigh' + x: g('upperleg01.' + x),
                    'shin' + x: g('lowerleg01.' + x),
                    'foot' + x: g('foot.' + x),
                    'toe' + x: g('toe2-1.' + x),
                }
            )
        s.eye = (g('eye.L') + g('eye.R')) / 2
        s.top = s.V[:13380, 1].max()
        s.o = o

    def curl(s, V):
        """Relaxed hands: the fingers of the base body are stretched."""
        sk = skeleton(V, base)
        out = V.copy()
        for x in 'LR':
            wr = sk['wrist.' + x][1]
            m2, m5 = sk['finger2-1.' + x][1], sk['finger5-1.' + x][1]
            n = np.cross(m2 - wr, m5 - wr)
            n /= np.linalg.norm(n)
            if x == 'R':
                n = -n
            for f in range(1, 6):
                R = np.eye(3)
                t = np.zeros(3)
                for j in range(1, 4):
                    b = f'finger{f}-{j}.{x}'
                    h, e = sk[b][1], sk[b][2]
                    ax = np.cross(n, e - h)
                    a = np.radians([12, 14, 14][j - 1] if f == 1 else [20 + 3 * f, 30, 20][j - 1])
                    Rj = rot(ax, a)
                    hh = R @ h + t
                    R = rot(R @ ax, a) @ R
                    t = hh - R @ h
                    for i, w in W_ALL.get(b, []):
                        out[i] += w * (R @ V[i] + t - V[i])
        return out

    def part(s, T, region):
        return Part(s.V, T, W, region).pack()


def col(W, *n):
    return W[:, [BI[x] for x in n]].sum(1)


ARMS = [x + s for s in 'LR' for x in ('arm', 'fore', 'fore2', 'hand')]
LEG = lambda x: [b + x for b in ('thigh', 'shin', 'foot', 'toe')]
PHI = np.radians(np.arange(0, 360, 5.0))


def hull_r(P, c):
    """Radius of the convex hull of points round c, for every direction of PHI."""
    Q = P - c
    o = np.full(len(PHI), 0.0)
    if len(Q) < 3:
        return o
    from scipy.spatial import ConvexHull

    try:
        H = ConvexHull(Q)
    except Exception:
        return o
    d = np.stack([np.sin(PHI), np.cos(PHI)], 1)  # phi 0 = straight ahead (+z), 90 degrees = +x
    n, off = H.equations[:, :2], -H.equations[:, 2]
    t = np.where(d @ n.T > 1e-6, off / np.maximum(d @ n.T, 1e-6), 9)
    return np.maximum(t.min(1), 0)


def edges(T):
    return np.unique(np.sort(np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]), 1), axis=0)


def level(V, E, y):  # where the edges of a mesh pass a height, seen from above
    a, b = V[E[:, 0]], V[E[:, 1]]
    m = (a[:, 1] - y) * (b[:, 1] - y) <= 0
    a, b = a[m], b[m]
    t = (y - a[:, 1]) / np.where(np.abs(b[:, 1] - a[:, 1]) < 1e-9, 1, b[:, 1] - a[:, 1])
    return (a + (b - a) * np.clip(t, 0, 1)[:, None])[:, [0, 2]]


class Hang:
    """Cloth that lies on a body and falls from its widest places."""

    def __init__(s, body, centre, y1, y0, ease, slope, least=None, most=None):
        s.dy = 0.012
        s.y = np.arange(y1, y0 - s.dy, -s.dy)
        s.c = np.array([centre(y) for y in s.y])
        s.r = []
        before = None
        for k, y in enumerate(s.y):
            r = hull_r(level(*body, y), s.c[k])
            if before is not None and r.max() == 0:
                r = before - ease
            r = r + ease
            if least is not None:
                r = np.maximum(r, least(y))
            if before is not None:
                r = np.maximum(r, before - slope * s.dy)
            if most is not None:
                r = np.minimum(r, most(y))
            s.r.append(r)
            before = r
        s.r = np.array(s.r)
        k = np.ones(5) / 5  # softened round the body and downwards
        s.r = np.stack([np.convolve(np.concatenate([a[-2:], a, a[:2]]), k, 'valid') for a in s.r])
        p = np.vstack([s.r[:1]] * 2 + [s.r] + [s.r[-1:]] * 2)
        s.r = sum(p[i : len(p) - 4 + i] for i in range(5)) / 5

    def at(s, phi, y):
        u = np.clip((s.y[0] - y) / s.dy, 0, len(s.y) - 1.001)
        a = np.mod(phi, 2 * np.pi) / np.radians(5)
        i, j = u.astype(int), a.astype(int) % len(PHI)
        fu, fa = u - i, a - np.floor(a)
        j1 = (j + 1) % len(PHI)
        return (s.r[i, j] * (1 - fa) + s.r[i, j1] * fa) * (1 - fu) + (
            s.r[i + 1, j] * (1 - fa) + s.r[i + 1, j1] * fa
        ) * fu

    def centre(s, y):
        u = np.clip((s.y[0] - y) / s.dy, 0, len(s.y) - 1.001)
        i = u.astype(int)
        f = (u - i)[:, None]
        return s.c[i] * (1 - f) + s.c[i + 1] * f

    def push(s, V, much):
        c = s.centre(V[:, 1])
        q = V[:, [0, 2]] - c
        phi = np.arctan2(q[:, 0], q[:, 1])
        r = np.linalg.norm(q, axis=1)
        k = lerp(1, np.maximum(s.at(phi, V[:, 1]), r + 0.002) / np.maximum(r, 1e-4), much)
        o = V.copy()
        o[:, [0, 2]] = c + q * k[:, None]
        return o


def lerp(a, b, t):
    return a + (b - a) * t


class Dresser:
    def __init__(s, B):
        s.B, s.k = B, B.k
        V = B.V
        s.tv = np.unique(T_TIGHTS)
        w = W[s.tv]
        P = V[s.tv]
        s.torso = P[col(w, *ARMS) < 0.35]
        E = edges(T_TIGHTS)
        s.torso_e = (V, E[(col(W, *ARMS)[E] < 0.35).all(1)])
        s.P = B.P
        s.hip = B.P['thighL'][1]
        s.crotch = min(
            V[i, 1] for i in np.unique(T_BODY) if abs(V[i, 0]) < 0.012 and s.hip - 0.16 * s.k < V[i, 1] < s.hip + 0.1
        )
        ys = np.arange(0, B.height, 0.02)
        zc = []
        for y in ys:
            q = s.torso[np.abs(s.torso[:, 1] - y) < 0.02]
            zc.append((q[:, 2].min() + q[:, 2].max()) / 2 if len(q) else np.nan)
        zc = np.array(zc)
        ok = ~np.isnan(zc)
        s.zc = lambda y: np.array([0, np.interp(y, ys[ok], zc[ok])])

    def arm_t(s, V):  # 0 at the shoulder, 1 at the elbow, 2 at the wrist
        o = np.zeros(len(V))
        for x in 'LR':
            a, b, c = s.P['arm' + x], s.P['fore' + x], s.P['hand' + x]
            t1 = (V - a) @ (b - a) / ((b - a) @ (b - a))
            t2 = (V - b) @ (c - b) / ((c - b) @ (c - b))
            t = np.where(t2 > 0, 1 + t2, np.minimum(t1, 1))
            m = V[:, 0] * a[0] > 0
            o = np.where(m, t, o)
        return o

    def top(s, sleeve=0.62, hem=-0.02, ease=0.012, slope=0.14, neck=0.0, region=TOP, wide=0.012, v=0.0, over=0.016):
        """A shirt: length of the sleeves (1 = to the elbow, 2 = to the wrist), hem above the hip joint."""
        B, k = s.B, s.k
        p = B.part(T_TIGHTS, region)
        y0 = s.hip + hem * k
        a = col(p.w, *ARMS)
        t = s.arm_t(p.V)
        head = col(p.w, 'neck', 'head')
        yn = s.P['neck'][1] + neck * k
        # the neckline is lower in front
        q = p.V
        line = (
            yn
            + 0.012 * k
            - 0.055 * k * ss(-0.02, 0.09, q[:, 2] - s.P['neck'][2])
            - v * k * ss(0.07, 0.0, np.abs(q[:, 0])) * (q[:, 2] > 0)
            + 0.02 * k * ss(0.03, 0.1, np.abs(q[:, 0]))
        )
        f = np.minimum(
            np.minimum((q[:, 1] - y0) / 0.02, (line - q[:, 1]) / 0.02 + 9 * ss(0.1 * k, 0.14 * k, np.abs(q[:, 0]))),
            np.where(a > 0.5, (sleeve - t) * 8, 9),
        )
        p = p.clip(f)
        a = col(p.w, *ARMS)
        t = s.arm_t(p.V)
        H = Hang(s.torso_e, s.zc, s.P['armL'][1] - 0.02 * k, y0, ease * k, slope)
        n = normals(p.V, p.T)
        out = p.V + n * (ease * 0.75 * k + wide * k * ss(0, 1, t / max(sleeve, 0.3)) * ss(0.2, 0.8, a))[:, None]
        body = H.push(p.V, 1.0)
        q = body[:, [0, 2]] - np.array([s.zc(y) for y in body[:, 1]])
        q /= np.maximum(np.linalg.norm(q, axis=1), 1e-6)[:, None]
        body[:, [0, 2]] += q * (over * k * ss(s.hip + 0.16 * k, s.hip + 0.09 * k, body[:, 1]))[:, None]
        m = ss(0.5, 0.12, a) * ss(s.P['armL'][1] + 0.02 * k, s.P['armL'][1] - 0.07 * k, p.V[:, 1])
        p.V = lerp(out, body, m[:, None])
        return p

    def trousers(s, hem=0.045, ease=0.008, slope=0.2, least=0.062, region=BOTTOM, waist=0.115, bottom=None):
        B, k = s.B, s.k
        p = B.part(T_TIGHTS, region)
        p = p.clip(np.minimum(s.hip + waist * k - p.V[:, 1], p.V[:, 1] - hem * (k if hem > 0.1 else 1)) / 0.02)
        p.V = p.V + normals(p.V, p.T) * (ease * k)
        for x, sg in (('L', 1), ('R', -1)):
            h, kn, an = s.P['thigh' + x], s.P['shin' + x], s.P['foot' + x]
            E = edges(T_TIGHTS)
            leg = (B.V, E[((B.V[E][:, :, 0] * sg > 0) & (B.V[E][:, :, 1] < s.crotch + 0.03)).all(1)])

            def centre(y):
                q = (
                    lerp(h, kn, (h[1] - y) / (h[1] - kn[1]))
                    if y > kn[1]
                    else lerp(kn, an, (kn[1] - y) / (kn[1] - an[1]))
                )
                return np.array([q[0], q[2] - 0.012 * k * (y < kn[1])])

            H = Hang(
                leg,
                centre,
                s.crotch - 0.012,
                hem * (k if hem > 0.1 else 1) - 0.02,
                ease * k,
                slope,
                lambda y: least * k,
            )
            side = p.V[:, 0] * sg > 0
            m = ss(s.crotch - 0.0, s.crotch - 0.1 * k, p.V[:, 1]) * side
            p.V = lerp(p.V, H.push(p.V, 1.0), m[:, None])
        return p

    def skirt(s, hem, flare=0.16, ease=0.01, folds=0.35, region=BOTTOM, waist=0.115, n=64):
        """Hem as height above the ground."""
        k = s.k
        y1, y0 = s.hip + waist * k, hem
        H = Hang(s.torso_e, s.zc, y1, y0, ease * k, 0.02)
        rows = int((y1 - y0) / 0.035) + 1
        V = []
        w = []
        hipr = H.at(np.linspace(0, 2 * np.pi, n, False), np.full(n, s.hip - 0.03 * k))
        yh = s.hip - 0.05 * k
        for i in range(rows + 1):
            y = lerp(y1, y0, i / rows)
            phi = np.linspace(0, 2 * np.pi, n, False)
            r = H.at(phi, np.full(n, max(y, yh)))
            d = max(0, yh - y)
            r = (
                r
                + flare * d
                + folds * d * 0.07 * (np.cos(phi * 9 + 1.3 * np.sin(phi * 2)) + 0.4 * np.cos(phi * 14 + 1))
            )
            c = s.zc(max(y, s.hip - 0.1 * k))
            V.append(np.stack([c[0] + np.sin(phi) * r, np.full(n, y), c[1] + np.cos(phi) * r], 1))
            f = ss(s.hip + 0.03 * k, s.hip - 0.22 * k, y) * 0.97
            L = ss(-0.09 * k, 0.09 * k, np.sin(phi) * r)
            q = np.zeros((n, len(BONES)))
            q[:, BI['thighL']] = f * L
            q[:, BI['thighR']] = f * (1 - L)
            q[:, BI['pelvis']] = 1 - f
            w.append(q)
        T = []
        for i in range(rows):
            for j in range(n):
                a, b, c, d = i * n + j, i * n + (j + 1) % n, (i + 1) * n + (j + 1) % n, (i + 1) * n + j
                T += [(a, d, c), (a, c, b)]
        return Part(np.vstack(V), T, np.vstack(w), region)

    def shoes(s, high=0.1, thick=0.006):
        o = []
        for x, sg in (('L', 1), ('R', -1)):
            p = s.B.part(T_TIGHTS, SHOE)
            p = p.clip(
                np.minimum(
                    (high * s.k + 0.012 * ss(0.02, -0.06, p.V[:, 2] - s.P['foot' + x][2]) - p.V[:, 1]) / 0.02,
                    p.V[:, 0] * sg / 0.02,
                )
            )
            p.smooth(6, 0.5)
            p.lift(thick)
            q = p.V
            z0 = q[:, 2].min()
            q[:, 2] = z0 - 0.006 + (q[:, 2] - z0) * 1.05
            f = (q[:, 1] - 0.024) / 0.01
            sole = p.clip(-f)
            up = p.clip(f)
            sole.r = SOLE
            rim = sole.V[:, 1] > 0.0239
            n = normals(sole.V, sole.T)
            n[:, 1] = 0
            n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-6)
            sole.V = sole.V + n * 0.0035
            sole.V[:, 1] = np.where(rim, 0.026, np.where(sole.V[:, 1] > 0.014, 0.012, 0))
            o += [up, sole]
        return o

    # ---- head
    def around(s, V):
        e = s.B.eye
        c = np.array([0, e[1], s.P['head'][2] - 0.0 * s.k])
        H = s.B.top - e[1]
        q = V - c
        return q, H, np.arctan2(np.abs(q[:, 0]), q[:, 2]), q[:, 1] / H

    def scalp(s, V, front=0.74, temple=0.5, ear=0.36, back=-0.62):
        q, H, a, h = s.around(V)
        x = np.degrees(a)
        line = np.interp(
            x,
            [0, 25, 44, 58, 72, 82, 104, 122, 140, 180],
            [front, front + 0.02, front + 0.03, temple + 0.1, temple - 0.25, ear, ear, -0.25, back + 0.12, back],
        )
        return (h - line + 0.035 * noise(q, 150, 7)) * H

    def hair(s, thick=0.012, bumps=0.004, seed=1, grow=0.03, **line):
        p = s.B.part(T_BODY, HAIR)
        p = p.clip(np.where(col(p.w, 'head', 'neck') > 0.5, 1.0, -1.0)).pack()
        q, H, a, h = s.around(p.V)
        p = p.clip(np.minimum(h + 1.4, 1))
        f = s.scalp(p.V, **line)
        p = p.clip(f)
        f = s.scalp(p.V, **line)
        q, H, a, h = s.around(p.V)
        p.smooth(2, 0.4)
        d = thick * s.k * ss(-0.002, grow, f) * (0.75 + 0.5 * ss(0, 0.8, h)) + 0.001
        n = normals(p.V, p.T)
        p.V = p.V + n * (d + bumps * ss(0, 0.03, f) * noise(p.V * [1, 0.45, 1], 95, seed))[:, None]
        p.shade = 0.72 + 0.28 * ss(0, 0.03, f)
        return p

    def curtain(s, y_end, a0=62, volume=0.02, taper=0.0, seed=3, wave=0.006, n=40):
        """Hair that hangs: from the height of the eyes down over neck and shoulders."""
        k = s.k
        q, H, a, h = s.around(s.B.V[:13380])
        P = s.B.V
        body = edges(T_BODY)
        body = body[(col(W, *ARMS)[body] < 0.3).all(1)]
        e = s.B.eye[1]
        y1 = e + 0.35 * H
        c = lambda y: np.array([0, s.P['head'][2] - 0.015 * k])
        rows = int((y1 - y_end) / 0.018)
        phi = np.radians(np.linspace(a0, 360 - a0, n))
        V = []
        w = []
        sh = []
        before = None
        for i in range(rows + 1):
            y = y1 - i * (y1 - y_end) / rows
            Q = level(P, body, y)
            Q = Q[np.linalg.norm(Q - c(y), axis=1) < 0.24 * k]
            r0 = np.interp(
                phi, np.append(PHI, 2 * np.pi), np.append(hull_r(Q, c(y)), hull_r(Q, c(y))[0])
            ) + volume * k * (1 - taper * i / rows)
            r = r0 if before is None else np.maximum(r0, before - 0.02 * k)
            before = r
            t = i / rows
            r = r - 0.022 * k * ss(5, 0, i) + 0.02 * k * ss(s.P['neck'][1] + 0.03 * k, s.P['neck'][1] - 0.04 * k, y)
            rr = r + wave * k * np.sin(phi * 23 + np.sin(phi * 5) * 2 + t * 2) * ss(0, 0.4, t)
            V.append(
                np.stack([np.sin(phi) * rr, np.full(n, y + 0.01 * np.sin(phi * 31) * t), c(y)[1] + np.cos(phi) * rr], 1)
            )
            m = ss(s.P['neck'][1] + 0.05 * k, s.P['neck'][1] - 0.05 * k, y)
            q2 = np.zeros((n, len(BONES)))
            q2[:, BI['head']] = 1 - m
            q2[:, BI['chest']] = m
            w.append(q2)
            sh.append(np.full(n, 1.0) * (0.8 + 0.2 * np.sin(phi * 23)))
        T = []
        for i in range(rows):
            for j in range(n - 1):
                a_, b_, c_, d_ = i * n + j, i * n + j + 1, (i + 1) * n + j + 1, (i + 1) * n + j
                T += [(a_, d_, c_), (a_, c_, b_)]
        return Part(np.vstack(V), T, np.vstack(w), HAIR, np.concatenate(sh))

    def blob(s, c, r, bone, region, n=10):
        u, v = np.meshgrid(np.linspace(0, 2 * np.pi, 2 * n + 1), np.linspace(-np.pi / 2, np.pi / 2, n + 1))
        u, v = u.ravel(), v.ravel()
        V = np.asarray(c) + np.stack([np.cos(v) * np.cos(u), np.sin(v), np.cos(v) * np.sin(u)], 1) * r
        m = 2 * n + 1
        T = []
        for j in range(n):
            for i in range(2 * n):
                a = j * m + i
                T += [(a, a + m, a + m + 1), (a, a + m + 1, a + 1)]
        w = np.zeros((len(V), len(BONES)))
        w[:, BI[bone]] = 1
        return Part(V, T, w, region)

    def tube(s, pts, rad, bones, region, n=10):
        pts = np.array(pts, float)
        V = []
        w = []
        side = np.array([1.0, 0, 0])
        for i, p in enumerate(pts):
            d = pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]
            d /= np.linalg.norm(d)
            a = side - d * (side @ d)
            a /= np.linalg.norm(a)
            b = np.cross(d, a)
            u = np.linspace(0, 2 * np.pi, n, False)
            V.append(p + (np.outer(np.cos(u), a) + np.outer(np.sin(u), b)) * rad[i])
            q = np.zeros((n, len(BONES)))
            for bn, x in bones[i].items():
                q[:, BI[bn]] = x
            w.append(q)
        T = []
        for i in range(len(pts) - 1):
            for j in range(n):
                a, b = i * n + j, i * n + (j + 1) % n
                T += [(a, b, b + n), (a, b + n, a + n)]
        return Part(np.vstack(V), T, np.vstack(w), region)

    def face(s, brow=1.0):
        """Skin of head and neck, eyes, lips, brows."""
        B, k = s.B, s.k
        p = B.part(T_BODY, SKIN)
        e = B.eye
        m = B.V[np.unique(np.concatenate([np.array(f) for f in base.faces('joint-mouth')]))].mean(0)
        H = B.top - e[1]
        s.mouth = e[1] - 0.62 * H

        def lips(V):
            return 0.072 * H - np.sqrt(((V[:, 0]) / 2.9) ** 2 + ((V[:, 1] - s.mouth) * (1.05)) ** 2)

        p = p.split(
            lambda V: (np.abs(V[:, 0]) < 0.034 * k) & (np.abs(V[:, 1] - s.mouth) < 0.015 * k) & (V[:, 2] > e[2]), 1
        )
        f = np.where(p.V[:, 2] > e[2] - 0.01, lips(p.V), -1.0)
        L = p.clip(f)
        L.r = LIPS
        L.lift(0.0005)
        o = [p, L]

        def brows(V):
            x = np.abs(V[:, 0]) / H
            y = e[1] + (0.185 + 0.035 * np.sin(np.clip((x - 0.1) / 0.37, 0, 1) * 2.4)) * H
            return np.minimum(
                ((0.03 * brow - 0.014 * ss(0.3, 0.48, x)) * H - np.abs(V[:, 1] - y)),
                np.minimum(x - 0.1, 0.47 - x) * H * 0.5,
            )

        q = B.part(T_BODY, HAIR).split(lambda V: (brows(V) > -0.012) & (V[:, 2] > e[2] - 0.03), 2)
        f = np.where(q.V[:, 2] > e[2] - 0.03, brows(q.V), -1.0)
        q = q.clip(f)
        q.lift(0.0012)
        q.shade[:] = 0.8
        E = B.part(T_EYES, EYE)
        c = np.where(E.V[:, 0:1] > 0, [[abs(e[0]) or 1, 0, 0]], 0)
        eL, eR = B.sk['eye.L'][1], B.sk['eye.R'][1]
        d = E.V - np.where(E.V[:, :1] > 0, eL, eR)
        R = np.linalg.norm(d, axis=1)
        cz = d[:, 2] / R
        I = E.clip(cz - 0.87)
        I.r = IRIS
        E = E.clip(0.87 - cz)
        return o + [q, E, I]


# ---- movement: angles of a walking person over one cycle (left heel strikes at 0), after the usual gait curves, degrees
CYCLE = np.arange(0, 101, 10)
HIP = [22, 17, 8, -2, -12, -19, -14, 5, 19, 25, 22]  # thigh against the vertical
KNEE = [4, 16, 14, 8, 5, 12, 37, 63, 48, 15, 4]
ANKLE = [0, -5, 2, 7, 10, 7, -14, -1, 6, 5, 0]  # up is positive
TOES = [0, 0, 0, 0, 4, 22, 26, 4, 0, 0, 0]


def curve(c, t):  # smooth and closed
    from scipy.interpolate import CubicSpline

    c = np.array(c, float)
    c[-1] = c[0]
    return float(CubicSpline(CYCLE / 100, c, bc_type='periodic')(t % 1))


def unit(v):
    return v / np.linalg.norm(v)


def frame(d, side):  # columns: direction, side made square to it, the third
    d = unit(d)
    a = unit(side - d * (side @ d))
    return np.stack([d, a, np.cross(d, a)], 1)


def turn(d0, s0, d1, s1):
    return frame(d1, s1) @ frame(d0, s0).T


def rx(a):
    return rot(np.array([1.0, 0, 0]), a)


def ry(a):
    return rot(np.array([0, 1.0, 0]), a)


def rz(a):
    return rot(np.array([0, 0, 1.0]), a)


PARENT = {'waist': 'pelvis', 'chest': 'waist', 'neck': 'chest', 'head': 'neck'}
for x in 'LR':
    PARENT.update(
        {
            'clav' + x: 'chest',
            'arm' + x: 'clav' + x,
            'fore' + x: 'arm' + x,
            'fore2' + x: 'fore' + x,
            'hand' + x: 'fore2' + x,
            'thigh' + x: 'pelvis',
            'shin' + x: 'thigh' + x,
            'foot' + x: 'shin' + x,
            'toe' + x: 'foot' + x,
        }
    )


class Mover:
    def __init__(s, B, floor=None):
        s.B = B
        s.P = B.P

    def place(s, R, root):
        """Turns bones given as rotations in space into matrices that move the resting figure."""
        J = {'pelvis': s.P['pelvis'] + root}
        for b in BONES[1:]:
            p = PARENT[b]
            J[b] = J[p] + R[p] @ (s.P[b] - s.P[p])
        return np.stack([np.hstack([R[b], (J[b] - R[b] @ s.P[b])[:, None]]) for b in BONES]), J

    def pose(
        s,
        thigh,
        knee,
        ankle,
        toe,
        arm,
        elbow,
        lean=0,
        yaw=0,
        roll=0,
        spread=2.0,
        twist=0,
        nod=0,
        look=0,
        out=6.0,
        arm_out=9.0,
        inward=12.0,
        forearm_in=0.0,
        hand=25.0,
    ):
        """Angles in degrees; pairs are left, right. Forward is +z, left is +x."""
        P = s.P
        D = np.radians
        R = {}
        R['pelvis'] = ry(D(yaw)) @ rz(D(roll)) @ rx(D(lean * 0.3))
        R['waist'] = ry(D(yaw + (twist - yaw) * 0.5)) @ rz(D(roll * 0.3)) @ rx(D(lean * 0.7))
        R['chest'] = ry(D(twist)) @ rx(D(lean))
        R['neck'] = ry(D(twist * 0.5 + look * 0.5)) @ rx(D(lean * 0.6 + nod * 0.5))
        R['head'] = ry(D(look)) @ rx(D(nod + lean * 0.15))
        for i, (x, sg) in enumerate((('L', 1.0), ('R', -1.0))):
            X = np.array([1.0, 0, 0])
            a = D(thigh[i])
            d = np.array([sg * np.sin(D(spread)), -np.cos(a), np.sin(a)])
            fwd = ry(D(yaw * 0.6 + sg * out))
            d1 = P['shin' + x] - P['thigh' + x]
            R['thigh' + x] = turn(d1, X, fwd @ d, fwd @ X)
            b = a - D(knee[i])
            e = np.array([sg * np.sin(D(spread)) * 0.5, -np.cos(b), np.sin(b)])
            d2 = P['foot' + x] - P['shin' + x]
            R['shin' + x] = turn(d2, X, fwd @ e, fwd @ X)
            f = b + D(ankle[i])  # the foot lies flat when f = 0
            R['foot' + x] = fwd @ rx(-f)
            R['toe' + x] = fwd @ rx(-f - 0 * toe[i]) @ rx(-D(toe[i]))
            R['clav' + x] = R['chest'] @ rz(D(-sg * 3))
            a = D(arm[i])
            d = R['chest'] @ np.array([sg * np.sin(D(arm_out)), -np.cos(a), np.sin(a)])
            u = P['fore' + x] - P['arm' + x]
            v = P['hand' + x] - P['fore' + x]
            hinge = np.cross(u, v)  # axis of the elbow at rest
            ax = R['chest'] @ ry(D(-sg * (inward + 14))) @ np.array([-1.0, 0, 0])
            R['arm' + x] = turn(u, hinge, d, ax)
            b = a + D(elbow[i])
            e = R['chest'] @ ry(D(-sg * forearm_in)) @ np.array([sg * np.sin(D(arm_out * 0.35)), -np.cos(b), np.sin(b)])
            R['fore' + x] = turn(v, hinge, e, ax)
            w = unit(e)
            R['fore2' + x] = rot(w, D(sg * hand * 0.5)) @ R['fore' + x]
            R['hand' + x] = rot(w, D(sg * hand)) @ R['fore' + x]
        return R

    def ground(s, R, feet, near=None):
        """Height of the root at which the lowest of the given points of the soles touches the ground."""
        M, J = s.place(R, np.zeros(3))
        lo = 9
        for b, p in feet:
            if near is None or b[-1] in near:
                lo = min(lo, (M[BI[b], :, :3] @ p + M[BI[b], :, 3])[1])
        return -lo

    def soles(s):
        o = []
        for x in 'LR':
            f, t = s.P['foot' + x], s.P['toe' + x]
            o += [
                ('foot' + x, np.array([f[0], 0, f[2] - 0.055 * s.B.k])),
                ('foot' + x, np.array([t[0], 0, t[2]])),
                ('toe' + x, np.array([t[0], 0, t[2] + 0.075 * s.B.k])),
            ]
        return o

    def walk(s, n=32, big=1.0, lean=2.0, bent=0.0, out=6.0, swing=1.0, elbow=(9, 18)):
        """One cycle of n pictures and the distance it covers."""
        M = []
        where = []
        for i in range(n):
            t = i / n
            q = [t, t + 0.5]
            th = [curve(HIP, a) * big for a in q]
            kn = [curve(KNEE, a) * (0.6 + 0.4 * big) + bent for a in q]
            an = [curve(ANKLE, a) * big + bent * 0.5 for a in q]
            to = [max(0, curve(TOES, a)) * big for a in q]
            ph = 2 * np.pi * t
            ar = [-curve(HIP, a) * 0.85 * swing * big + 2 for a in q]
            el = [elbow[0] + elbow[1] * ss(-22, 22, a) for a in ar]
            R = s.pose(
                th,
                kn,
                an,
                to,
                ar,
                el,
                lean=lean,
                yaw=5 * np.cos(ph) * big,
                roll=2.6 * np.sin(ph) * big,
                twist=-5 * np.cos(ph) * big,
                nod=0.8 * np.cos(2 * ph),
                look=0,
                out=out,
            )
            down = ('L' if t < 0.6 else '') + ('R' if t >= 0.5 or t < 0.1 else '')  # the feet that carry
            y = s.ground(R, s.soles(), down)
            side = 0.018 * s.B.k * np.sin(ph)
            m, J = s.place(R, np.array([side, y, 0]))
            M.append(m)
            where.append([(m[BI[b], :, :3] @ p + m[BI[b], :, 3]) for b, p in s.soles()])
        # the foot on the ground must not slide: how far does it move back against the body?
        w = np.array(where)
        step = 0
        for i in range(n):
            a, b = w[i], w[(i + 1) % n]
            o = slice(0, 3) if i / n < 0.55 and i / n >= 0.05 else slice(3, 6)
            j = np.argmin(a[o, 1] + b[o, 1])
            step += a[o][j, 2] - b[o][j, 2]
        return np.array(M), step

    def stand(s, n=32, side=1.0, lean=1.0, arms=(4, 2), elbow=(16, 20), talk=0.0):
        M = []
        for i in range(n):
            p = 2 * np.pi * i / n
            b = np.sin(p)
            w = np.sin(p + 1)
            a = [arms[0] + b * 0.8, arms[1] - b * 0.8]
            e = [elbow[0] + b, elbow[1] + b]
            if talk:
                a[0] += talk * (12 + 5 * np.sin(2 * p))
                e[0] += talk * (62 + 14 * np.sin(3 * p) + 6 * np.sin(5 * p))
            R = s.pose(
                [3 + side * 2, 4 - side * 2],
                [3 + max(0, -side) * 13, 3 + max(0, side) * 13],
                [0 + max(0, -side) * 9, 0 + max(0, side) * 9],
                [0, 0],
                a,
                e,
                lean=lean + 0.5 * b,
                roll=side * (2.4 + 0.4 * w),
                spread=4.5,
                twist=2 * w,
                look=9 * w + 5 * b,
                nod=2 * np.sin(2 * p),
                out=11,
            )
            y = s.ground(R, s.soles())
            M.append(s.place(R, np.array([0.02 * side * s.B.k + 0.004 * w, y, 0]))[0])
        return np.array(M)

    def seated(s, height, n=16, talk=0.0, side=1.0):
        """Someone on a bench: hands in the lap, looks about; with talk one hand goes along with the words."""
        M = []
        for i in range(n):
            p = 2 * np.pi * i / n
            b = np.sin(p)
            w = np.sin(p + 1)
            ar = [19 + 0.5 * b, 17 + 0.5 * b]
            el = [47 + 0.5 * b, 50 - 0.5 * b]
            j = 0 if side > 0 else 1
            if talk:
                ar[j] += talk * (8 + 5 * np.sin(2 * p))
                el[j] += talk * (34 + 15 * np.sin(3 * p) + 7 * np.sin(5 * p))
            R = s.pose(
                [82, 80],
                [84 + 3 * side, 80 - 3 * side],
                [2, -2],
                [0, 0],
                ar,
                el,
                lean=-4 + 1.2 * b,
                spread=7 if s.B.name in ('man', 'father', 'grandfather') else 3,
                out=7,
                nod=3 + 2 * np.sin(2 * p),
                look=side * 8 * talk + 11 * w + 6 * b,
                twist=side * 5 * talk + 2 * w,
                arm_out=14,
                inward=26,
            )
            m, J = s.place(R, np.zeros(3))
            hip = (J['thighL'][1] + J['thighR'][1]) / 2
            M.append(s.place(R, np.array([0, height - hip, -J['pelvis'][2]]))[0])
        return np.array(M)

    def sit(s, height, drive=False, back=0.0):
        th = [82, 80]
        kn = [84, 78] if not drive else [58, 48]
        R = s.pose(
            th,
            kn,
            [2, -2] if not drive else [-8, -18],
            [0, 0],
            [26, 24] if not drive else [46, 46],
            [58, 60] if not drive else [38, 38],
            lean=-6 if not drive else -14,
            spread=9,
            out=8,
            nod=5 if drive else 3,
            arm_out=14,
            inward=26,
        )
        M, J = s.place(R, np.zeros(3))
        hip = (J['thighL'][1] + J['thighR'][1]) / 2
        return s.place(R, np.array([0, height - hip, -J['pelvis'][2]]))[0]


def skin(M, p):
    m = np.einsum('vb,bij->vij', p.w, M)
    return np.einsum('vij,vj->vi', m[:, :, :3], p.V) + m[:, :, 3]


def cut_skin(p, D, neck=True, arms=None, legs=None):
    """What is left of the skin: arms from a point of the sleeve on, legs below a height, neck above the collar."""
    a = col(p.w, *ARMS)
    t = D.arm_t(p.V)
    k = D.k
    y = p.V[:, 1]
    f = np.full(len(p.V), -1.0)
    f = np.where(np.abs(p.V[:, 0]) < 0.13 * k, np.maximum(f, (y - (D.P['neck'][1] - 0.075 * k)) / 0.02), f)
    f = np.where(a > 0.4, (t - (arms if arms is not None else 1.93)) * 6, f)
    if legs is not None:
        f = np.maximum(f, (legs - y) / 0.02)
    return p.clip(f)


# ---- who walks about
def men(name, height, old=0.0, weight=0.0):
    g = 'maxweight' if weight > 0 else 'minweight'
    m = [('caucasian-male-young', 1 - old), ('caucasian-male-old', old)]
    if weight:
        m += [
            (f'universal-male-young-averagemuscle-{g}', (1 - old) * abs(weight)),
            (f'universal-male-old-averagemuscle-{g}', old * abs(weight)),
        ]
    m += [('universal-male-old-averagemuscle-averageweight', old * (1 - abs(weight)))]
    return Body(name, m, height)


def women(name, height, old=0.0, weight=0.0):
    g = 'maxweight' if weight > 0 else 'minweight'
    m = [
        ('caucasian-female-young', 1 - old),
        ('caucasian-female-old', old),
        ('universal-female-young-averagemuscle-averageweight', (1 - old) * (1 - abs(weight))),
        ('universal-female-old-averagemuscle-averageweight', old * (1 - abs(weight))),
    ]
    if weight:
        m += [
            (f'universal-female-young-averagemuscle-{g}', (1 - old) * abs(weight)),
            (f'universal-female-old-averagemuscle-{g}', old * abs(weight)),
        ]
    return Body(name, m, height)


def kid(name, height, sex, grown):
    m = [
        (f'caucasian-{sex}-child', 1 - grown),
        (f'caucasian-{sex}-young', grown),
        (f'universal-{sex}-child-averagemuscle-averageweight', 1 - grown),
        (f'universal-{sex}-young-averagemuscle-averageweight', grown),
    ]
    return Body(name, m, height)


def bodies():
    return {
        'man': men('man', 1.77),
        'father': men('father', 1.74, 0.3, 0.32),
        'grandfather': men('grandfather', 1.67, 0.78, 0.22),
        'woman': women('woman', 1.65, 0, -0.12),
        'mother': women('mother', 1.62, 0.28, 0.3),
        'grandmother': women('grandmother', 1.55, 0.75, 0.38),
        'boy': kid('boy', 1.38, 'male', 0.12),
        'girl': kid('girl', 1.36, 'female', 0.12),
    }


def outfits(B):
    """(name, body, parts); clothes are cut generously, skin only stays where it shows"""
    O = []

    def add(name, b, make):
        d = Dresser(B[b])
        O.append((name, b, make(d)))

    def head(d, brow, arms, legs=None):
        f = d.face(brow)
        f[0] = cut_skin(f[0], d, arms=arms, legs=legs)
        return f

    short = lambda d, **k: [d.hair(**{**dict(thick=0.013, bumps=0.0045), **k})]

    def long_(d, down, **k):
        return [
            d.hair(thick=0.013, back=-1.2, ear=0.02, temple=0.35),
            d.curtain(d.P['neck'][1] + down * d.k, a0=88, **k),
        ]

    def tail(d):
        h, c = d.B.eye[1], d.P['head'][2]
        k = d.k
        z = c - 0.115 * k
        pts = [
            (0, h + 0.045 * k, z + 0.02 * k),
            (0, h + 0.05 * k, z - 0.02 * k),
            (0, h + 0.015 * k, z - 0.045 * k),
            (0, h - 0.05 * k, z - 0.05 * k),
            (0, h - 0.11 * k, z - 0.035 * k),
            (0, h - 0.17 * k, z - 0.02 * k),
        ]
        return [
            d.hair(thick=0.008, back=-0.75, ear=0.1, temple=0.5),
            d.tube(
                pts,
                np.array([0.012, 0.02, 0.027, 0.026, 0.02, 0.004]) * k,
                [{'head': 1}] * 3
                + [{'head': 0.8, 'chest': 0.2}, {'head': 0.6, 'chest': 0.4}, {'head': 0.5, 'chest': 0.5}],
                HAIR,
            ),
        ]

    def bun(d):
        k = d.k
        return [
            d.hair(thick=0.01, back=-0.7, ear=0.1, temple=0.5),
            d.blob(
                (0, d.B.eye[1] + 0.03 * k, d.P['head'][2] - 0.125 * k),
                np.array([0.036, 0.034, 0.03]) * k,
                'head',
                HAIR,
                8,
            ),
        ]

    def bag(d, side=-1):
        k = d.k
        x = side * 0.235 * k
        y = d.hip + 0.02 * k
        z = -0.02
        sh = d.P['armL' if side > 0 else 'armR']
        o = []
        b = d.blob((x, y, z), np.array([0.045, 0.1, 0.13]) * k, 'pelvis', BAG, 8)
        e = 0.45
        q = (b.V - np.array([x, y, z])) / (np.array([0.045, 0.1, 0.13]) * k)
        b.V = np.array([x, y, z]) + np.sign(q) * np.abs(q) ** e * np.array([0.04, 0.085, 0.115]) * k
        o.append(b)
        top = np.array([sh[0] * 0.62, sh[1] + 0.062 * k, sh[2] - 0.005])
        for dz in (0.05, -0.05):
            o.append(
                d.tube(
                    [(x, y + 0.07 * k, z + dz * k), (x * 0.92, y + 0.28 * k, z + dz * k * 1.05), top],
                    [0.006 * k] * 3,
                    [{'pelvis': 1}, {'waist': 0.5, 'chest': 0.5}, {'chest': 1}],
                    BAG,
                    6,
                )
            )
        return o

    def pack(d):
        k = d.k
        c = np.array([0, d.P['chest'][1] + 0.09 * k, d.zc(d.P['chest'][1])[1] - 0.185 * k])
        b = d.blob(c, np.array([1, 1, 1.0]), 'chest', BAG, 10)
        q = b.V - c
        b.V = c + np.sign(q) * np.abs(q) ** 0.5 * np.array([0.14, 0.2, 0.075]) * k
        o = [b]
        for x in (1, -1):
            o.append(
                d.tube(
                    [
                        c + np.array([x * 0.085, 0.16, 0.04]) * k,
                        np.array([x * 0.1 * k, d.P['armL'][1] + 0.068 * k, d.P['armL'][2]]),
                        np.array(
                            [x * 0.115 * k, d.P['chest'][1] + 0.13 * k, d.zc(d.P['chest'][1] + 0.13 * k)[1] + 0.135 * k]
                        ),
                        np.array([x * 0.15 * k, d.P['chest'][1] - 0.02 * k, c[2] + 0.12 * k]),
                    ],
                    [0.011 * k] * 4,
                    [{'chest': 1}] * 4,
                    BAG,
                    6,
                )
            )
        return o

    def cap(d):  # a flat cap
        p = d.hair(thick=0.006, bumps=0, front=0.66, temple=0.58, ear=0.56, back=0.3)
        p.r = BOTTOM
        k = d.k
        q, H, a, h = d.around(p.V)
        p.V = p.V + normals(p.V, p.T) * 0.014 * k
        p.V[:, 1] = np.where(h > 0.8, p.V[:, 1] - (h - 0.8) * H * 0.35, p.V[:, 1])
        p.V[:, 2] += 0.012 * k * ss(0.6, 1.0, h)
        u = np.radians(np.linspace(-62, 62, 13))
        e = d.B.eye[1] + 0.6 * (d.B.top - d.B.eye[1])
        c = d.P['head'][2]
        r = 0.108 * k
        V = []
        w = []
        for f, dr, dy in ((0, -0.012, 0.014), (0.5, 0.03, 0.004), (1, 0.055, -0.012)):
            rr = r + (dr if f == 0 else dr * np.cos(u) ** 0.8) * k
            V.append(np.stack([np.sin(u) * rr * 0.82, np.full(13, e + dy * k), c + np.cos(u) * rr], 1))
        T = [(i * 13 + j, (i + 1) * 13 + j, (i + 1) * 13 + j + 1) for i in range(2) for j in range(12)] + [
            (i * 13 + j, (i + 1) * 13 + j + 1, i * 13 + j + 1) for i in range(2) for j in range(12)
        ]
        q = np.zeros((39, len(BONES)))
        q[:, BI['head']] = 1
        return [p, Part(np.vstack(V), T, q, BOTTOM)]

    bald = dict(front=1.3, temple=0.62, ear=0.4, thick=0.008)
    add('tee and jeans', 'man', lambda d: head(d, 1, 0.5) + [d.top(), d.trousers()] + short(d) + d.shoes())
    add(
        'shirt and chinos',
        'man',
        lambda d: head(d, 1, 1.86)
        + [d.top(sleeve=1.95, wide=0.004, hem=0.0), d.trousers(slope=0.24)]
        + short(d, seed=5, front=0.78)
        + d.shoes()
        + pack(d),
    )
    add(
        'tee and shorts',
        'man',
        lambda d: head(d, 1, 0.5, 0.56)
        + [d.top(slope=0.1), d.trousers(hem=0.5, least=0.092, slope=0.05)]
        + short(d, seed=9, thick=0.02)
        + d.shoes(),
    )
    add(
        'polo',
        'father',
        lambda d: head(d, 1.1, 0.5)
        + [d.top(sleeve=0.7, v=0.02, slope=0.1), d.trousers()]
        + short(d, front=0.86, temple=0.6)
        + d.shoes(),
    )
    add(
        'shirt',
        'father',
        lambda d: head(d, 1.1, 1.86)
        + [d.top(sleeve=1.95, wide=0.006, slope=0.1, hem=0.01), d.trousers()]
        + short(d, front=0.8, seed=4)
        + d.shoes(),
    )
    add(
        'shirt and cap',
        'grandfather',
        lambda d: head(d, 1.2, 1.86)
        + [d.top(sleeve=1.95, wide=0.006, hem=0.0), d.trousers(least=0.068)]
        + short(d, **bald)
        + cap(d)
        + d.shoes(),
    )
    add(
        'short sleeves',
        'grandfather',
        lambda d: head(d, 1.2, 0.55)
        + [d.top(sleeve=0.75, hem=0.0), d.trousers(least=0.068)]
        + short(d, **bald)
        + d.shoes(),
    )
    add(
        'tee and jeans',
        'woman',
        lambda d: head(d, 0.8, 0.3)
        + [
            d.top(sleeve=0.4, wide=0.003, slope=0.45, hem=0.03, ease=0.008),
            d.trousers(slope=0.4, least=0.05, ease=0.005),
        ]
        + long_(d, -0.1)
        + d.shoes(0.08),
    )
    add(
        'dress',
        'woman',
        lambda d: head(d, 0.8, 0.1, 0.53)
        + [
            d.top(sleeve=0.2, wide=0.003, slope=0.5, hem=0.1, ease=0.007, v=0.03, over=0.0),
            d.skirt(0.52, region=TOP, flare=0.2),
        ]
        + long_(d, -0.02)
        + d.shoes(0.055, 0.003)
        + bag(d),
    )
    add(
        'top and shorts',
        'woman',
        lambda d: head(d, 0.8, 0.1, 0.7)
        + [
            d.top(sleeve=0.2, wide=0.003, slope=0.5, hem=0.05, ease=0.007, v=0.02),
            d.trousers(hem=0.66, least=0.08, slope=0.1),
        ]
        + tail(d)
        + d.shoes(0.08),
    )
    add(
        'blouse and trousers',
        'mother',
        lambda d: head(d, 0.8, 1.3)
        + [d.top(sleeve=1.4, wide=0.012, slope=0.2, hem=-0.01, v=0.03), d.trousers(slope=0.3)]
        + long_(d, 0.02, volume=0.026)
        + d.shoes(0.07)
        + bag(d),
    )
    add(
        'dress',
        'mother',
        lambda d: head(d, 0.8, 0.45, 0.44)
        + [
            d.top(sleeve=0.55, wide=0.006, slope=0.35, hem=0.1, ease=0.008, v=0.03, over=0.0),
            d.skirt(0.43, region=TOP, flare=0.13),
        ]
        + short(d, thick=0.022, ear=0.12, temple=0.42, back=-0.9)
        + d.shoes(0.055, 0.003),
    )
    add(
        'blouse and skirt',
        'grandmother',
        lambda d: head(d, 0.7, 1.86, 0.4)
        + [d.top(sleeve=1.95, wide=0.008, slope=0.15, hem=0.0), d.skirt(0.385, flare=0.1)]
        + bun(d)
        + d.shoes(0.07)
        + bag(d, 1),
    )
    add(
        'blouse and trousers',
        'grandmother',
        lambda d: head(d, 0.7, 1.3)
        + [d.top(sleeve=1.4, wide=0.01, slope=0.12, hem=-0.02), d.trousers(slope=0.2, least=0.07)]
        + short(d, thick=0.022, ear=0.15, temple=0.45, back=-0.8)
        + d.shoes(0.07),
    )
    add(
        'tee and shorts',
        'boy',
        lambda d: head(d, 0.9, 0.5, 0.44)
        + [d.top(slope=0.1), d.trousers(hem=0.38 / d.k, least=0.09, slope=0.05)]
        + short(d, thick=0.018, seed=2)
        + d.shoes(),
    )
    add(
        'tee and leggings',
        'girl',
        lambda d: head(d, 0.7, 0.4)
        + [d.top(sleeve=0.5, slope=0.25, hem=-0.03), d.trousers(slope=0.45, least=0.05, ease=0.005)]
        + tail(d)
        + d.shoes(0.08),
    )
    return O


MOVES = {
    'man': {},
    'father': dict(big=0.96, lean=1),
    'grandfather': dict(big=0.72, lean=8, bent=7, swing=0.7, elbow=(16, 14)),
    'woman': dict(big=0.97, out=3),
    'mother': dict(big=0.92, out=5),
    'grandmother': dict(big=0.66, lean=8, bent=6, swing=0.6, elbow=(20, 14)),
    'boy': dict(big=1.04),
    'girl': dict(big=1.04, out=4),
}


# ---- three models of every figure, from close up to far away
def subset(p, m):
    q = Part(p.V, p.T[m], p.w, p.r, p.shade)
    return q.pack() if m.any() else None


def fewer(p, count):
    """The same shape with fewer triangles; directions, bones and shades are taken over from the original."""
    N = normals(p.V, p.T)
    if len(p.T) <= count or count < 4:
        q = Part(p.V, p.T, p.w, p.r, p.shade)
        q.N = N
        return q
    v, t = fs.simplify(p.V.astype('f4'), p.T.astype('i4'), target_count=int(count), agg=4)[:2]
    d, j = cKDTree(p.V).query(v, k=3)
    g = 1 / np.maximum(d, 1e-6)
    g /= g.sum(1, keepdims=True)
    q = Part(v, t, (p.w[j] * g[:, :, None]).sum(1), p.r, (p.shade[j] * g).sum(1))
    n = (N[j] * g[:, :, None]).sum(1)
    q.N = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    return q


BUDGET = {
    SKIN: (4300, 660, 120),
    HAIR: (1500, 230, 60),
    TOP: (2100, 460, 150),
    BOTTOM: (1900, 420, 130),
    SHOE: (330, 60, 14),
    SOLE: (240, 26, 0),
    BLACK: (400, 80, 0),
    BAG: (500, 90, 14),
}


def models(parts):
    out = []
    for l in range(3):
        o = []
        for p in parts:
            if p.r in (EYE, IRIS, LIPS):
                if l < 2 and not (l and p.r == LIPS):
                    o.append(fewer(p, 1e9 if l == 0 else 40))
                continue
            if p.r == HAIR and len(p.T) < 260 and p.V[:, 1].max() - p.V[:, 1].min() < 0.03:  # brows
                if l < 2:
                    o.append(fewer(p, 1e9 if l == 0 else 24))
                continue
            if p.r == SKIN:
                hand = (col(p.w, 'handL', 'handR') > 0.5)[p.T].any(1)
                arm = (col(p.w, *ARMS) > 0.5)[p.T].any(1) & ~hand
                leg = (col(p.w, *LEG('L'), *LEG('R')) > 0.5)[p.T].any(1) & ~hand & ~arm
                for m, n in (
                    (~hand & ~arm & ~leg, BUDGET[SKIN]),
                    (hand, (1100, 130, 20)),
                    (arm, (420, 70, 16)),
                    (leg, (520, 80, 24)),
                ):
                    q = subset(p, m)
                    if q is not None:
                        o.append(fewer(q, n[l]))
                continue
            if BUDGET[p.r][l]:
                o.append(fewer(p, BUDGET[p.r][l]))
        out.append(o)
    return out


def octa_free(n):
    return np.round(np.clip(n, -1, 1) * 127).astype('i1')


CLIPS = [('walk', 24), ('stand', 16), ('talk', 16), ('sit', 16), ('chat', 16), ('drive', 1)]


def write(path, B, O):
    names = list(B)
    f = open(path, 'wb')
    f.write(struct.pack('<4s4I', b'VVP1', len(names), len(O), len(BONES), sum(n for _, n in CLIPS)))
    for b in names:
        mv = Mover(B[b])
        w, step = mv.walk(24, **MOVES[b])
        lean = MOVES[b].get('lean', 1)
        M = np.concatenate(
            [
                w,
                mv.stand(16, lean=lean),
                mv.stand(16, side=-1.0, lean=lean, talk=1.0),
                mv.seated(0.46),
                mv.seated(0.46, talk=1.0, side=-1.0),
                mv.sit(0.0, drive=True)[None],
            ]
        )
        f.write(struct.pack('<2f', B[b].height, step))
        f.write(np.round(np.clip(M[:, :, :, :3], -1, 1) * 32767).astype('<i2').tobytes())
        f.write(np.round(M[:, :, :, 3] * 8192).astype('<i2').tobytes())
    total = 0
    for name, b, parts in O:
        f.write(struct.pack('<I', names.index(b)))
        for o in models(parts):
            V = np.vstack([p.V for p in o])
            N = np.vstack([p.N for p in o])
            w = np.vstack([p.w for p in o])
            r = np.concatenate([np.full(len(p.V), p.r) for p in o])
            sh = np.concatenate([p.shade for p in o])
            k = 0
            T = []
            for p in o:
                T.append(p.T + k)
                k += len(p.V)
            T = np.vstack(T)
            assert len(V) < 65536
            j = np.argsort(-w, 1)[:, :4]
            x = np.take_along_axis(w, j, 1)
            x /= x.sum(1, keepdims=True)
            x = np.round(x * 255).astype(int)
            x[:, 0] += 255 - x.sum(1)
            f.write(struct.pack('<2I', len(V), len(T)))
            f.write(np.round(V / 2 * 32767).astype('<i2').tobytes())
            f.write(octa_free(N).tobytes())
            f.write(r.astype('u1').tobytes())
            f.write(np.round(np.clip(sh, 0, 1) * 255).astype('u1').tobytes())
            f.write(j.astype('u1').tobytes())
            f.write(x.astype('u1').tobytes())
            f.write(T.astype('<u2').tobytes())
            total += len(T)
    f.close()
    print(os.path.normpath(path), os.path.getsize(path) // 1024, 'KB,', total, 'triangles')


if __name__ == '__main__':
    B = bodies()
    write(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'data', 'people.bin'), B, outfits(B))
