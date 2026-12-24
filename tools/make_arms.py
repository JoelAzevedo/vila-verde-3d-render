#!/usr/bin/env python3
"""Draws data/arms.png, the coat of arms of Vila Verde as if it were embroidered.

    pip install numpy opencv-python-headless cairocffi pillow fonttools imagequant
    python3 tools/make_arms.py font.ttf

It is drawn anew from the official description of the council (www.cm-vilaverde.pt, Heraldica): on silver, a red millstone
between two green poplars, uprooted, their trunks black; a black vine, uprooted as well, climbs round each of them and ends in
a purple bunch of grapes; in the base a wavy blue band; a silver mural crown of four towers; a white scroll with VILA VERDE in
black. No existing picture of the arms was copied."""

import math
import os
import sys

import cairocffi as cairo
import cv2
import numpy as np

W, H, S = 1100, 1100, 2  # the drawing board, its middle at 500, and how many dots to a unit
OUT_W = 800
R = np.random.RandomState(7).uniform(0, 1, 4096).astype('f4')

SILVER, INK, RED, GREEN, LEAF = (206, 211, 216), (38, 33, 34), (190, 34, 38), (42, 118, 62), (74, 150, 78)
BLUE, GRAPE, WHITE = (44, 96, 172), (112, 48, 124), (250, 248, 242)

rgb = np.zeros((H * S, W * S, 3), 'f4')
alpha = np.zeros((H * S, W * S), 'f4')
sheet = cairo.ImageSurface(cairo.FORMAT_A8, W * S, H * S)
dots = np.frombuffer(sheet.get_data(), 'u1').reshape(H * S, sheet.get_stride())


class Mask:
    """what a drawing covers: a piece of the board, 0 to 1, and where it lies"""

    def __init__(self, draw=None, at=None, m=None):
        if draw is None:
            self.at, self.m = at, m
            return
        c = cairo.Context(sheet)
        c.set_operator(cairo.OPERATOR_CLEAR)
        c.paint()
        c.set_operator(cairo.OPERATOR_OVER)
        c.scale(S, S)
        c.translate(W / 2 - 500, 0)
        c.set_line_join(cairo.LINE_JOIN_ROUND)
        c.set_line_cap(cairo.LINE_CAP_ROUND)
        draw(c)
        sheet.flush()
        ys, xs = np.flatnonzero(dots.any(1)), np.flatnonzero(dots.any(0))
        k = 14 * S  # room for the shadow
        if len(ys) == 0:
            ys = xs = np.array([0])
        self.at = (slice(max(ys[0] - k, 0), min(ys[-1] + k, H * S)), slice(max(xs[0] - k, 0), min(xs[-1] + k, W * S)))
        self.m = dots[self.at].astype('f4') / 255

    def points(self):
        y, x = self.at
        yy, xx = np.mgrid[y.start : y.stop, x.start : x.stop].astype('f4')
        return xx / S, yy / S


def poly(c, pts, close=True):
    c.move_to(*pts[0])
    for p in pts[1:]:
        c.line_to(*p)
    if close:
        c.close_path()


def smooth(pts, n=14, closed=False):
    """a soft line through points"""
    p = [np.array(q, float) for q in pts]
    g = (lambda i: p[i % len(p)]) if closed else (lambda i: p[min(max(i, 0), len(p) - 1)])
    out = []
    for i in range(len(p) if closed else len(p) - 1):
        a, b, c, d = g(i - 1), g(i), g(i + 1), g(i + 2)
        for k in range(n):
            t = k / n
            out.append(0.5 * ((2 * b) + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t**3))
    if not closed:
        out.append(p[-1])
    return out


def lay(p, col, shadow=0.38, off=(2.2, 3.4), soft=4.5):
    """puts a sewn patch down, with its shadow on whatever lies below"""
    m, under, a0 = p.m, rgb[p.at], alpha[p.at]
    M = np.float32([[1, 0, off[0] * S], [0, 1, off[1] * S]])
    s = cv2.GaussianBlur(cv2.warpAffine(m, M, m.shape[::-1]), (0, 0), soft * S / 2) * shadow
    a = a0 + s * (1 - a0)  # the shadow itself is dark and see-through
    k = np.where(a > 1e-4, a0 * (1 - s) / np.maximum(a, 1e-4), 0)[..., None]
    under = under * k + np.float32([44, 34, 26]) * (1 - k) * (a[..., None] > 1e-4)
    out = m + a * (1 - m)
    k = np.where(out > 1e-4, m / np.maximum(out, 1e-4), 0)[..., None]
    rgb[p.at] = under * (1 - k) + col * k
    alpha[p.at] = out


def satin(p, colour, angle, pitch=6.0, length=60.0, lift=9.0, sheen=0.16, notch=0.26):
    """threads side by side, all in one direction, rounded towards the edge of the patch"""
    a = math.radians(angle)
    x, y = p.points()
    u, v = x * math.cos(a) + y * math.sin(a), -x * math.sin(a) + y * math.cos(a)
    v = v + 0.5 * np.sin(u / 23)
    k = np.floor(v / pitch).astype('i4')
    one = R[k & 4095]
    f = v / pitch - k - 0.5
    shade = 1.06 - 0.95 * f * f - 0.2 * f  # each thread is round, with the light from above
    e = (u / length + one * 7.3) % 1.0
    shade = shade * (1 - notch * np.exp(-(((e - 0.5) * length / 2.2) ** 2)))  # where a stitch goes into the cloth
    shade = shade * (0.95 + 0.1 * R[(k * 7 + 13) & 4095])
    d = cv2.distanceTransform((p.m > 0.5).astype('u1'), cv2.DIST_L2, 5) / S
    h = np.sqrt(np.clip(1 - (1 - np.clip(d / lift, 0, 1)) ** 2, 0, 1)) * lift
    h = cv2.GaussianBlur(h, (0, 0), 1.6 * S)
    gx, gy = cv2.Sobel(h, cv2.CV_32F, 1, 0, ksize=3) * S / 8, cv2.Sobel(h, cv2.CV_32F, 0, 1, ksize=3) * S / 8
    n = 1 / np.sqrt(1 + gx * gx + gy * gy)
    light = (0.42 * gx + 0.62 * gy) * n + 0.66 * n
    shade = shade * (0.62 + 0.58 * light)
    glow = sheen * np.clip(1 - np.abs(((u + 0.35 * v) % 420) / 210 - 1) * 1.6, 0, 1) ** 2
    return np.clip(np.float32(colour) * shade[..., None] + 127 * (glow * (shade > 0.9))[..., None], 0, 255)


def sew(draw, colour, angle, shadow=0.38, **k):
    p = draw if isinstance(draw, Mask) else Mask(draw)
    lay(p, satin(p, colour, angle, **k), shadow)


def cord(lines, width, colour, shadow=0.3, closed=False):
    """a twisted thread laid along a line"""
    base = Mask(lambda c: [(poly(c, l, closed), c.set_line_width(width), c.stroke()) for l in lines])

    def strands(c):
        for l in lines:
            q = [np.array(p, float) for p in l]
            if closed:
                q.append(q[0])
            s, step = 0.0, width * 0.62
            for a, b in zip(q, q[1:]):
                t = b - a
                n = np.linalg.norm(t)
                if n < 1e-6:
                    continue
                t = t / n
                while s < n:
                    p = a + t * s
                    w = np.array([t[0] * 0.75 - t[1] * 0.66, t[1] * 0.75 + t[0] * 0.66]) * width * 0.5
                    c.move_to(*(p - w))
                    c.line_to(*(p + w))
                    s += step
                s -= n
        c.set_line_width(width * 0.2)
        c.stroke()

    Mask(strands)  # leaves its dots on the sheet
    twist = dots[base.at].astype('f4') / 255
    d = cv2.distanceTransform((base.m > 0.5).astype('u1'), cv2.DIST_L2, 5) / S
    light = 0.45 + 0.75 * np.clip(d / (width / 2), 0, 1)
    lay(base, np.clip(np.float32(colour) * light[..., None] + (twist * light)[..., None] * 46, 0, 255), shadow, (1.2, 1.8), 2.5)


def turned(p, a, at):
    c, s = math.cos(a), math.sin(a)
    return [(at[0] + x * c - y * s, at[1] + x * s + y * c) for x, y in p]


# ---------------------------------------------------------------- the scroll
MID, R0, R1 = (500, 590), 362, 434


def arc(r, a, b, n=60):
    return [(MID[0] + r * math.cos(math.radians(a + (b - a) * k / n)), MID[1] + r * math.sin(math.radians(a + (b - a) * k / n))) for k in range(n + 1)]


def scroll(font):
    for e in (0, 1):
        f = (lambda q: [(1000 - x, y) for x, y in q]) if e else (lambda q: q)
        # the tail: goes on behind the front part, a little higher, and ends in two points
        r0, r1, a, b = R0 + 20, R1 + 20, 40, -9
        mid = (r0 + r1) / 2
        tail = arc(r0, a, b, 30) + [tuple(arc(mid, b + 6.5, b + 6.5, 1)[0])] + arc(r1, b, a, 30)
        sew(lambda c: (poly(c, f(tail)), c.fill()), (230, 226, 216), 90 + (18 if e else -18), length=80, notch=0.12)
        cord([f(tail)], 5, INK, closed=True)
        back = [arc(R1, 30, 30, 1)[0], arc(r1, 40, 40, 1)[0], arc(R1, 40, 40, 1)[0]]
        sew(lambda c: (poly(c, f(back)), c.fill()), (168, 160, 148), 90, shadow=0.2)
        cord([f(back)], 4, INK, closed=True)
    front = arc(R0, 30, 150) + arc(R1, 150, 30)
    sew(lambda c: (poly(c, front), c.fill()), WHITE, 90, length=90, notch=0.12)
    cord([front], 6, INK, closed=True)

    # the letters, one by one along the curve
    from fontTools.pens.recordingPen import DecomposingRecordingPen
    from fontTools.ttLib import TTFont

    tt = TTFont(font)
    if 'fvar' in tt:
        from fontTools.varLib.instancer import instantiateVariableFont

        ax = {a.axisTag: a.maxValue if a.axisTag == 'wght' else a.defaultValue for a in tt['fvar'].axes}
        tt = instantiateVariableFont(tt, ax)
    gs, cmap, upm = tt.getGlyphSet(), tt.getBestCmap(), tt['head'].unitsPerEm
    size, text, gap = 58, 'VILA VERDE', 7
    adv = [(gs[cmap[ord(ch)]].width / upm * size + gap) if ch != ' ' else 30 for ch in text]
    r = (R0 + R1) / 2 + 20
    total = sum(adv) - gap

    def letters(c):
        s = -total / 2
        for ch, w in zip(text, adv):
            if ch != ' ':
                a = math.pi / 2 - (s + (w - gap) / 2) / r
                x, y = MID[0] + r * math.cos(a), MID[1] + r * math.sin(a)
                pen = DecomposingRecordingPen(gs)
                gs[cmap[ord(ch)]].draw(pen)
                k, t = size / upm, a - math.pi / 2

                def pt(p):
                    px, py = p[0] * k - (w - gap) / 2, -p[1] * k
                    return x + px * math.cos(t) - py * math.sin(t), y + px * math.sin(t) + py * math.cos(t)

                last = None
                for op, args in pen.value:
                    if op == 'moveTo':
                        c.move_to(*pt(args[0]))
                    elif op == 'lineTo':
                        c.line_to(*pt(args[0]))
                    elif op == 'curveTo':
                        c.curve_to(*pt(args[0]), *pt(args[1]), *pt(args[2]))
                    elif op == 'qCurveTo':
                        q = list(args)
                        for i in range(len(q) - 1):
                            e = q[i + 1] if i == len(q) - 2 else ((q[i][0] + q[i + 1][0]) / 2, (q[i][1] + q[i + 1][1]) / 2)
                            b = q[i]
                            c.curve_to(*pt((last[0] + 2 / 3 * (b[0] - last[0]), last[1] + 2 / 3 * (b[1] - last[1]))), *pt((e[0] + 2 / 3 * (b[0] - e[0]), e[1] + 2 / 3 * (b[1] - e[1]))), *pt(e))
                            last = e
                    elif op == 'closePath':
                        c.close_path()
                    if op in ('moveTo', 'lineTo', 'curveTo'):
                        last = args[-1]
            s += w
        c.fill()

    sew(letters, (30, 27, 28), 90, pitch=4.4, length=300, lift=4, shadow=0.25, sheen=0.05)


# ---------------------------------------------------------------- the shield and what is on it
X0, X1, Y0, Y1 = 262, 738, 322, 660  # its sides are straight down to Y1, a half circle follows


def shield():
    r = (X1 - X0) / 2
    return [(X0, Y0), (X1, Y0)] + [(500 + r * math.cos(math.radians(a)), Y1 + r * math.sin(math.radians(a))) for a in np.linspace(0, 180, 70)]


def leaf(at, size, turn):
    """a vine leaf of five lobes"""
    p = []
    for k in range(41):
        a = -math.pi / 2 + (k / 40 - 0.5) * 2 * math.pi * 0.92
        lobe = 0.62 + 0.38 * abs(math.cos(2.5 * (a + math.pi / 2))) ** 0.8
        p.append((size * lobe * math.cos(a), size * lobe * math.sin(a)))
    p.append((0, size * 0.12))
    return turned(p, math.radians(turn), at)


def poplar(e):
    f = (lambda q: [(1000 - x, y) for x, y in q]) if e else (lambda q: q)
    x = 352
    # uprooted: the bare roots hang below the trunk
    roots = [
        smooth(q)
        for q in (
            [(x, 704), (x - 9, 730), (x - 28, 745), (x - 50, 748)],
            [(x, 706), (x - 6, 738), (x - 20, 760), (x - 30, 774)],
            [(x + 2, 706), (x + 4, 742), (x, 766), (x + 5, 784)],
            [(x + 4, 706), (x + 15, 736), (x + 30, 756), (x + 38, 774)],
            [(x + 4, 704), (x + 21, 728), (x + 42, 741), (x + 62, 743)],
        )
    ]
    cord([f(r) for r in roots], 8, INK)
    trunk = [(x - 15, 722)] + smooth([(x - 13, 670), (x - 10, 600), (x - 7, 530), (x - 4, 460)]) + smooth([(x + 5, 460), (x + 8, 530), (x + 11, 600), (x + 14, 670)]) + [(x + 17, 722)]
    sew(lambda c: (poly(c, f(trunk)), c.fill()), (52, 46, 46), 90, pitch=5, sheen=0.08)
    # the crown: a tall flame of overlapping sprays
    crown = []
    for k in range(181):
        t = k / 180 * 2 * math.pi
        s = math.sin(t)
        wide = 60 * abs(math.cos(t)) ** 0.85 * (1 if math.cos(t) > 0 else -1) * (1 - 0.42 * max(s, 0) ** 1.3)
        w = 1 + 0.05 * abs(math.sin(9.5 * t)) - 0.03
        crown.append((x + wide * w, 482 - (132 * s if s > 0 else 104 * s) * w))
    sew(lambda c: (poly(c, f(crown)), c.fill()), GREEN, 62 if e else 118, length=34, lift=16)
    for row in range(9):  # lighter leaves on it, each a small stitch of its own
        y = 392 + row * 22
        n = [1, 2, 3, 3, 4, 4, 4, 3, 2][row]
        for i in range(n):
            px = x + (i - (n - 1) / 2) * 27 + (4 if row % 2 else -4)
            for d, col in ((-1, LEAF), (1, (58, 134, 70))):
                p = turned([(0, -11), (5.6, -2), (0, 9), (-5.6, -2)], math.radians(24 * d), (px + 6 * d, y))
                q = smooth(f(p), 6, True)
                sew(lambda c: (poly(c, q), c.fill()), col, 90, pitch=4, length=40, lift=4, shadow=0.22, sheen=0.05)
    cord([f(crown)], 5, INK, closed=True)
    # the vine: up round the trunk, through the leaves, over to the middle
    front = [
        smooth([(x - 40, 766), (x - 36, 736), (x - 22, 710), (x, 692), (x + 20, 676), (x + 26, 662)]),
        smooth([(x - 24, 630), (x - 16, 616), (x + 6, 604), (x + 20, 592), (x + 25, 580)]),
        smooth([(x + 44, 440), (x + 62, 408), (x + 84, 386), (x + 102, 384), (x + 107, 400)]),
    ]
    cord([f(smooth([(x + 26, 662), (x + 22, 650), (x - 18, 642), (x - 24, 630)]))], 6, INK)
    sew(lambda c: (poly(c, f([(x - 11, 666), (x - 10, 624), (x + 10, 624), (x + 13, 666)])), c.fill()), (52, 46, 46), 90, pitch=5, shadow=0.0, sheen=0.08)
    cord([f(r) for r in front], 7, INK)
    cord([f(smooth([(x - 40, 766), (x - 46, 776), (x - 45, 786)])), f(smooth([(x - 40, 766), (x - 33, 778), (x - 34, 790)]))], 5, INK)
    for at, size, a in (
        ((x + 45, 672), 21, 80),
        ((x - 44, 622), 21, -75),
        ((x + 46, 574), 20, 62),
        ((x - 42, 712), 18, -60),
        ((x + 50, 432), 18, 40),
        ((x + 72, 384), 22, -14),
        ((x + 118, 380), 20, 62),
    ):
        if at[1] > 500:
            cord([f(smooth([at, ((at[0] + x) / 2 + 4, at[1] + 12), (x + (22 if at[0] > x else -20), at[1] + 10)]))], 3.4, INK, 0.1)
        l = f(leaf(at, size, a))
        sew(lambda c: (poly(c, l), c.fill()), (52, 128, 60), a + 45, pitch=4.4, length=26, lift=6, shadow=0.34)
        cord([l], 3, (24, 60, 34), 0.1, True)
    # the bunch of grapes
    gx, gy = x + 107, 408
    for r, n in enumerate((3, 4, 4, 3, 3, 2, 1)):
        for i in range(n):
            q = f([(gx + (i - (n - 1) / 2) * 13.5 + (1.5 if r % 2 else 0), gy + r * 12)])[0]
            col = GRAPE if (r + i) % 3 else (136, 66, 148)
            sew(lambda c: (c.arc(q[0], q[1], 8.6, 0, 7), c.fill()), col, 30, pitch=4, length=30, lift=7, shadow=0.4, sheen=0.3)


def millstone():
    c0, rx, ry = (500, 612), 84, 116
    ring = lambda k: [(c0[0] + rx * k * math.cos(a), c0[1] + ry * k * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 90)[:-1]]
    side = [(x + 13, y + 3) for x, y in ring(1)]
    sew(lambda c: (poly(c, side), c.fill()), (128, 20, 26), 90, lift=5)
    cord([side], 5, INK, closed=True)
    sew(lambda c: (poly(c, ring(1)), c.fill()), RED, 0, length=64, lift=14)
    cuts = []  # the furrows in which the grain runs outwards
    for k in range(10):
        a = 2 * math.pi * k / 10 + 0.2
        for j, (s, e) in enumerate(((0.27, 0.9), (0.52, 0.9), (0.7, 0.9))):
            b = a + 0.17 * j
            cuts.append([(c0[0] + rx * s * math.cos(b + 0.24), c0[1] + ry * s * math.sin(b + 0.24)), (c0[0] + rx * e * math.cos(b), c0[1] + ry * e * math.sin(b))])
    cord(cuts, 3, (126, 14, 22), 0.0)
    cord([ring(0.93)], 3, (126, 14, 22), 0.0, True)
    cord([ring(1)], 6, INK, closed=True)
    eye = [(c0[0] - 11, c0[1] - 15), (c0[0] + 11, c0[1] - 15), (c0[0] + 11, c0[1] + 15), (c0[0] - 11, c0[1] + 15)]
    sew(lambda c: (poly(c, eye), c.fill()), SILVER, 0, lift=3, shadow=0)
    cord([eye], 5, INK, closed=True)


def arms():
    out = shield()
    sew(lambda c: (poly(c, out), c.fill()), SILVER, 0, length=74, lift=16, sheen=0.3, notch=0.17)
    wave = lambda y, amp, ph=0.0: [(x, y + amp * math.sin((x - 500) / 476 * 2 * math.pi * 4 + ph)) for x in np.linspace(X0 - 4, X1 + 4, 160)]
    lo, hi = wave(792, 10), wave(846, 10)
    sew(lambda c: (poly(c, out), c.clip(), poly(c, lo + hi[::-1]), c.fill()), BLUE, 0, length=52, lift=8)
    line = lambda y: cord([[p for p in wave(y, 10) if cv2.pointPolygonTest(np.float32(out), (float(p[0]), float(p[1])), True) > 3]], 4, (150, 186, 226), 0.1)
    line(812), line(828)
    for y in (792, 846):
        cord([[p for p in wave(y, 10) if cv2.pointPolygonTest(np.float32(out), (float(p[0]), float(p[1])), True) > 2]], 5, INK)
    poplar(0)
    poplar(1)
    millstone()
    cord([out], 8, INK, closed=True)


# ---------------------------------------------------------------- the crown of walls
def crown():
    O, B = (500, 1010), 712

    def P(a, r):  # degrees from the middle, distance above the lower edge
        t = math.radians(a)
        return O[0] + (B + r) * math.sin(t), O[1] - (B + r) * math.cos(t)

    def block(a0, a1, r0, r1, flare=0.0, n=16):
        return [P(a0 + (a1 - a0) * k / n, r0) for k in range(n + 1)] + [P(a1 + flare - (a1 - a0 + 2 * flare) * k / n, r1) for k in range(n + 1)]

    stone, joint = SILVER, (92, 94, 100)

    def wall(a0, a1, r0, r1, rows, length, flare=0.0, col=stone):
        q = block(a0, a1, r0, r1, flare)
        sew(lambda c: (poly(c, q), c.fill()), col, (a0 + a1) / 2, length=70, lift=7)
        lines = []
        for k in range(1, rows):
            r = r0 + (r1 - r0) * k / rows
            fl = flare * k / rows
            lines.append([P(a0 - fl + (a1 - a0 + 2 * fl) * i / 12, r) for i in range(13)])
        for k in range(rows):
            lo, hi = r0 + (r1 - r0) * k / rows, r0 + (r1 - r0) * (k + 1) / rows
            a = a0 + length * (0.5 if k % 2 else 1.0)
            while a < a1 - 0.3:
                lines.append([P(a, lo), P(a, hi)])
                a += length
        cord(lines, 2.6, joint, 0.0)
        cord([q], 5, INK, closed=True)

    for a in (-10.2, 0, 10.2):  # the wall between the towers and its merlons
        for d in (-1.9, 0, 1.9):
            wall(a + d - 0.62, a + d + 0.62, 96, 118, 1, 9)
    wall(-17.6, 17.6, 14, 98, 4, 2.7)
    wall(-18.1, 18.1, -4, 16, 1, 4.6, col=(188, 194, 201))
    for a in (-15.4, 15.4, -5.1, 5.1):
        wall(a - 2.55, a + 2.55, 34, 162, 7, 1.75)
        for d in (-2.45, 0, 2.45):
            wall(a + d - 0.72, a + d + 0.72, 182, 210, 1, 9)
        wall(a - 2.95, a + 2.95, 160, 184, 1, 2.0, 0.28, (190, 196, 203))
        door = [P(a - 0.95, 36), P(a - 0.95, 84)] + [P(a - 0.95 * math.cos(t), 84 + 15 * math.sin(t)) for t in np.linspace(0, math.pi, 12)] + [P(a + 0.95, 84), P(a + 0.95, 36)]
        sew(lambda c: (poly(c, door), c.fill()), (40, 36, 40), a, pitch=4.5, lift=3, shadow=0.0, sheen=0.04)
        cord([door], 3.5, INK, 0.0, True)
        slit = [P(a - 0.22, 118), P(a - 0.22, 142), P(a + 0.22, 142), P(a + 0.22, 118)]
        sew(lambda c: (poly(c, slit), c.fill()), (40, 36, 40), a, pitch=4.5, lift=2, shadow=0.0, sheen=0.0)


if __name__ == '__main__':
    scroll(sys.argv[1])
    crown()
    arms()
    ys, xs = np.where(alpha > 0.02)
    x0, x1, y0, y1 = max(xs.min() - 2, 0), xs.max() + 3, max(ys.min() - 2, 0), ys.max() + 3
    x0 = max(min(x0, W * S - x1), 0)  # the same on both sides
    x1 = W * S - x0
    pre = np.dstack([rgb * alpha[..., None], alpha * 255])[y0:y1, x0:x1]
    h = round(OUT_W * pre.shape[0] / pre.shape[1])
    pre = cv2.resize(pre, (OUT_W, h), interpolation=cv2.INTER_AREA)
    a = pre[..., 3:] / 255
    out = np.dstack([np.where(a > 1e-3, pre[..., :3] / np.maximum(a, 1e-3), 0), pre[..., 3]])
    import imagequant
    from PIL import Image

    im = Image.fromarray(np.uint8(np.clip(out + 0.5, 0, 255)), 'RGBA')
    path = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'data', 'arms.png')
    imagequant.quantize_pil_image(im, dithering_level=0.7, max_colors=256, min_quality=0, max_quality=100).save(path, optimize=True)
    print(im.size, os.path.getsize(path))
