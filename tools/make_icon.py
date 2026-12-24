#!/usr/bin/env python3
"""Draws windows/icon.ico, the icon of the Windows program: the sun behind a tiled gable on a green hill.

pip install cairocffi && python3 tools/make_icon.py
"""

import io
import math
import struct
from pathlib import Path

import cairocffi as cairo


def draw(n):
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, n, n)
    c = cairo.Context(s)
    c.scale(n / 256, n / 256)
    r = 52  # rounded square
    c.new_sub_path()
    for x, y, a in ((256 - r, r, -90), (256 - r, 256 - r, 0), (r, 256 - r, 90), (r, r, 180)):
        c.arc(x, y, r, math.radians(a), math.radians(a + 90))
    c.close_path()
    c.clip()
    sky = cairo.LinearGradient(0, 0, 0, 256)
    sky.add_color_stop_rgb(0, 0.16, 0.45, 0.66)
    sky.add_color_stop_rgb(0.75, 0.66, 0.85, 0.92)
    c.set_source(sky)
    c.paint()
    c.set_source_rgb(1, 0.86, 0.50)
    c.arc(190, 74, 27, 0, 2 * math.pi)
    c.fill()
    c.set_source_rgb(0.20, 0.47, 0.27)  # the far hill
    c.move_to(0, 168)
    c.curve_to(60, 118, 120, 132, 256, 184)
    c.line_to(256, 256)
    c.line_to(0, 256)
    c.fill()
    c.set_source_rgb(0.97, 0.95, 0.90)  # the house
    c.rectangle(62, 126, 132, 104)
    c.fill()
    c.move_to(62, 127)
    c.line_to(128, 74)
    c.line_to(194, 127)
    c.fill()
    c.set_source_rgb(0.79, 0.31, 0.20)  # its roof
    c.set_line_width(22)
    c.set_line_join(cairo.LINE_JOIN_MITER)
    c.set_line_cap(cairo.LINE_CAP_ROUND)
    c.move_to(48, 134)
    c.line_to(128, 69)
    c.line_to(208, 134)
    c.stroke()
    c.set_source_rgb(0.16, 0.33, 0.36)  # door and windows
    c.rectangle(112, 172, 32, 58)
    c.fill()
    if n >= 32:
        for x in (78, 154):
            c.rectangle(x, 150, 24, 26)
        c.fill()
    c.set_source_rgb(0.29, 0.60, 0.32)  # the meadow in front
    c.move_to(0, 226)
    c.curve_to(80, 206, 170, 214, 256, 228)
    c.line_to(256, 256)
    c.line_to(0, 256)
    c.fill()
    return s


def png(n):
    b = io.BytesIO()
    draw(n).write_to_png(b)
    return b.getvalue()


def bitmap(n):  # the older form, which every part of Windows reads
    s = draw(n)
    data, stride = bytes(s.get_data()), s.get_stride()
    rows = b""
    for y in range(n - 1, -1, -1):
        for x in range(n):
            b, g, r, a = data[y * stride + x * 4 : y * stride + x * 4 + 4]
            rows += bytes((b * 255 // a, g * 255 // a, r * 255 // a, a) if a else (0, 0, 0, 0))
    mask = b"\0" * ((n + 31) // 32 * 4 * n)
    return struct.pack("<IiiHHIIiiII", 40, n, n * 2, 1, 32, 0, len(rows) + len(mask), 0, 0, 0, 0) + rows + mask


sizes = [16, 20, 24, 32, 40, 48, 64, 256]
images = [png(n) if n == 256 else bitmap(n) for n in sizes]
out = struct.pack("<HHH", 0, 1, len(sizes))
at = 6 + 16 * len(sizes)
for n, i in zip(sizes, images):
    out += struct.pack("<BBBBHHII", n % 256, n % 256, 0, 0, 1, 32, len(i), at)
    at += len(i)
target = Path(__file__).resolve().parent.parent / "windows" / "icon.ico"
target.write_bytes(out + b"".join(images))
print(target, len(out) + sum(map(len, images)), "bytes")
