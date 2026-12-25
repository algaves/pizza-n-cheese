"""Writes the smoke atlas of docs/plans/effects.md (DESIGN.md "Sprites").

    python3 art/render_smoke.py [OUT.png]     # default assets/sprites/smoke.png

Plain python3, no modules beyond the standard library. 16 ages (columns) by
4 tones (rows) of 64 px cells. A row has one colour, on every texel, so that
filtering leaves no rim; only alpha draws the puff, with no light direction.
"""

import math
import os
import random
import struct
import sys
import zlib

CELL, AGES = 64, 16
# tone: (colour, peak opacity)
ROWS = (((0xC2, 0xC2, 0xC4), .35),   # exhaust
        ((0xEE, 0xEE, 0xEE), .45),   # thin
        ((0x48, 0x48, 0x48), .60),   # thick
        ((0x1C, 0x1C, 0x1C), .75))   # black
RADIUS = 29.8   # nothing is painted farther from the middle of a cell


def smooth(a, b, x):
    t = min(max((x - a) / (b - a), 0.0), 1.0)
    return t * t * (3 - 2 * t)


class Noise:
    """Smooth value noise in 3D, -1 to 1."""

    def __init__(self, seed):
        r = random.Random(seed)
        self.v = [r.uniform(-1, 1) for _ in range(4096)]

    def __call__(self, x, y, z):
        base = [math.floor(c) for c in (x, y, z)]
        f = [c - b for c, b in zip((x, y, z), base)]
        f = [t * t * (3 - 2 * t) for t in f]
        total = 0.0
        for k in range(8):
            d = (k & 1, k >> 1 & 1, k >> 2)
            i = ((base[0] + d[0]) * 73 + (base[1] + d[1]) * 179 +
                 (base[2] + d[2]) * 283) & 4095
            w = 1.0
            for t, on in zip(f, d):
                w *= t if on else 1 - t
            total += w * self.v[i]
        return total


def puff(row, age):
    """One cell's opacity, before the row is scaled to its peak; age 0 to 1."""
    noise = Noise(11 + row)
    r = random.Random(101 + row)
    # a middle lobe and seven around it, which drift apart
    lobes = [(0.0, 0.0, 19.0, .9)]
    for i in range(7):
        a = i * 2 * math.pi / 7 + r.uniform(-.3, .3)
        d = r.uniform(12, 15) + 3.0 * age
        lobes.append((d * math.cos(a), d * math.sin(a),
                      r.uniform(10, 13), r.uniform(.55, .75)))
    out = []
    for y in range(CELL):
        for x in range(CELL):
            dx, dy = x - 31.5, y - 31.5
            d = math.hypot(dx, dy)
            if d >= RADIUS:
                out.append(0.0)
                continue
            z = age * 2.2
            wx = dx + 3 * noise(dx / 17 + 9, dy / 17, z)
            wy = dy + 3 * noise(dx / 17, dy / 17 + 9, z)
            clear = 1.0
            for lx, ly, size, weight in lobes:
                q = math.hypot(wx - lx, wy - ly) / size
                clear *= 1 - weight * smooth(1.3, 0.0, q)
            n = (.8 * noise(wx / 13, wy / 13, z + 3) +
                 .4 * noise(wx / 7, wy / 7, z + 7))
            # the holes open and grow with age
            body = (1 - clear) * (1 + (.7 + .6 * age) * n)
            body = smooth(.04 + .22 * age ** 1.5, 1.05, body)
            out.append(body * smooth(RADIUS, RADIUS - 9, d))
    return out


def fade(age):
    """Near the peak for the first third, a few percent in the last column."""
    return 1 - .91 * smooth(.2, 1.08, age) / smooth(.2, 1.08, 1.0)


def write_png(path, width, height, data):
    def chunk(kind, body):
        return (struct.pack(">I", len(body)) + kind + body +
                struct.pack(">I", zlib.crc32(kind + body)))

    raw = b"".join(b"\0" + data[y * 4 * width:(y + 1) * 4 * width]
                   for y in range(height))
    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(
            ">IIBBBBB", width, height, 8, 6, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(
        here, "..", "assets", "sprites", "smoke.png")
    width, height = AGES * CELL, len(ROWS) * CELL
    data = bytearray(4 * width * height)
    for row, (colour, peak) in enumerate(ROWS):
        cells = []
        for column in range(AGES):
            age = column / (AGES - 1)
            cell = puff(row, age)
            # each age's densest texel follows the fade exactly
            scale = fade(age) / max(cell)
            cells.append([a * scale for a in cell])
        for column, cell in enumerate(cells):
            for y in range(CELL):
                at = 4 * ((row * CELL + y) * width + column * CELL)
                for x in range(CELL):
                    alpha = int(cell[y * CELL + x] * peak * 255 + .5)
                    data[at + 4 * x:at + 4 * x + 4] = bytes(colour + (alpha,))
    write_png(path, width, height, bytes(data))


main()
