"""Renders the buildings (DESIGN.md "Buildings").

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_buildings.py -- [NAME ...] [--out DIR] [--samples N]
        [--facing S|E|N|W]

NAME is one of VARIANTS (default all) and DIR assets/buildings/. A building
facing another side than the south is turned under the same sun, and its
pictures are called <name>_<side>. For each it writes, all but the awning
opaque:
    <name>_roof.png     from straight above, with all that stands on it
    <name>_wallS.png    and E, N, W: each wall from its front, edge included
    <name>_awning.png   the awnings from above, one row each, wall side up
and prints its line of the table if turned, and its blocks: what the game lifts
off the roof. Uses the vehicles' sky
and sun, from render_vehicle.py, and La Bola's pizza. Buildings never turn, so
the sun stays in the north west. The south and east walls and awnings get some
fill light. Needs Blender 4.3; no numpy, no downloads.
"""

import math
import os
import random
import struct
import sys
import tempfile
import zlib

import bpy
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))


def functions_of(script):
    """A sibling script's definitions, without running it."""
    path = os.path.join(HERE, script)
    scope = {"__file__": path}
    with open(path) as source:
        exec(source.read().rsplit("\nmain()", 1)[0], scope)
    return scope


parts = functions_of("building_parts.py")
vehicle, METRE = parts["vehicle"], parts["METRE"]
Building, rounded, move = (parts[k] for k in ("Building", "rounded", "move"))
bands, ROUND_OUTLINE = parts["bands"], parts["ROUND_OUTLINE"]

ROOF_TEXELS, WALL_TEXELS = 4, 2     # per px
AWNING_CELL = 14                    # px from the wall out
FILL = 1.5                          # strength of the fill light

# The game's table, in px. size: the footprint, which is the collider too.
# radius: of its corners. overhang: how far the roof's edge sticks out, and
# edge: from what height to what height. ridge: how much higher than the edge a
# hip roof's ridge is, and half its length along x. awnings: side (0 south, 1
# east), middle along the wall, width, height at the wall and AWNING_CELL out.
TYPES = {
    "pizzeria": {"size": (140, 120), "floors": 2, "radius": 16, "overhang": 5,
                 "edge": (48, 60), "awnings": ((0, 0, 112, 26, 18),
                                               (1, 0, 60, 26, 18))},
    "house": {"size": (100, 90), "floors": 1, "radius": 9, "overhang": 6,
              "edge": (25, 30), "ridge": (27, 12),
              "awnings": ((0, 0, 24, 25, 21),)},
    "bakery": {"size": (84, 60), "floors": 1, "radius": 12, "overhang": 4,
               "edge": (22, 33), "awnings": ((0, 0, 66, 24, 16),)},
    "office": {"size": (120, 120), "floors": 4, "radius": 30, "overhang": 4,
               "edge": (101, 114), "awnings": ((0, 0, 44, 26, 22),)},
    "warehouse": {"size": (130, 150), "floors": 2, "radius": 9, "overhang": 4,
                  "edge": (49, 59), "awnings": ((0, 0, 118, 43, 34),)},
    "clock": {"size": (120, 110), "floors": 4, "radius": 16, "overhang": 5,
              "edge": (101, 114), "awnings": ((0, 0, 36, 29, 25),)},
    "market": {"size": (180, 150), "floors": 2, "radius": 14, "overhang": 5,
               "edge": (48, 60), "awnings": (
                   (0, 0, 154, 28, 20), (1, 0, 120, 28, 20),
                   (2, 0, 154, 28, 20), (3, 0, 120, 28, 20))},
    "flats": {"size": (120, 60), "floors": 2, "radius": 8, "overhang": 4,
              "edge": (49, 60), "awnings": ((0, -37.5, 21, 26, 22),
                                            (0, 37.5, 21, 26, 22))},
    "plain": {"size": (120, 100), "floors": 3, "radius": 8, "overhang": 5,
              "edge": (75, 87), "awnings": ((0, -12, 24, 26, 21),)},
}


# --- The types. Each takes its materials' names through the variant's swap.

def pizzeria(b):
    deck = b.shell("cream", "red", "red", "deck", 11, 7, 5)
    for side in range(4):
        length = b.wall(side)[1]
        count = 3 if side % 2 else 4
        step = (length - 32) / count
        for i in range(count):
            x = -length / 2 + 16 + step * (i + 0.5)
            b.window(side, x, 31, 12, 14, shutter="green")
            if side == 0 and i == 2:
                b.door(side, x, "teal")
            elif side != 2 or i == 1:
                b.window(side, x, 5, step - 5, 17, "teal",
                         "glow" if side == 0 else "glass", int(side == 0),
                         False)
        b.panel(side, "red", 0, 26.5, length - 30, 2.6, 1.6, 0.8)
    b.awnings((14, 8), ("red", "cream"), 2.6)
    b.box("roof", "red", 0, 0, deck, 122, 102, 0.5, 0.2, radius=10)
    b.box("roof", "deck", 0, 0, deck, 117, 97, 0.9, 0.2, radius=8)
    b.pizza(-14, 14, deck, 39)
    b.sign("PIZZA N' CHEESE", 2, -44, deck + 5, 118, 21, "red", "cream", 24)
    b.block("sign", deck, deck + 9, "red")
    b.chimney(47, 38, deck, 20, 19)
    b.fan(48, 3, deck, 8)
    b.bush(-55, 46, deck, 6)
    b.bush(-56, -22, deck, 5)


def hip_roof(b, tile, ridge):
    """Fat barrel tiles on four slopes."""
    (width, depth), grow = b.row["size"], b.row["overhang"]
    corner, (low, high) = b.row["radius"] + grow, b.row["edge"]
    half_w, half_d = width / 2 + grow, depth / 2 + grow
    rise, end = b.row["ridge"]
    b.frame("roof", "white", rounded(2 * half_w, 2 * half_d, corner),
            rounded(2 * half_w - 10, 2 * half_d - 10, corner - 5), low,
            high - 1, 1.3)
    b.prism("roof", ridge, rounded(2 * half_w - 3, 2 * half_d - 3,
                                   corner - 1.5), high - 3, high - 1)
    pitch, row = 7.2, 9.0
    for front in (True, False):
        run, half = ((half_d, half_w) if front else (half_w - end, half_d))
        columns, rows = int(half * 2 / pitch) * 8, int(run / row) * 9
        for sign in (1, -1):
            points = []
            for i in range(columns + 1):
                across = -half + 2 * half * i / columns
                for j in range(rows + 1):
                    up = j / rows
                    limit = (end + (half_w - end) * (1 - up) if front
                             else half_d * (1 - up))
                    a = max(-limit, min(limit, across))
                    rib = abs(math.cos(math.pi * a / pitch)) ** 0.75
                    step = 1 - (up * int(run / row)) % 1
                    z = high + rise * up + 0.2 + (
                        2.3 * rib + 1.5 * step - 0.8) * (
                        1.0 if abs(across) <= limit + 0.01 else 0.4)
                    x, y = ((a, sign * (run * up - half_d)) if front
                            else (sign * (half_w - run * up), a))
                    # The eaves turn the corner.
                    cx = math.copysign(half_w - corner, x)
                    cy = math.copysign(half_d - corner, y)
                    if abs(x) > abs(cx) and abs(y) > abs(cy):
                        r = math.hypot(x - cx, y - cy)
                        if r > corner:
                            x = cx + (x - cx) * corner / r
                            y = cy + (y - cy) * corner / r
                    points.append((x, y, z))
            b.add("roof", tile, points, bands(columns + 1, rows + 1, False),
                  sharp=70.0)
    top = high + rise
    b.tube("roof", ridge, [(x, 0, top + 0.6) for x in (-end - 1, 0, end + 1)],
           3.4)
    for sx in (1, -1):
        for sy in (1, -1):
            b.tube("roof", ridge, [
                (sx * (end + (half_w - 3 - end) * t), sy * (half_d - 3) * t,
                 high + rise * (1 - t) + 1.0 + 0.6 * (i % 6 == 0))
                for i, t in ((i, i / 36) for i in range(36))], 3.0)
        b.lathe("roof", ridge, [(4.4, -2), (4.6, 1), (3, 3.4), (0.1, 4.4)],
                move(sx * end, 0, top))


def house(b, ornament="dormer"):
    width, depth = b.row["size"]
    low, high = b.row["edge"]
    b.prism("walls", "cream", rounded(width, depth, b.row["radius"]), 0,
            low + 1)
    b.prism("walls", "blue",
            rounded(width + 1.6, depth + 1.6, b.row["radius"] + 0.8), 0, 8,
            bevel=0.7)
    for side in range(4):
        count = 2 if side else 3
        for i in range(count):
            x = (i - (count - 1) / 2) * (b.wall(side)[1] - 26) / count
            if side == 0 and i == 1:
                b.door(side, x, "green")
            else:
                b.window(side, x, 8, 14, 13, shutter="blue",
                         pane="glow" if side == 1 and i else "glass")
    b.awnings((5,), ("white", "blue"), 1.6)
    hip_roof(b, "claytile", "clayridge")
    {"dormer": dormer, "dish": dish, "cupola": cupola}[ornament](b, high)


def dormer(b, high):
    b.chimney(-24, 20, high + 6, 29, 15, pots=2)
    z = high + 5
    b.box("block", "cream", 14, -30, z, 19, 20, 11, 0.8)
    gable = [(-13, z + 9), (0, z + 20), (13, z + 9), (13, z + 7),
             (0, z + 17.6), (-13, z + 7)]
    b.add("block", "claytile", [(x, y, h) for y in (-44, -12)
                                for x, h in gable],
          [tuple(range(6)), tuple(range(6, 12))] + bands(2, 6),
          move(14, 0, 0), bevel=0.8)
    for i in range(5):
        for way in (1, -1):
            b.tube("block", "claytile", [
                (14 + way, -41 + 6.2 * i, z + 19.8),
                (14 + way * 12.6, -41 + 6.2 * i, z + 10)], 1.9, 10)
    b.tube("block", "clayridge", [(14, y, z + 20.4) for y in (-44.5, -12)],
           2.6)
    b.block("dormer", z + 4, z + 20, "cream")


def dish(b, high):
    """A satellite dish and two roof windows."""
    b.chimney(27, 17, high + 6, 27, 15, pots=2)
    x, y, z = -13, -22, high + 14
    b.box("block", "steel", x, y, z - 2, 4, 4, 12, 0.6)
    face = move(x, y, z + 11, 28, 24)
    b.lathe("block", "white", [
        (0.1, 0.0), (6, 0.8), (11, 2.9), (14, 5.2), (14.4, 5.0), (11.5, 2.0),
        (6, -0.4), (0.1, -1.0)], face, 48)
    b.lathe("block", "coral", [(14.6, 4.6), (14.9, 5.3), (14.3, 5.9),
                               (13.7, 5.4)], face, 48, False)
    b.tube("block", "steel", [face @ Vector(p) for p in (
        (0, -12, 4), (0, -6, 9), (0, 0, 11))], 0.9, 8)
    b.lathe("block", "blue", [(0.1, 8.6), (2.2, 9), (2.6, 11), (1.6, 12.6),
                              (0.1, 13)], face, 20)
    b.block("dish", z, z + 15, "white")
    slope = math.degrees(math.atan2(b.row["ridge"][0],
                                    b.row["size"][1] / 2 + b.row["overhang"]))
    for x in (14, 33):
        place = move(x, -34, high + 11.4, 0, slope)
        b.prism("roof", "white", rounded(14, 17, 2), 0, 4.2, place, 0.9)
        b.prism("roof", "glass", rounded(10, 13, 1.2), 3, 4.6, place, 0.2)


def cupola(b, high):
    """A little lookout astride the ridge, with a ball on top."""
    b.chimney(-31, -15, high + 6, 25, 15, pots=2)
    z = high + b.row["ridge"][0] - 8
    b.box("block", "white", 2, 0, z, 25, 25, 17, 1.2, radius=3)
    for turn in range(4):
        a = turn * math.pi / 2
        b.box("block", "glass", 2 + 12.6 * math.cos(a), 12.6 * math.sin(a),
              z + 8, 2 if turn % 2 == 0 else 15, 15 if turn % 2 == 0 else 2,
              7, 0.3)
    b.lathe("block", "green", [
        (22, 0), (22.4, 1.6), (18, 5), (12, 9), (6, 14), (2, 18), (0.1, 18.4)],
        move(2, 0, z + 17, 45), 8)
    b.lathe("block", "yellow", [
        (0.1, 0)] + [(3.6 * math.sin(math.pi * i / 12),
                      3.6 - 3.6 * math.cos(math.pi * i / 12))
                     for i in range(1, 12)] + [(0.1, 7.2)],
        move(2, 0, z + 34), 24)
    b.block("cupola", z, z + 24, "white")


def bakery(b, ornament="pretzel", line="BAKERY"):
    deck = b.shell("butter", "brown", "brown", "cream", 6, 6.5, 5)
    b.window(0, -17, 5.5, 34, 15, "white", "glow", 2, False)
    b.door(0, 20, "brown")
    b.window(1, 0, 7, 24, 13)
    b.window(2, 0, 8, 16, 11)
    b.window(3, 0, 7, 24, 13)
    b.awnings((11,), ("brown", "white"), 2.8)
    {"pretzel": pretzel, "cup": cup, "sweet": sweet, "daisy": daisy,
     "hammer": hammer}[ornament](b, deck)
    b.sign(line, 19, -15, deck + 3, 39, 15, "brown", "white", 20, 1.9)
    b.block("sign", deck, deck + 7, "brown")
    b.fan(22, 9, deck, 7)


def spline(points, steps):
    """A Catmull-Rom curve through the points."""
    points = [Vector(p) for p in points]
    last, path = len(points) - 1, []
    for i in range(last):
        a, b, c, d = (points[max(0, min(last, i + k))] for k in (-1, 0, 1, 2))
        for j in range(steps):
            t = j / steps
            path.append(0.5 * (2 * b + (c - a) * t
                               + (2 * a - 5 * b + 4 * c - d) * t * t
                               + (3 * b - a - 3 * c + d) * t ** 3))
    return path + [points[-1]]


def pretzel(b, deck):
    half = [(-10.5, 6.5, -11.5), (-7, 7, -7), (-1.5, 7.4, 1), (5, 4.5, 7.5),
            (13.5, 3.8, 8.5), (18.5, 3.6, 1.5), (16.5, 3.6, -8.5),
            (8, 3.6, -14.6), (0, 3.6, -16)]
    points = [(x, y, z) for x, z, y in half]
    points += [(-x, y, z if i else 3.4) for i, (x, y, z) in
               enumerate(reversed(points[:-1]))]
    path = [Vector((-17.5 + 1.08 * x, -1.12 * (y + 3.5), deck + z))
            for x, y, z in spline(points, 8)]

    def thickness(t):
        return 1.6 + 3.0 * math.sin(math.pi * (0.06 + 0.88 * t)) ** 0.8

    b.tube("block", "dough", path, thickness, 18)
    rng = random.Random(5)
    for i in range(6, len(path) - 6, 3):
        r = thickness(i / (len(path) - 1))
        along = path[i + 1] - path[i]
        side = Vector((-along.y, along.x, 0)).normalized()
        off = side * rng.uniform(-0.5, 0.5) * r
        b.box("block", "salt", path[i].x + off.x, path[i].y + off.y,
              path[i].z + math.sqrt(r * r - off.length_squared) - 0.4, 1.7,
              1.7, 1.3, 0.3, rng.uniform(0, 90))
    b.block("pretzel", deck, deck + 9, "dough")


def cup(b, deck):
    """A giant coffee with a heart in the foam, and two biscuits."""
    place = move(-18, 1, deck)
    b.lathe("block", "brown", [
        (0.1, 0), (12, 0), (21, 2.2), (22, 3), (21.6, 3.8), (13, 2), (0.1, 2)],
        place, 64)
    b.block("saucer", deck, deck + 4, "brown")
    b.lathe("block", "white", [
        (8, 2), (11.5, 5), (14, 11), (14.8, 16), (14.2, 16.8), (13.3, 16),
        (12.6, 13)], place, 64)
    b.lathe("block", "coffee", [(13.2, 14.2), (0.1, 14.4)], place, 64)
    heart = []
    for i in range(40):
        t = 2 * math.pi * i / 40
        heart.append((0.52 * 16 * math.sin(t) ** 3,
                      0.52 * (13 * math.cos(t) - 5 * math.cos(2 * t)
                              - 2 * math.cos(3 * t) - math.cos(4 * t))))
    b.prism("block", "foam", heart, 14.2, 15.0, place @ move(0, 0, 0, 25),
            0.25)
    b.tube("block", "white", [
        place @ Vector((-13 - 8 * math.sin(a), -6 + 7 * math.cos(a) - 1, 11))
        for a in (math.pi * i / 14 for i in range(15))], 2.1)
    b.block("cup", deck + 3, deck + 17, "white")


def sweet(b, deck):
    """A giant wrapped sweet with a swirl."""
    place = move(-17, 1, deck + 9, 24)
    count, rows = 96, 13
    for way in (1, -1):          # the twisted ends of the wrapper
        points = []
        for i in range(8):
            t = i / 7
            for j in range(48):
                a = 2 * math.pi * j / 48
                r = 2.2 + 9.5 * t ** 1.3
                r *= 1 + 0.16 * t * math.cos(8 * a)
                points.append((way * (11 + 11.5 * t), r * math.cos(a),
                               0.55 * r * math.sin(a)))
        b.add("block", "blush", points, bands(8, 48), place, 60.0)
        b.block("wrapper", deck + 5, deck + 13)
    for colour in range(2):
        for petal in range(6):
            points = []
            for i in range(rows):
                r = 13.5 * math.sin(math.pi / 2 * (i / (rows - 1)))
                z = 7.5 * math.cos(math.pi / 2 * (i / (rows - 1)))
                for j in range(count // 12 + 1):
                    a = (2 * math.pi * ((2 * petal + colour) / 12
                                        + j / count) + 0.095 * r)
                    points.append((r * math.cos(a), r * math.sin(a), z))
            b.add("block", ("raspberry", "white")[colour], points,
                  bands(rows, count // 12 + 1, False), place, 60.0)
    b.lathe("block", "raspberry", [(13.5, 0), (12, -4), (7, -7), (0.1, -8)],
            place, 48)
    b.block("sweet", deck + 2, deck + 15, "raspberry")


def office(b, ornament="pencil"):
    deck = b.shell("white", "teal", "teal", "stone", 12, 8, 6)
    (width, depth), radius = b.row["size"], b.row["radius"]
    for floor in range(4):              # ribbons of glass turn the corners
        low = 27 * floor + (9 if floor else 13)
        high = low + (13.5 if floor else 12)
        b.frame("walls", "glass", rounded(width + 1, depth + 1, radius + 0.5),
                rounded(width - 6, depth - 6, radius - 3), low, high)
        for z in (low - 1.6, high - 0.4):
            b.frame("walls", "slate" if floor else "teal",
                    rounded(width + 4, depth + 4, radius + 2),
                    rounded(width - 4, depth - 4, radius - 2), z, z + 2.2,
                    0.8, 2)
        for side in range(4):
            for i in range(6):
                b.panel(side, "white", 12 * i - 30, low, 1.8, high - low, 1.8,
                        0.3, 0.4)
    b.panel(0, "teal", 0, 0, 34, 25, 4, 1.4, 4)
    b.panel(0, "glow", 0, 0, 24, 19, 4.6, 0.3, 2)
    b.panel(0, "chrome", 0, 0, 1.4, 19, 5.4, 0.3, 0.4)
    b.awnings((6,), ("teal", "white"), 1.8)
    b.box("roof", "white", 0, 0, deck, 101, 101, 0.5, 0.2, radius=22)
    b.box("roof", "stone", 0, 0, deck, 97, 97, 0.9, 0.2, radius=20)
    {"pencil": pencil, "clip": clip, "calculator": calculator}[ornament](
        b, deck)
    b.fan(-30, 32, deck, 10)
    b.fan(-3, 38, deck, 8)
    b.skylight(32, -33, deck, 14)


def pencil(b, deck):
    place = move(0, -4, deck + 12, 33) @ Matrix.Rotation(math.pi / 2, 4, "Y")
    r = 9.5

    def piece(name, low, high, r0, r1, sides=32, sharp=50.0):
        points = [(q * math.cos(2 * math.pi * i / sides),
                   q * math.sin(2 * math.pi * i / sides), z)
                  for z, q in ((low, r0), (high, r1)) for i in range(sides)]
        b.add("block", name, points, [
            tuple(range(sides)), tuple(range(sides, 2 * sides))]
            + bands(2, sides), place, sharp, 0.5 if sides == 6 else 0.0)

    piece("yellow", -32, 28, r, r, 6, 20.0)
    piece("wood", 28, 43, r * 0.97, 3.1, 24, 60.0)
    piece("dark", 43, 48, 3.1, 0.5, 24, 60.0)
    piece("chrome", -41, -32, r * 0.97, r * 0.97)
    piece("rubber", -52, -41, r * 0.86, r * 0.9)
    for z in (-39, -36.5, -34):
        piece("steel", z - 0.7, z + 0.7, r * 1.04, r * 1.04)
    for along in (-20, 18):
        at = place @ Vector((0, 0, along))
        b.box("block", "teal", at.x, at.y, deck, 9, 26, 7, 1.2, 33, 2)
    b.block("pencil", deck + 3, deck + 21, "yellow")


def clip(b, deck):
    """A giant paper clip."""
    place, z = move(-1, -5, deck + 6, 33), 0.0

    def bend(x, y, r, start):
        return [(x + r * math.cos(a), y + r * math.sin(a), z)
                for a in (math.radians(start + 180 * i / 14)
                          for i in range(15))]

    path = ([(-20, 13.5, z), (0, 13.5, z), (22, 13.5, z)]
            + [(x, -y, z) for x, y, _ in bend(27, 0, 13.5, -90)][1:]
            + [(0, -13.5, z), (-26, -13.5, z)]
            + [(-2 * 29 - x, y, z)
               for x, y, _ in bend(-29, -3.5, 10, -90)][1:]
            + [(0, 6.5, z), (14, 6.5, z)]
            + [(x, -y, z) for x, y, _ in bend(15, 0, 6.5, -90)][1:]
            + [(0, -6.5, z), (-20, -6.5, z)])
    b.tube("block", "blue", [place @ Vector(p) for p in path], 2.7)
    for x in (-24, 26):
        at = place @ Vector((x, 0, 0))
        b.box("block", "steel", at.x, at.y, deck, 6, 34, 4, 0.8, 33, 1)
    b.block("clip", deck, deck + 9, "blue")


def calculator(b, deck):
    """A giant desk calculator, its lit screen to the north."""
    place = move(-15, -14, deck, 14)
    b.prism("block", "cream", rounded(49, 62, 7), 0, 11, place, 2.4)
    b.prism("block", "navy", rounded(43, 16, 3), 10, 12.6,
            place @ move(0, 19.5, 0), 0.8)
    b.prism("block", "glow", rounded(37, 10.5, 1.5), 12, 13,
            place @ move(0, 19.5, 0), 0.2)
    b.text("block", "dark", "3.1416", place @ move(1, 19.5, 12.8), 7, 34)
    for row in range(4):
        for column in range(4):
            name = ("orange" if column == 3 else
                    "coral" if row == 0 and column == 0 else "slate")
            b.prism("block", name, rounded(8.4, 7.4, 2.4), 10, 14.2,
                    place @ move(-16 + 10.7 * column, 4.5 - 9.8 * row, 0),
                    1.1)
    b.block("calculator", deck, deck + 13, "cream")


def warehouse(b, ornament="parcel", line="STORAGE"):
    deck = b.shell("sheet", "orange", "orange", "stone", 9, 6, 5)
    for side in range(4):
        length = b.wall(side)[1]
        for i in range(int((length - 24) / 5)):     # corrugated sheet
            b.panel(side, "sheet", 14 + 5 * i - length / 2, 9, 2.4, 40, 1.4,
                    0.8, 0.8)
    for x in (-38, 0, 38):                          # shutters, one open
        b.panel(0, "white", x, 0, 30, 34, 2.4, 0.8, 1.5)
        b.panel(0, "steel" if x else "glow", x, 0, 25, 31, 2.8, 0.2, 0.6)
        for k in range(7 if x else 0):
            b.panel(0, "steel", x, 1 + 4.2 * k, 25, 3.2, 3.6, 0.9, 0.5)
    for side in (1, 2, 3):
        for x in (-40, 0, 40):
            b.window(side, x, 32, 22, 11, bars=2, sill=False)
    b.awnings((7,), ("orange", "white"), 1.0)
    barrel_roof(b, deck)
    {"parcel": parcel, "drums": drums, "tyre": tyre}[ornament](b, deck)
    b.sign(line, -20, -53, deck + 4, 66, 20, "orange", "white", 22)
    b.block("sign", deck, deck + 8, "orange")


def barrel_roof(b, deck):
    """Fat ribs over an arch, with four roof lights."""
    half, length, middle, rise = 53.0, 98.0, 18.0, 16.0
    points, columns, lines = [], 49, int(2 * length) + 1
    for i in range(lines):
        y = i / 2 - length / 2
        rib = 1.3 * abs(math.sin(math.pi * y / 7.0)) ** 0.6
        for j in range(columns):
            a = math.pi * j / (columns - 1)
            points.append((-(half + 0.6 * rib) * math.cos(a), middle + y,
                           deck + (rise + rib) * math.sin(a) ** 0.8))
    b.add("block", "rust", points, bands(lines, columns, False), sharp=80.0)
    for end in (-length / 2, length / 2):           # white rims close it
        points = [(-(half + 1.6) * math.cos(math.pi * j / 32),
                   middle + end + way,
                   deck + top * (rise + 2.4) * math.sin(math.pi * j / 32)
                   ** 0.8)
                  for way, top in ((-1.6, 1), (1.6, 1), (1.6, 0), (-1.6, 0))
                  for j in range(33)]
        b.add("block", "white", points, bands(4, 33, False)
              + [(99 + j, 100 + j, 1 + j, j) for j in range(32)])
    for y in (0, 36):
        for x in (-22, 22):
            place = (move(x, y, deck + 17 * math.sqrt(1 - (x / half) ** 2))
                     @ Matrix.Rotation(math.radians(0.45 * x), 4, "Y"))
            b.prism("block", "white", rounded(17, 24, 2.5), -3, 2.6, place,
                    0.9)
            b.prism("block", "glass", rounded(13, 20, 1.5), 1, 3, place, 0.2)
    b.slopes("vault", "rust", *(
        (round(deck + 17 * math.sin(a) ** 0.8, 1), 2 * half * math.cos(a),
         length + 2.5, 0, middle)
        for a in (math.radians(d) for d in (0, 14, 28, 43, 58, 73))))


def parcel(b, deck):
    """A giant parcel."""
    place = move(36, -52, deck, 12)
    b.prism("block", "card", rounded(34, 26, 1), 0, 17, place, 0.8)
    b.prism("block", "tape", rounded(34.6, 6, 0.4), 0, 17.4, place, 0.2)
    b.prism("block", "white", rounded(9, 7, 0.6, at=(-9, -7.4)), 17, 17.7,
            place, 0.1)
    for path in (((6, 7), (13, 7)), ((10.5, 4.6), (13, 7), (10.5, 9.4))):
        b.tube("block", "melon", [place @ Vector((x, y, 17.5))
                                  for x, y in path], 0.7, 8)
    b.block("parcel", deck, deck + 17, "card")


def drums(b, deck):
    """Three oil drums."""
    for x, y, name in ((27, -46, "yellow"), (44.5, -47, "coral"),
                       (35, -61, "blue")):
        place = move(x, y, deck, x)
        r = 7.8
        b.lathe("block", name, [
            (r, 0), (r, 5.4), (r + 0.7, 6), (r, 6.6), (r, 11.4),
            (r + 0.7, 12), (r, 12.6), (r, 17), (r + 0.6, 17.8), (r, 18.6),
            (r - 0.9, 18.4), (r - 1.1, 17.2), (0.1, 17.2)], place, 40)
        b.lathe("block", "chrome", [(1.9, 17), (1.8, 18.2), (0.1, 18.4)],
                place @ move(3.6, 1, 0), 16)
        b.lathe("block", "chrome", [(1.1, 17), (1, 18), (0.1, 18.1)],
                place @ move(-4, -1.6, 0), 16)
        b.block("drum", deck, deck + 18, name)


def tyre(b, deck):
    """A giant tyre lying on its side."""
    place = move(36, -51.5, deck)
    b.lathe("block", "tyre", [
        (9, 1), (11, 0), (15.4, 1), (16.6, 3), (16.6, 9), (15.4, 11),
        (11.4, 12), (9.2, 11), (8.6, 9)], place, 72, False)
    for i in range(30):                             # the tread
        turn = place @ Matrix.Rotation(math.pi * i / 15, 4, "Z")
        b.prism("block", "tyre", rounded(3.4, 1.9, 0.5, at=(15.9, 0)), 1.6,
                10.8, turn, 0.4)
    b.tube("block", "salt", [
        place @ Vector((12.9 * math.cos(math.pi * i / 32),
                        12.9 * math.sin(math.pi * i / 32), 11.4))
        for i in range(65)], 0.8, 8)
    b.lathe("block", "chrome", [
        (9, 3), (9, 9.4), (8.2, 9.8), (7.4, 7), (3.6, 7), (3, 10),
        (0.1, 10.6)], place, 48)
    for i in range(5):
        a = 2 * math.pi * i / 5
        b.lathe("block", "dark", [(1.3, 7), (1.2, 7.4), (0.1, 7.5)],
                place @ move(5.6 * math.cos(a), 5.6 * math.sin(a), 0), 16)
    b.block("tyre", deck, deck + 11, "tyre")


def clock(b):
    deck = b.shell("limestone", "copper", "copper", "cream", 10, 7, 6)
    for side in range(4):
        length = b.wall(side)[1]
        for floor in range(4):
            for i in range(4):
                if floor or side or i in (0, 3):
                    b.window(side, (i - 1.5) * (length - 24) / 4,
                             27 * floor + (11 if floor else 10), 11,
                             14 if floor else 13, "white",
                             "glow" if (i + 2 * floor + side) % 5 == 0
                             else "glass", 1, floor > 0)
            if floor:
                b.panel(side, "white", 0, 27 * floor + 2, length - 20, 3, 2.6,
                        0.9, 1)
    b.panel(0, "copper", 0, 0, 27, 26, 3.6, 1.2, 4)
    b.panel(0, "glow", 0, 0, 19, 20, 4.2, 0.3, 3)
    b.awnings((5,), ("copper", "cream"), 1.8)
    b.box("roof", "copper", 0, 0, deck, 103, 93, 0.5, 0.2, radius=9)
    b.box("roof", "cream", 0, 0, deck, 99, 89, 0.9, 0.2, radius=7)
    alarm_clock(b, deck)
    for x in (47, -47):
        b.bush(x, -44, deck, 6)


def alarm_clock(b, deck):
    """A giant alarm clock on its back. Round, so its rim has more points."""
    place = move(0, -5, deck)
    for way in (1, -1):
        a = math.radians(90 - way * 38)
        bell = place @ move(44 * math.cos(a), 44 * math.sin(a), 1)
        b.lathe("block", "brass", [
            (10.5, 0), (13, 2), (13.4, 4), (12, 9), (8, 13), (3, 15),
            (0.1, 15.3)], bell, 40)
        b.lathe("block", "copper", [(3, 14.6), (3, 17), (0.1, 17.8)], bell, 20)
        b.block("bell", deck, deck + 15, "brass")
    b.lathe("block", "coral", [
        (34, 0), (38.5, 3), (39, 9), (38, 14), (35.5, 16.4), (33, 16),
        (32, 13)], place, 72)
    b.lathe("block", "white", [(32.4, 13), (0.1, 13.2)], place, 72)
    b.tube("block", "brass", [
        place @ Vector((33 * math.cos(math.pi * i / 32),
                        33 * math.sin(math.pi * i / 32), 15.4))
        for i in range(65)], 1.0, 8)
    for i in range(12):
        wide, deep, far = (8, 3.4, 26) if i % 3 == 0 else (5, 2, 27.5)
        b.prism("block", "dark", rounded(wide, deep, 0.6), 13, 14,
                place @ Matrix.Rotation(math.pi * i / 6, 4, "Z")
                @ move(far, 0, 0), 0.2)
    for turn, length, wide, name in ((148, 17, 4.2, "navy"),
                                     (30, 24, 3.2, "navy"),
                                     (-80, 25, 1.3, "coral")):
        b.prism("block", name, rounded(length + 5, wide, 0.45 * wide, 5,
                                       (length / 2 - 2.5, 0)), 14, 15.4,
                place @ Matrix.Rotation(math.radians(turn), 4, "Z"), 0.4)
    b.lathe("block", "brass", [(3.6, 14), (3.4, 16.4), (0.1, 17.4)], place, 24)
    b.block("clock", deck, deck + 16, "coral", ROUND_OUTLINE)


def market(b):
    deck = b.shell("brick", "green", "green", "deck", 10, 7, 5)
    for side in range(4):
        length = b.wall(side)[1]
        count = 5 if side % 2 else 6
        for i in range(count):
            x = (i - (count - 1) / 2) * (length - 26) / count
            b.window(side, x, 33, 15, 14, "white",
                     "glow" if (i + side) % 3 == 0 else "glass", 2)
            b.panel(side, "white", x, 0, 20, 24, 1.6, 0.6, 2)
            b.panel(side, "glow", x, 0, 16.5, 22, 2.0, 0.2, 1)
            for k, fruit in enumerate(("lime", "orange", "melon")):
                b.panel(side, fruit, x - 5.2 + 5.2 * k, 5, 4.4, 3.4, 4.4, 1.0,
                        1.6)
            b.panel(side, "wood", x, 0, 17, 6, 4.0, 0.5, 0.6)
        b.panel(side, "cream", 0, 28, length - 26, 3, 2, 0.8, 1)
    b.awnings((18, 12, 18, 12), ("green", "white"), 2.6)
    glass_hall(b, deck)
    for i, fruit in enumerate(("orange", "lime", "aubergine")):
        fruit_crate(b, move(42 * i - 57, -21, deck, (8, -6, 5)[i]), deck,
                    fruit)
    watermelon(b, deck)
    b.sign("MARKET", 0, -56, deck + 5, 100, 22, "green", "cream", 24)
    b.block("sign", deck, deck + 9, "green")


def glass_hall(b, deck):
    """A long roof of glass and white bars."""
    half, wide, middle, eaves, ridge = 74, 27, 34, 6, 22
    for way in (1, -1):
        def slope(x, t, over=0.4):
            """Up the slope from the eaves, 0 to 1."""
            return (x, middle + way * wide * (1 - t),
                    deck + eaves + (ridge - eaves) * t + over)

        b.add("block", "glass", [slope(x, t, 0) for t in (0, 1)
                                 for x in (-half, half)], [(0, 1, 3, 2)])
        for i in range(13):
            b.tube("block", "white", [slope(half * (i / 6 - 1), t)
                                      for t in (0, 0.5, 1)], 1.1, 8)
        for t, r in ((0, 1.7), (0.5, 0.9)):
            b.tube("block", "white", [slope(x, t) for x in (-75, 0, 75)], r, 8)
        b.box("block", "green", 0, middle + way * wide, deck, 152, 4, eaves,
              0.8)
        b.add("block", "white", [
            (75 * way, middle + y, deck + z) for y, z in (
                (-wide, 0), (wide, 0), (wide, eaves), (0, ridge),
                (-wide, eaves))], [(0, 1, 2, 3, 4)])
    b.tube("block", "green", [(x, middle, deck + ridge + 1)
                              for x in (-77, 0, 77)], 2.6)
    b.slopes("hall", "green", *(
        (deck + z, length, depth, 0, middle) for z, length, depth in (
            (0, 150, 58), (eaves + 1, 150, 58), (ridge + 2, 154, 6))))


def fruit_crate(b, place, z, fruit):
    width, depth = 38, 28
    for h in (1, 5.4, 9.8):
        for way in (1, -1):
            b.prism("block", "wood", rounded(width, 1.6, 0.4), h, h + 3.6,
                    place @ move(0, way * depth / 2, 0), 0.4)
            b.prism("block", "wood", rounded(1.6, depth, 0.4), h, h + 3.6,
                    place @ move(way * width / 2, 0, 0), 0.4)
    b.prism("block", "plank", rounded(width, depth, 0.4), 0, 5, place)
    for sx in (1, -1):
        for sy in (1, -1):
            b.prism("block", "plank", rounded(3.4, 3.4, 0.5), 0, 15, place
                    @ move(sx * (width / 2 - 1.6), sy * (depth / 2 - 1.6), 0),
                    0.4)
    rows = (-8, 0, 8) if fruit == "aubergine" else (-5.7, 5.7)
    for x in (-11.4, 0, 11.4):
        for y in rows:
            b.ball("block", fruit, place @ move(x, y, 10.5), 5.4)
            b.lathe("block", "leaf", [(1.5, 0), (1.4, 1), (0.1, 1.6)],
                    place @ move(x, y, 15.3), 8)
    b.block("fruit", z, z + 15, "wood")


def watermelon(b, deck):
    """Half of one, cut side up."""
    place = move(68, -21, deck)
    for name, profile in (
            ("green", [(0.1, 0), (10, 2), (16, 8), (17.6, 15), (17, 15.6)]),
            ("salt", [(17.2, 15.2), (0.1, 15.3)]),
            ("melon", [(15, 15.2), (14, 16.2), (0.1, 16.4)])):
        b.lathe("block", name, profile, place, 48)
    for ring, count in ((5, 6), (10, 11)):
        for i in range(count):
            a = 2 * math.pi * i / count + ring
            b.lathe("block", "dark", [(1.0, 0), (0.7, 0.6), (0.1, 0.7)], place
                    @ move(ring * math.cos(a), ring * math.sin(a), 16.2), 8)
    b.block("melon", deck, deck + 16, "green")


def flats(b):
    deck = b.shell("coral", "cream", "cream", "terrace", 8, 5.5, 6)
    for side in range(4):
        count = 1 if side % 2 else 4
        for i in range(count):
            x = (i - (count - 1) / 2) * 25
            for floor in range(2):
                if side == 0 and floor == 0 and i in (0, 3):
                    b.door(side, x, "teal")
                else:
                    b.window(side, x, 27 * floor + 9, 13, 14, "white",
                             "glow" if (i + floor + side) % 3 == 0
                             else "glass")
            if side == 0:                           # a balcony
                b.panel(side, "white", x, 33, 19, 2, 6.0, 0.5, 0.8)
                for k in range(6):
                    b.panel(side, "teal", x - 8 + 3.2 * k, 34, 1.2, 7, 6.0,
                            0.3, 0.4)
    b.awnings((3, 3), ("teal", "white"), 1.4)
    laundry(b, deck)
    b.lathe("block", "tank", [
        (9.4, 0), (10, 1), (10, 5), (9.4, 5.6), (10, 6.2), (10, 11), (9, 14),
        (5, 16.4), (4.6, 18), (0.1, 18.4)], move(43, 13, deck), 40)
    b.block("tank", deck, deck + 18, "slate")
    parasol(b, move(24, -8, deck))
    b.block("parasol", deck + 9, deck + 14, "teal")
    b.stairs(21, 17, deck, 17, 14, "coral", "white")
    for x in (-50, -39, 48):
        b.bush(x, -17, deck, 5)
    for x, name in ((-14, "sky"), (-2, "melon")):   # deck chairs
        place = move(x, -14, deck, 8)
        b.prism("block", "wood", rounded(7.5, 16, 1), 2, 3.4, place, 0.4)
        b.prism("block", name, rounded(6, 14, 1), 3.2, 4.6, place, 0.6)
        b.block("chair", deck, deck + 4, "wood")


def laundry(b, deck):
    """Two lines of it, blown towards the street."""
    lines = ((4, ((12, "white"), (8, "sky"), (12, "butter"), (6, "melon"))),
             (18, ((7, "melon"), (13, "sky"), (7, "lime"), (12, "white"))))
    for y, clothes in lines:
        for x in (-46, 6):
            b.tube("block", "white", [(x, y, deck + z) for z in (0, 6, 11)],
                   0.9, 8)
        b.tube("block", "white", [
            (-46 + 52 * i / 12, y,
             deck + 11 - 1.5 * math.sin(math.pi * i / 12))
            for i in range(13)], 0.35, 6)
        for i, (wide, name) in enumerate(clothes):
            points = [(12.6 * i - 38.5 + wide * (u / 6 - 0.5),
                       y - 5.6 * math.sin(1.5 * v)
                       + 0.7 * math.sin(1.7 * u + i),
                       deck + 10 - 5.6 * (1 - math.cos(1.5 * v))
                       + 0.5 * math.sin(2.1 * u + 3 * v))
                      for v in (0, 0.25, 0.5, 0.75, 1) for u in range(7)]
            cloth = b.add("block", name, points, bands(5, 7, False),
                          sharp=80.0)
            cloth.modifiers.new("thick", "SOLIDIFY").thickness = 0.06
    b.block("laundry", deck, deck + 9, "white")


def parasol(b, place):
    for i in range(8):
        points = []
        for r in (0.2, 5, 10, 14):
            for j in range(7):
                a = math.pi / 4 * (i + j / 6)
                points.append((r * math.cos(a), r * math.sin(a),
                               15 - 5 * (r / 14) ** 1.6))
        b.add("block", ("teal", "white")[i % 2], points, bands(4, 7, False),
              place, 60.0)
    b.ball("block", "coral", place @ move(0, 0, 15.6), 1.8)


def daisy(b, deck):
    place = move(-18, 1, deck)
    for k in range(12):
        points = []
        for i in range(9):
            t = i / 8
            wide = 5.4 * math.sin(math.pi * min(1, 0.12 + 0.86 * t)) ** 0.7
            for j in range(7):
                q = j / 3 - 1
                points.append((5 + 15.5 * t, wide * q,
                               7.6 + 2.6 * math.sin(math.pi * t) - 1.6 * q * q
                               + (0.35 if k % 2 else 0)))
        petal = b.add("block", "white", points, bands(9, 7, False), place
                      @ Matrix.Rotation(math.pi * k / 6, 4, "Z"), 80.0)
        petal.modifiers.new("thick", "SOLIDIFY").thickness = 0.07
    b.lathe("block", "yellow", [(7.4, 7), (7.6, 9), (6, 12), (3, 13.4),
                                (0.1, 13.8)], place, 40)
    for i in range(40):
        r, a = 6.6 * math.sqrt((i + 0.5) / 40), 2.4 * i
        b.lathe("block", "orange", [(0.7, 0), (0.5, 0.7), (0.1, 0.9)], place
                @ move(r * math.cos(a), r * math.sin(a), 13.8 - 0.07 * r * r),
                8)
    for turn in (0.6, 3.6):
        points = [(18 * t, 5.5 * math.sin(math.pi * t) * q,
                   2 + 1.5 * math.sin(math.pi * t))
                  for t in (i / 8 for i in range(9))
                  for q in (-1, -0.4, 0.4, 1)]
        b.add("block", "leaf", points, bands(9, 4, False), place
              @ Matrix.Rotation(turn, 4, "Z") @ move(6, 0, 0), 80.0)
    b.block("daisy", deck, deck + 10, "white")


def hammer(b, deck):
    """A claw hammer and two nuts."""
    place = move(-17, 1, deck + 6, 38)
    b.tube("block", "orange", [place @ Vector((x, 0, 0))
                               for x in (-23, -12, -2)],
           lambda t: 3.6 - 0.7 * t)
    b.tube("block", "wood", [place @ Vector((x, 0, 0)) for x in (-3, 5, 12)],
           2.6)
    b.block("handle", deck + 1, deck + 10, "orange")
    b.lathe("block", "steel", [
        (4.4, -15), (5.4, -14), (5.4, -9), (3.9, -7.6), (4.8, -5), (4.8, 5),
        (3.8, 7), (2.4, 9)],
        place @ move(13, 0, 0) @ Matrix.Rotation(-math.pi / 2, 4, "X"), 32)
    for way in (1, -1):
        b.tube("block", "steel", [
            place @ Vector((13 - 6 * t * t + way * (1.4 + 2.2 * t),
                            -6 - 11 * t, 0))
            for t in (0, 0.25, 0.5, 0.75, 1)], lambda t: 2.3 - 1.5 * t, 10)
    b.block("head", deck + 1, deck + 12, "steel")
    for x, y, r in ((-36, 14, 4.6), (4, 17, 3.8)):
        b.frame("block", "chrome", *(
            [(x + q * r * math.cos(math.pi * i / 3),
              y + q * r * math.sin(math.pi * i / 3)) for i in range(6)]
            for q in (1, 0.5)), deck, deck + 3.4, 0.4)
        b.block("nut", deck, deck + 3.4, "steel")


def plain(b, ornament="tower"):
    """For a building with no kind."""
    deck = b.shell("brick", "limestone", "limestone", "stone", 11, 6.5, 6)
    for side in range(4):
        length = b.wall(side)[1]
        count = 3 if side % 2 else 4
        for floor in range(3):
            for i in range(count):
                x = (i - (count - 1) / 2) * (length - 22) / count
                if side == 0 and floor == 0 and i == 1:
                    b.door(side, x, "green")
                else:
                    b.window(side, x, 27 * floor + 9, 13, 14, "white",
                             "glow" if (2 * i + floor + side) % 5 == 0
                             else "glass")
            if floor:
                b.panel(side, "limestone", 0, 27 * floor + 0.5, length - 20,
                        2.8, 2, 0.8, 1)
    b.awnings((4,), ("green", "cream"), 1.8)
    {"tower": tower, "pool": pool, "court": court}[ornament](b, deck)
    b.fan(34, 26, deck, 9)
    b.stairs(32, -8, deck, 24, 18, "brick", "limestone")


def garden(b, deck):
    """Three beds of vegetables."""
    for k, plants in enumerate((("leaf",), ("lime",), ("leaf", "melon"))):
        x = 19 * k - 38
        b.box("block", "plank", x, -27, deck, 16, 22, 5, 0.6)
        b.box("block", "soil", x, -27, deck + 4, 13.4, 19.4, 1.4, 0.2)
        for i in range(3):
            for j in range(4):
                b.ball("block", plants[(i + j) % len(plants)],
                       move(x - 4 + 4 * i, 5 * j - 34.5, deck + 6.4), 2.0, 10)
        b.block("bed", deck, deck + 7, "plank")


def tower(b, deck):
    """A wooden water tower, over the kitchen garden."""
    x, y = -24, 14
    for sx in (1, -1):
        for sy in (1, -1):
            b.tube("block", "steel", [
                (x + sx * r, y + sy * r, deck + z)
                for r, z in ((13, 0), (12, 5), (11, 10))], 1.3, 8)
    place = move(x, y, deck)
    b.lathe("block", "plank", [(17.6, 9), (18.6, 10), (18.6, 26), (17, 27)],
            place, 48)
    for i in range(24):
        b.prism("block", "plank", rounded(2.2, 3.6, 0.01, 1, (18.4, 0)), 9, 26,
                place @ Matrix.Rotation(math.pi * i / 12, 4, "Z"), 0.5)
    b.block("tower", deck + 9, deck + 26, "plank")
    b.lathe("block", "sheet", [
        (21.5, 25.6), (21.8, 26.6), (14, 32), (6, 37), (2, 39), (0.1, 39.4)],
        place, 12)
    b.ball("block", "brass", place @ move(0, 0, 40.6), 2.2)
    b.block("hat", deck + 26, deck + 36, "sheet")
    garden(b, deck)


def pool(b, deck):
    """A rooftop pool with a rubber ring, over the kitchen garden."""
    x, y = -20, 16
    b.frame("block", "white", rounded(66, 42, 13, at=(x, y)),
            rounded(56, 32, 8, at=(x, y)), deck, deck + 7, 1.8)
    b.prism("block", "water", rounded(58, 34, 9, at=(x, y)), deck, deck + 4)
    for k in range(3):                              # ripples of light
        b.tube("block", "sky", [
            (x - 22 + 3 * i, y - 9 + 8 * k + 1.3 * math.sin(1.2 * i + k),
             deck + 3.8) for i in range(15)], 0.5, 6)
    ring = move(x - 13, y + 1, deck + 5)
    for i in range(8):
        b.tube("block", ("melon", "salt")[i % 2], [
            ring @ Vector((6.6 * math.cos(a), 6.6 * math.sin(a), 0))
            for a in (math.pi / 4 * (i + j / 6) for j in range(7))], 2.7, 12)
    for way in (-1, 1):                             # the ladder
        b.tube("block", "chrome", [
            (x + 33 - 9 * t, y + 4 * way,
             deck + 6 + 5 * math.sin(math.pi * t))
            for t in (i / 10 for i in range(11))], 0.9, 10)
    lilo = move(x + 9, y - 4, deck + 4, -24)
    for i in range(4):
        b.prism("block", ("yellow", "orange")[i % 2],
                rounded(22, 3.4, 1.6, at=(0, 3.2 * i - 4.8)), 0, 2.6, lilo,
                1.1)
    b.block("pool", deck, deck + 7, "white")
    garden(b, deck)


def court(b, deck):
    """A basketball court with a giant ball."""
    x, y, wide, long = -20, 0, 62, 76
    b.box("roof", "coral", x, y, deck, wide + 6, long + 4, 0.5, 0.2, radius=3)
    b.box("roof", "salt", x, y, deck, wide, long - 2, 0.7, 0.1, radius=1)
    b.box("roof", "coral", x, y, deck, wide - 2.6, long - 4.6, 0.9, 0.1)
    b.box("roof", "salt", x, y + 26.5, deck, 25, 21, 1.1, 0.1)
    b.box("roof", "slate", x, y + 27.1, deck, 22.4, 19.6, 1.3, 0.1)
    b.add("roof", "salt", [
        (x + r * math.cos(math.pi * i / 24), y + 36 - r
         * math.sin(math.pi * i / 24), deck + 1.1)
        for r in (28.3, 27) for i in range(25)], bands(2, 25, False))
    b.box("block", "steel", x, y + 37, deck, 3, 3, 21, 0.6)
    b.box("block", "white", x, y + 34, deck + 14, 24, 2.6, 12, 0.8)
    b.tube("block", "orange", [
        (x + 4.8 * math.cos(math.pi * i / 12),
         y + 27.6 + 4.8 * math.sin(math.pi * i / 12), deck + 17)
        for i in range(25)], 0.9, 8)
    b.block("hoop", deck + 14, deck + 22, "white")
    ball = move(x + 6, y - 17, deck + 13, 25, 35)
    b.ball("block", "orange", ball, 13, 48)
    for turn in (None, 0, 90):
        lie = (Matrix() if turn is None else
               Matrix.Rotation(math.radians(turn), 4, "Z")
               @ Matrix.Rotation(math.pi / 2, 4, "X"))
        b.tube("block", "dark", [
            ball @ lie @ Vector((12.9 * math.cos(math.pi * i / 32),
                                 12.9 * math.sin(math.pi * i / 32), 0))
            for i in range(65)], 0.55, 8)
    for way in (1, -1):
        b.tube("block", "dark", [
            ball @ (Vector((way * (8 + 2.2 * math.cos(2 * a)),
                            11 * math.cos(a), 11 * math.sin(a))).normalized()
                    * 12.9)
            for a in (math.pi * i / 32 for i in range(65))], 0.55, 8)
    b.block("ball", deck, deck + 18, "orange", ROUND_OUTLINE)


# name: its type, materials swapped and what its function takes. All of a
# type's variants share its line of the table and its pictures' sizes.
VARIANTS = {
    "pizzeria": ("pizzeria", {}, {}),
    "house": ("house", {}, {}),
    "house_teal": ("house", {
        "claytile": "tealtile", "clayridge": "tealridge", "blue": "coral",
        "green": "navy"}, {"ornament": "dish"}),
    "house_ochre": ("house", {
        "claytile": "ochretile", "clayridge": "ochreridge", "blue": "green",
        "green": "brown", "cream": "white"}, {"ornament": "cupola"}),
    "bakery": ("bakery", {}, {}),
    "bakery_cafe": ("bakery", {"brown": "green", "butter": "cream"},
                    {"ornament": "cup", "line": "COFFEE"}),
    "bakery_sweets": ("bakery", {"brown": "raspberry", "butter": "blush"},
                      {"ornament": "sweet", "line": "SWEETS"}),
    "office": ("office", {}, {}),
    "office_burgundy": ("office", {"teal": "burgundy"},
                        {"ornament": "clip"}),
    "office_navy": ("office", {"teal": "navy"}, {"ornament": "calculator"}),
    "bakery_flowers": ("bakery", {"brown": "teal", "butter": "lilac"},
                       {"ornament": "daisy", "line": "FLOWERS"}),
    "bakery_tools": ("bakery", {"brown": "navy", "butter": "cream"},
                     {"ornament": "hammer", "line": "TOOLS"}),
    "warehouse": ("warehouse", {}, {}),
    "warehouse_green": ("warehouse", {
        "orange": "green", "rust": "verdigris", "sheet": "butter"},
        {"ornament": "drums", "line": "DEPOT"}),
    "warehouse_burgundy": ("warehouse", {
        "orange": "burgundy", "rust": "zinc", "sheet": "cream"},
        {"ornament": "tyre", "line": "TYRES"}),
    "clock": ("clock", {}, {}),
    "market": ("market", {}, {}),
    "flats": ("flats", {}, {}),
    "flats_green": ("flats", {
        "coral": "green", "teal": "orange", "terrace": "deck"}, {}),
    "plain": ("plain", {}, {}),
    "plain_butter": ("plain", {
        "brick": "butter", "limestone": "white", "green": "teal"},
        {"ornament": "pool"}),
    "plain_dusk": ("plain", {"brick": "dusk", "green": "coral"},
                   {"ornament": "court"}),
}
BUILDERS = {"pizzeria": pizzeria, "house": house, "bakery": bakery,
            "office": office, "warehouse": warehouse, "clock": clock,
            "market": market, "flats": flats, "plain": plain}


# --- Pictures

def write_picture(path, image, opaque):
    """A PNG, without alpha if opaque: what the picture leaves clear then takes
    its mean colour. Each line gets the filter that packs best."""
    width, height, data = image
    size = 3 if opaque else 4
    if opaque:
        solid = [data[i:i + 3] for i in range(0, len(data), 4)
                 if data[i + 3] == 255]
        mean = [sum(c[k] for c in solid) // len(solid) for k in range(3)]
        flat = bytearray()
        for i in range(0, len(data), 4):
            a = data[i + 3]
            flat += bytes((data[i + k] * a + mean[k] * (255 - a)) // 255
                          for k in range(3))
        data = bytes(flat)
    stride, lines = width * size, []
    above = bytes(stride)
    for y in range(height):
        line = data[y * stride:(y + 1) * stride]
        left = bytes(size) + line[:-size]
        corner = bytes(size) + above[:-size]
        tries = [line,
                 bytes((v - a) & 255 for v, a in zip(line, left)),
                 bytes((v - a) & 255 for v, a in zip(line, above)),
                 bytes((v - (a + c) // 2) & 255
                       for v, a, c in zip(line, left, above)),
                 bytes((v - paeth(a, c, d)) & 255
                       for v, a, c, d in zip(line, left, above, corner))]
        best = min(range(5), key=lambda k: sum(
            min(v, 256 - v) for v in tries[k]))
        lines.append(bytes((best,)) + tries[best])
        above = line

    def chunk(kind, body):
        return (struct.pack(">I", len(body)) + kind + body
                + struct.pack(">I", zlib.crc32(kind + body)))

    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(
            ">IIBBBBB", width, height, 8, 2 if opaque else 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(b"".join(lines), 9))
            + chunk(b"IEND", b""))


def paeth(a, b, c):
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    return a if pa <= pb and pa <= pc else b if pb <= pc else c


class Set:
    """A building in the vehicles' studio."""

    def __init__(self, name, facing=0):
        kind, swap, options = VARIANTS[name]
        self.building = None

        def build(spec, model):
            self.building = Building(TYPES[kind], swap)
            BUILDERS[kind](self.building, **options)
            self.building.face(facing)
            return self.building.parts

        # The studio empties the scene before it asks for its model.
        vehicle["load_car"] = build
        vehicle["dress"] = lambda *unused: None
        self.studio = vehicle["Studio"](name, None, 0)
        self.studio.turn(0)
        self.row = self.building.row
        self.studio.camera.sensor_fit = "HORIZONTAL"
        self.camera = self.studio.scene.camera
        bpy.ops.mesh.primitive_plane_add(size=90.0)
        self.floor = bpy.context.object
        self.floor.data.materials.append(parts["material"]("paving"))
        self.floor.visible_camera = False
        lamp = bpy.data.lights.new("fill", "SUN")
        lamp.color, lamp.angle = (0.94, 0.97, 1.0), math.radians(40.0)
        lamp.use_shadow = False
        self.fill = bpy.data.objects.new("fill", lamp)
        self.studio.scene.collection.objects.link(self.fill)
        self.light(None, 0.0)

    def light(self, towards, strength):
        self.fill.data.energy = strength
        if towards:
            self.fill.rotation_mode = "QUATERNION"
            self.fill.rotation_quaternion = Vector(towards).to_track_quat(
                "Z", "Y")

    def show(self, *layers):
        for name, ob in self.studio.parts.items():
            ob.visible_camera = name.split("_")[0] in layers

    def frame(self, cell, texels, samples, path):
        return self.studio.frame(cell, round(cell[0] * texels), samples, path)

    def roof(self, samples, path):
        width, depth = (v + 2 * self.row["overhang"]
                        for v in self.row["size"])
        self.light(None, 0.0)
        self.show("roof", "block")
        self.camera.rotation_euler = (0.0, 0.0, 0.0)
        self.camera.location = (0.0, 0.0, 40.0)
        return self.frame((width, depth), ROOF_TEXELS, samples, path)

    def wall(self, side, samples, path):
        width = self.row["size"][side % 2] + 2 * self.row["overhang"]
        top, angle = self.row["edge"][1], side * math.pi / 2
        out = Matrix.Rotation(angle, 3, "Z") @ Vector((0.0, -1.0, 0.0))
        self.light((out.x, out.y, 0.5), FILL if side < 2 else 0.0)
        self.show("walls", "roof")
        self.camera.rotation_euler = (math.pi / 2, 0.0, angle)
        self.camera.location = (20.0 * out.x, 20.0 * out.y, top / 2 / METRE)
        return self.frame((width, top), WALL_TEXELS, samples, path)

    def awning(self, samples, path):
        """One row per awning, all as wide as the widest."""
        cell = (max(a[2] for a in self.row["awnings"]) + 4, AWNING_CELL)
        rows = []
        self.show("awning")
        for side, x, *_ in self.row["awnings"]:
            turn = Matrix.Rotation(side * math.pi / 2, 3, "Z")
            out = turn @ Vector((0.0, -1.0, 0.0))
            at = turn @ Vector((x, -(self.row["size"][1 - side % 2]
                                     + AWNING_CELL) / 2, 0.0)) / METRE
            self.light((out.x, out.y, 1.6), FILL if side < 2 else 0.0)
            self.camera.rotation_euler = (0.0, 0.0, side * math.pi / 2)
            self.camera.location = (at.x, at.y, 40.0)
            rows.append(self.frame(cell, ROOF_TEXELS, samples, path))
        return (rows[0][0], sum(r[1] for r in rows),
                b"".join(r[2] for r in rows))


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    out = os.path.join(HERE, "..", "assets", "buildings")
    samples, names, facing = 256, [], 0
    while args:
        word = args.pop(0)
        if word == "--out":
            out = args.pop(0)
        elif word == "--samples":
            samples = int(args.pop(0))
        elif word == "--facing":
            facing = "SENW".index(args.pop(0))
        else:
            names.append(word)
    out = os.path.abspath(out)
    os.makedirs(out, exist_ok=True)
    with tempfile.TemporaryDirectory() as temp:
        path = os.path.join(temp, "cell.png")
        for name in names or VARIANTS:
            scene = Set(name, facing)
            if facing:
                name += "_" + "SENW"[facing]
                print("row", name, scene.row)
            base = os.path.join(out, name)
            write_picture(base + "_roof.png", scene.roof(samples, path), True)
            for side in range(4):
                write_picture(f"{base}_wall{'SENW'[side]}.png",
                              scene.wall(side, samples, path), True)
            write_picture(base + "_awning.png", scene.awning(samples, path),
                          False)
            for block in scene.building.blocks:
                side = ("#%02X%02X%02X" % tuple(block["colour"])
                        if block["colour"] else "slope")
                print("block", name, block["name"], block["low"],
                      block["high"], side,
                      " ".join(f"{x:g},{y:g}" for x, y in block["outline"]),
                      flush=True)


main()
