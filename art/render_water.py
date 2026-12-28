"""Renders the animated water: assets/ground/sea_1.png to sea_7.png, and the
glints and foam of assets/sprites/water.png. All original.

    blender -b --factory-startup -P art/render_water.py -- ASSETS_DIR [sea] [sprites]

Blender 4.3, no numpy. The sea is the picture of render_ground_clean.py, whose
noise is moved round a closed circle: frame 0 is that script's sea.png to the
byte, frame 7 leads back to it, and every step is as long as any other. sea.png
itself is only read: the new frames get its mean and contrast.
"""
import math
import os
import random
import struct
import sys
import zlib

import bpy

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
import render_ground_clean as ground  # noqa: E402

TAU = 2 * math.pi
FRAMES = 8


# --------------------------------------------------------------------- the sea

class Moving(ground.Material):
    """Noise that has gone `turn` of the way round its circle.

    Each feature size has its own circle: its radius in world px, and where on
    it the loop starts, so that they do not move together. The noise's plane is
    a torus in four dimensions, so moving it slides some places, changes others
    and keeps the edges joined.
    """
    turn = 0.0
    circles = {46: (3.0, .5), 16: (3.0, .37), 15: (3.6, .71)}

    def noise(self, feature, *args, **kwargs):
        out = super().noise(feature, *args, **kwargs)
        if self.turn == 0:
            return out
        radius, start = self.circles[feature]
        a, b = TAU * start, TAU * (start + self.turn)
        u = radius * (math.cos(b) - math.cos(a)) / 2 ** .5
        v = radius * (math.sin(b) - math.sin(a)) / 2 ** .5
        node = out.node
        for name, move in (("Vector", (u, v, u)), ("W", v)):
            socket = node.inputs[name]
            before = socket.links[0].from_socket
            if name == "W":
                moved = self.math("ADD", before, move)
            else:
                add = self.node("ShaderNodeVectorMath", operation="ADD")
                self.set(add.inputs[0], before)
                self.set(add.inputs[1], move)
                moved = add.outputs[0]
            self.set(socket, moved)
        return out


def read_rgb(path):
    image = bpy.data.images.load(path)
    (wide, high), flat = image.size, list(image.pixels)
    return [[[round(flat[((high - 1 - y) * wide + x) * 4 + c] * 255)
              for c in range(3)] for x in range(wide)] for y in range(high)]


def measure(rows):
    """Mean and standard deviation of each channel."""
    out = []
    for c in range(3):
        values = [p[c] for row in rows for p in row]
        mean = sum(values) / len(values)
        out.append((mean, (sum((v - mean) ** 2 for v in values) /
                           len(values)) ** .5))
    return out


def match(rows, target):
    """The same picture with the target's mean and contrast."""
    now = measure(rows)
    return [[[min(max(round(target[c][0] + (p[c] - now[c][0]) * target[c][1] /
                            now[c][1]), 0), 255) for c in range(3)]
             for p in row] for row in rows]


def sea(folder, frames):
    first = measure(read_rgb(os.path.join(folder, "sea.png")))
    ground.Material = Moving
    for frame in frames:
        Moving.turn = frame / FRAMES
        rows = match(ground.natural(ground.sea, 320.0, 512), first)
        write_png(os.path.join(folder, f"sea_{frame}.png"), rows)


# ------------------------------------------------------------- glints and foam

CELL, AGES, INSIDE = 32, 16, 13.0  # texels, columns, a sprite's reach
# The rows, from the top: how many of a kind, its colour and its thickest alpha.
KINDS = (("shallows", 3, (226, 248, 238), .80), ("lake", 3, (182, 226, 234), .75),
         ("foam", 4, (240, 246, 240), .82))


def step(low, high, v):
    v = min(max((v - low) / (high - low), 0.0), 1.0)
    return v * v * (3 - 2 * v)


def glint(rng, _):
    """Three short ripples that catch the light one after another. They lie
    across the screen, as light on water does wherever one looks from."""
    ripples = []
    for i, late in enumerate(rng.sample((0.0, .16, .30), 3)):
        n, length = 16, rng.uniform(12, 17)
        slope = rng.uniform(-.16, .16)
        bend = rng.choice((-1, 1)) * rng.uniform(.5, 1.6)
        x0 = (i % 2 * 2 - 1) * rng.uniform(1.0, 3.6)
        y0 = (i - 1) * 6.0 + rng.uniform(-.8, .8)
        ripples.append((late, [
            (x0 + length * (k / n - .5), y0 + slope * length * (k / n - .5) +
             bend * math.cos(TAU * (k / n - .5) * .8)) for k in range(n + 1)]))

    def shade(x, y, age):
        best = 0.0
        for late, points in ripples:
            t = (age - late) / .70
            if not 0 < t < 1:
                continue
            swell = math.sin(math.pi * t) ** 1.2
            for k, (px, py) in enumerate(points):
                along = 1 - abs(k / 16 - (.2 + .6 * t)) / (.12 + .38 * swell)
                if along > 0:
                    half = (.4 + 1.1 * swell) * math.sqrt(along)
                    best = max(best, swell * min(1.8 * along, 1) * step(
                        half + .9, half - .9, math.hypot(x - px, y - py)))
        return best
    return shade


def curl(rng, _):
    """A round clot of foam: it wells up, opens into bubbles and breaks."""
    lumps = [(rng.uniform(-2, 2), rng.uniform(-2, 2), 7.0, .08)]
    for i in range(7):
        a, r = (i + rng.uniform(-.3, .3)) * TAU / 7, rng.uniform(6.0, 9.6)
        lumps.append((r * math.cos(a), r * math.sin(a), rng.uniform(3.6, 6.2),
                      rng.uniform(-.04, .16)))
    dots = []
    while len(dots) < 22:
        a, r = rng.uniform(0, TAU), 15 * math.sqrt(rng.random())
        x, y = r * math.cos(a), r * math.sin(a)
        if all(math.hypot(x - u, y - v) > 5.4 for u, v, _ in dots):
            dots.append((x, y, rng.uniform(-.10, .16)))
        elif rng.random() < .004:
            break

    def shade(x, y, age):
        grow = step(0, .34, age)
        inside = -99.0
        for u, v, r, late in lumps:
            k = step(late, late + .30, age)
            spread = .72 + .28 * step(0, .8, age)
            inside = max(inside, r * k - math.hypot(x - u * spread,
                                                    y - v * spread) - 2 * (1 - k))
        body = step(-.9, .9, inside)
        if body <= 0:
            return 0.0
        near = sorted((math.hypot(x - u, y - v), late) for u, v, late in dots)
        # Least where three bubbles meet: the threads break and leave beads.
        wall = near[1][0] - near[0][0] + .55 * min(near[2][0] - near[0][0], 5)
        open_ = step(.24, 1.02, age + near[0][1] * step(.2, .4, age))
        # What is left is widest where bubbles meet, and goes from the rim in.
        thick = 7.8 * (1 - open_) ** 1.05 - .10 * math.hypot(x, y) * open_
        hole = step(thick + .7, thick - .8, wall) if open_ > 0 else 1.0
        return body * hole * step(0, .12, age) * (1 - step(.80, 1, age)) * (
            .35 + .65 * grow)
    return shade


def sprites(path):
    """One row per sprite, one column per age; the first column is empty."""
    rows, fine = [], 3
    for kind, count, colour, thickest in KINDS:
        for variant in range(count):
            shade = (curl if kind == "foam" else glint)(
                random.Random(f"{kind} {variant}"), variant)
            for j in range(CELL):
                row = []
                for i in range(CELL * AGES):
                    age, total = i // CELL / AGES, 0.0
                    for k in range(fine * fine):
                        x = i % CELL + (k % fine + .5) / fine - CELL / 2
                        y = j + (k // fine + .5) / fine - CELL / 2
                        away = math.hypot(x, y)
                        if age > 0 and away < INSIDE + 1:
                            total += shade(x, y, age) * step(
                                INSIDE + 1, INSIDE - 1, away)
                    row.append((*colour, round(255 * thickest * total /
                                               fine ** 2)))
                rows.append(row)
    write_png(path, rows)


# ----------------------------------------------------------------- output

def write_png(path, rows):
    """8 bits, RGB or RGBA, each row with the filter that suits it."""
    deep = len(rows[0][0])
    data, above = bytearray(), bytes(len(rows[0]) * deep)

    def paeth(a, b, c):
        p = a + b - c
        pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
        return a if pa <= pb and pa <= pc else b if pb <= pc else c

    for row in rows:
        line = bytes(v for p in row for v in p)
        left = bytes(deep) + line[:-deep]
        corner = bytes(deep) + above[:-deep]
        tries = [line,
                 bytes((v - a) & 255 for v, a in zip(line, left)),
                 bytes((v - b) & 255 for v, b in zip(line, above)),
                 bytes((v - (a + b) // 2) & 255
                       for v, a, b in zip(line, left, above)),
                 bytes((v - paeth(a, b, c)) & 255
                       for v, a, b, c in zip(line, left, above, corner))]
        best = min(range(5), key=lambda i: sum(min(v, 256 - v)
                                               for v in tries[i]))
        data += bytes([best]) + tries[best]
        above = line

    def chunk(kind, body):
        return (struct.pack(">I", len(body)) + kind + body +
                struct.pack(">I", zlib.crc32(kind + body)))

    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(
            ">IIBBBBB", len(rows[0]), len(rows), 8, 2 if deep == 3 else 6,
            0, 0, 0)) + chunk(b"IDAT", zlib.compress(bytes(data), 9)) +
            chunk(b"IEND", b""))
    print("wrote", path, os.path.getsize(path), flush=True)


def main(assets, what):
    if "sea" in what:
        sea(os.path.join(assets, "ground"), range(1, FRAMES))
    if "sprites" in what:
        sprites(os.path.join(assets, "sprites", "water.png"))


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if not args:
        sys.exit(__doc__)
    main(os.path.abspath(args[0]), args[1:] or ["sea", "sprites"])
