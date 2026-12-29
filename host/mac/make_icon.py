#!/usr/bin/env python3
"""host/mac/make_icon.py OUT.icns: the icon of the macOS application
(docs/PORTING.md, phase 8; host/mac/make_app.sh puts it in the bundle).

Our own drawing, made here from a few shapes, nothing of the game's
graphics: a dark rounded square, a pool of deep violet seen at a slant
with a pale rim of light and a few ripples, a glow above it.  Plain
Python (zlib and struct only: no Pillow, nothing to install, also on a
Mac with only the system python3).  The picture is drawn once at 1024 x
1024 with 2 x 2 samples a pixel and scaled down by averaging; the .icns
file holds it as PNG at 1024, 512, 256, 128, 64 and 32 pixels (types
ic10, ic09, ic14, ic08, ic13, ic07, ic12, ic11: macOS 10.7 and later).
"""
import math
import struct
import sys
import zlib

SIZE = 1024


def mix(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def smooth(e0, e1, x):
    t = min(1.0, max(0.0, (x - e0) / (e1 - e0)))
    return t * t * (3 - 2 * t)


def colour(x, y):
    """RGBA (0..1) of the point x, y (0..1, y down)"""
    # the rounded square of macOS icons: 824 of 1024 with a corner of 185
    m, r = 100 / 1024, 185 / 1024
    dx = max(abs(x - 0.5) - (0.5 - m - r), 0)
    dy = max(abs(y - 0.5) - (0.5 - m - r), 0)
    d = math.hypot(dx, dy) - r
    alpha = smooth(0.002, -0.002, d)
    if alpha == 0:
        return (0, 0, 0, 0)
    # background: night blue to black, top to bottom
    c = mix((0.10, 0.11, 0.22), (0.02, 0.02, 0.05), smooth(0.1, 0.9, y))
    # a glow above the pool
    g = math.exp(-(((x - 0.5) / 0.30) ** 2 + ((y - 0.40) / 0.22) ** 2))
    c = mix(c, (0.35, 0.30, 0.55), 0.35 * g)
    # the pool: an ellipse seen at a slant
    px, py = (x - 0.5) / 0.34, (y - 0.62) / 0.15
    e = math.hypot(px, py)
    if e < 1.08:
        inside = smooth(1.0, 0.97, e)
        depth = mix((0.30, 0.10, 0.45), (0.03, 0.0, 0.07), smooth(0.0, 0.9, e))
        # ripples: rings of light that fade towards the rim
        ring = 0.5 + 0.5 * math.cos(e * 26)
        depth = mix(depth, (0.55, 0.45, 0.80), 0.18 * ring ** 6 * (1 - e))
        c = mix(c, depth, inside)
        rim = math.exp(-((e - 1.0) / 0.025) ** 2) * (0.45 + 0.55 * smooth(0.6, -0.6, py))
        c = mix(c, (0.80, 0.78, 0.95), 0.8 * rim)
    # a soft shadow of the square's edge
    c = mix(c, (0, 0, 0), 0.5 * smooth(-0.03, 0.0, d))
    return (c[0], c[1], c[2], alpha)


def draw():
    """SIZE x SIZE RGBA as a list of rows of floats"""
    rows = []
    for j in range(SIZE):
        row = []
        for i in range(SIZE):
            acc = [0.0, 0.0, 0.0, 0.0]
            for sy in (0.25, 0.75):
                for sx in (0.25, 0.75):
                    r, g, b, a = colour((i + sx) / SIZE, (j + sy) / SIZE)
                    acc[0] += r * a
                    acc[1] += g * a
                    acc[2] += b * a
                    acc[3] += a
            row.append([v / 4 for v in acc])     # premultiplied
        rows.append(row)
    return rows


def halve(rows):
    n = len(rows) // 2
    return [[[(rows[2 * j][2 * i][k] + rows[2 * j][2 * i + 1][k] + rows[2 * j + 1][2 * i][k]
               + rows[2 * j + 1][2 * i + 1][k]) / 4 for k in range(4)]
             for i in range(n)] for j in range(n)]


def png(rows):
    n = len(rows)
    raw = bytearray()
    for row in rows:
        raw.append(0)
        for r, g, b, a in row:
            if a > 0:
                r, g, b = r / a, g / a, b / a
            raw += bytes(min(255, max(0, int(v * 255 + 0.5))) for v in (r, g, b, a))

    def chunk(kind, data):
        return (struct.pack('>I', len(data)) + kind + data
                + struct.pack('>I', zlib.crc32(kind + data) & 0xffffffff))
    return (b'\x89PNG\r\n\x1a\n'
            + chunk(b'IHDR', struct.pack('>IIBBBBB', n, n, 8, 6, 0, 0, 0))
            + chunk(b'IDAT', zlib.compress(bytes(raw), 9)) + chunk(b'IEND', b''))


def main():
    if len(sys.argv) != 2:
        sys.exit('usage: make_icon.py OUT.icns')
    images = {}
    rows = draw()
    size = SIZE
    while size >= 32:
        images[size] = png(rows)
        if size > 32:
            rows = halve(rows)
        size //= 2
    # (type, pixels): the @2x types are the same pictures
    types = [(b'ic10', 1024), (b'ic09', 512), (b'ic14', 512), (b'ic08', 256),
             (b'ic13', 256), (b'ic07', 128), (b'ic12', 64), (b'ic11', 32)]
    body = b''.join(t + struct.pack('>I', 8 + len(images[n])) + images[n] for t, n in types)
    with open(sys.argv[1], 'wb') as f:
        f.write(b'icns' + struct.pack('>I', 8 + len(body)) + body)


if __name__ == '__main__':
    main()
