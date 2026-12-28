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
    <name>_awning.png   the awnings from above, one row each, wall side up, if
                        it has any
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
# hip roof's ridge is, and half its length along x. texels: of the roof's
# picture per px, if not ROOF_TEXELS: the largest have fewer. awnings: side
# (0 south, 1 east), middle along the wall, width, height at the wall and
# AWNING_CELL out.
TYPES = {
    "pizzeria": {"size": (140, 120), "floors": 2, "radius": 16, "overhang": 5,
                 "edge": (48, 60), "awnings": ((0, 0, 112, 26, 18),
                                               (1, 0, 60, 26, 18))},
    "house": {"short": 9 / 14, "size": (100, 90), "floors": 1, "radius": 9, "overhang": 6,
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
    "flats": {"short": 9 / 14, "size": (120, 60), "floors": 2, "radius": 8, "overhang": 4,
              "edge": (49, 60), "awnings": ((0, -37.5, 21, 26, 22),
                                            (0, 37.5, 21, 26, 22))},
    "plain": {"size": (120, 100), "floors": 3, "radius": 8, "overhang": 5,
              "edge": (75, 87), "awnings": ((0, -12, 24, 26, 21),)},
    "apartments": {"short": 9 / 14, "size": (110, 110), "floors": 3, "radius": 14,
                   "overhang": 4, "edge": (76, 87),
                   "awnings": ((0, 0, 30, 27, 22),)},
    "terrace": {"size": (200, 84), "floors": 2, "radius": 5, "overhang": 5,
                "edge": (50, 56), "ridge": (24, 58), "awnings": tuple(
                    (0, x, 20, 26.5, 22.5) for x in (-87, -37, 13, 63))},
    "dock": {"size": (150, 90), "floors": 2, "radius": 6, "overhang": 4,
             "edge": (49, 58), "awnings": ((0, 0, 134, 41, 34),)},
    "hotel": {"size": (160, 120), "floors": 4, "radius": 18, "overhang": 4,
              "edge": (101, 114), "awnings": ((0, 0, 56, 30, 25),)},
    "containers": {"size": (90, 40), "floors": 2, "radius": 1, "overhang": 0,
                   "edge": (47, 50), "awnings": ()},
    "barn": {"size": (130, 90), "floors": 2, "radius": 5, "overhang": 6,
             "edge": (44, 50), "ridge": (26, 50),
             "awnings": ((0, 0, 54, 42, 37),)},
    "greenhouse": {"size": (110, 60), "floors": 1, "radius": 5, "overhang": 4,
                   "edge": (25, 29), "ridge": (18, 34),
                   "awnings": ((0, 0, 24, 26, 22),)},
    "villa": {"size": (130, 100), "floors": 1, "radius": 12, "overhang": 5,
              "edge": (23, 33), "awnings": ((0, 0, 40, 26, 19),)},
    "arena": {"size": (340, 280), "floors": 4, "radius": 140, "overhang": 6,
              "edge": (72, 80), "texels": 2,
              "awnings": ((0, 0, 72, 40, 33),)},
    "terminal": {"size": (300, 110), "floors": 2, "radius": 14, "overhang": 5,
                 "edge": (48, 59), "texels": 2,
                 "awnings": ((0, 0, 168, 29, 22),)},
    "hangar": {"size": (200, 150), "floors": 2, "radius": 8, "overhang": 4,
               "edge": (46, 55), "texels": 2,
               "awnings": ()},
    "tower": {"size": (60, 60), "floors": 4, "radius": 30, "overhang": 8,
              "edge": (90, 98), "awnings": ((0, 0, 26, 27, 22),)},
    "clubhouse": {"size": (160, 100), "floors": 2, "radius": 14,
                  "overhang": 5, "edge": (49, 60),
                  "awnings": ((0, 0, 134, 28, 20),)},
    "dancehall": {"size": (150, 110), "floors": 2, "radius": 20,
                  "overhang": 5, "edge": (50, 61),
                  "awnings": ((0, 0, 64, 30, 23),)},
    "lighthouse": {"size": (44, 44), "floors": 4, "radius": 22, "overhang": 7,
                   "edge": (90, 97), "awnings": ((0, 0, 22, 26, 22),)},
    "windmill": {"size": (56, 56), "floors": 4, "radius": 28, "overhang": 8,
                 "edge": (83, 91), "awnings": ((0, 0, 24, 26, 22),)},
    "garage": {"size": (140, 110), "floors": 2, "radius": 10, "overhang": 5,
               "edge": (49, 60), "awnings": ((0, 0, 124, 43, 36),)},
    "gas_station": {"size": (100, 70), "floors": 1, "radius": 12,
                    "overhang": 4, "edge": (23, 34),
                    "awnings": ((0, 0, 74, 25, 17),)},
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
    b.sign("PIZZA 'N' CHEESE", 2, -44, deck + 5, 118, 21, "red", "cream", 24)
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
     "hammer": hammer, "cone": cone, "lolly": lolly}[ornament](b, deck)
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


def barrel_roof(b, deck, half=53.0, length=98.0, middle=18.0, rise=16.0,
                lights=((-22, 0), (22, 0), (-22, 36), (22, 36))):
    """Fat ribs over an arch, with four roof lights."""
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
    for x, y in lights:
        up = 1 - (x / half) ** 2
        lean = 0.45 * x if half < 60 else math.degrees(math.atan(
            0.8 * (rise + 1) / half * (x / half) * up ** -0.6))
        place = (move(x, y, deck + (rise + 1) * up ** (
            0.5 if half < 60 else 0.4))
                 @ Matrix.Rotation(math.radians(lean), 4, "Y"))
        b.prism("block", "white", rounded(17, 24, 2.5), -3, 2.6, place, 0.9)
        b.prism("block", "glass", rounded(13, 20, 1.5), 1, 3, place, 0.2)
    b.slopes("vault", "rust", *(
        (round(deck + (rise + 1) * math.sin(a) ** 0.8, 1),
         2 * half * math.cos(a),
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


def cone(b, deck):
    """A giant ice cream cone lying down."""
    place = move(-17, 1, deck + 7, 24)
    lie = place @ move(-23, 0, 0) @ Matrix.Rotation(math.pi / 2, 4, "Y")
    b.lathe("block", "waffle", [(0.6, 0), (1.6, 0.6), (8.6, 25), (9.6, 26),
                                (9.6, 29.4), (8.4, 30)], lie, 48)
    for way in (1, -1):                 # the waffle's ribs
        for k in range(8):
            path = []
            for i in range(25):
                t, a = i / 24, math.pi * k / 4 + way * i / 12
                r = 1.7 + 7.0 * t
                path.append(lie @ Vector((r * math.cos(a), r * math.sin(a),
                                          0.8 + 24.2 * t)))
            b.tube("block", "pot", path, 0.5, 6)
    b.block("cone", deck, deck + 13, "waffle")
    for x, y, name in ((11, 5.6, "rose"), (11, -5.6, "mint"),
                       (18, 0, "foam")):
        b.ball("block", name, place @ move(x, y, 1.4), 8.8, 40)
    b.ball("block", "melon", place @ move(26, 0, 4), 3.2, 20)
    b.block("scoops", deck, deck + 14, "rose", 16)


def lolly(b, deck):
    """Two giant ice lollies."""
    for x, y, turn, colours in (
            (-24, 0, 14, ("melon", "yellow", "leaf")),
            (-6.5, 4, -16, ("powder", "white", "rose"))):
        place = move(x, y, deck, turn)
        b.prism("block", "wood", rounded(4.4, 16, 2.1, at=(0, -14)), 3, 6,
                place, 0.8)
        for i, name in enumerate(colours):
            low, high = -9 + 26 / 3 * i, -9 + 26 / 3 * (i + 1)
            ring = [(px, max(low, min(high, py)))
                    for px, py in rounded(14, 26, 6.6, 10, (0, 4))]
            ring = [q for k, q in enumerate(ring) if q != ring[k - 1]]
            b.prism("block", name, ring, 0.5, 9.4, place)
        b.prism("block", "salt", rounded(1.8, 13, 0.9, at=(-3.4, 5)), 8.8,
                10.0, place, 0.4)
        b.block("lolly", deck, deck + 9, colours[1])


def apartments(b, ornament="sofa"):
    deck = b.shell("coral", "cream", "cream", "stone", 11, 6.5, 6)
    for side in range(4):
        for floor in range(3):
            for i in range(3):
                x, z = (i - 1) * 30, 27 * floor
                if side == 0 and floor == 0 and i == 1:
                    b.door(side, x, "teal")
                    continue
                lit = (i + 2 * floor + side) % 4 == 0
                b.window(side, x, z + 9, 14, 15, "white",
                         "glow" if lit else "glass", 1, True)
                if floor and i != 1 and side < 2:   # fat balconies
                    b.panel(side, "cream", x, z + 5, 25, 3.4, 7, 1.2, 1.5)
                    b.panel(side, "teal", x, z + 8.4, 25, 6.4, 7, 1.2, 3)
                    b.panel(side, "cream", x, z + 14.4, 25, 2, 7.6, 0.8, 1)
            if floor:
                b.panel(side, "cream", 0, 27 * floor + 0.5, 86, 2.6, 1.8, 0.8,
                        1)
    b.awnings((5,), ("teal", "white"), 1.8)
    {"sofa": sofa, "cactus": cactus, "cat": cat}[ornament](b, deck)
    b.fan(37, 34, deck, 8)
    b.stairs(37, -34, deck, 19, 18, "coral", "cream")
    for x in (-44, -31):
        b.bush(x, -43, deck, 5)


def sofa(b, deck):
    """A giant sofa on its rug."""
    for name, less, height in (("teal", 0, 0.5), ("white", 5, 0.8),
                               ("teal", 8, 1.1)):
        b.box("roof", name, -14, 8, deck, 74 - less, 66 - less, height, 0.2,
              radius=6 - less / 4)
    place = move(-14, 12, deck, -14)
    b.prism("block", "yellow", rounded(56, 34, 6), 1, 9, place, 2.5)
    for x in (-12.5, 12.5):
        b.prism("block", "yellow", rounded(24.4, 25, 5, at=(x, -3.5)), 8, 13,
                place, 2.4)
    b.prism("block", "white", rounded(12, 12, 2.5), 12.5, 16,
            place @ move(-15, 0, 0, 28), 1.6)
    b.prism("block", "coral", rounded(11, 11, 2.5), 12.5, 16,
            place @ move(16, 1, 0, -20), 1.6)
    b.block("seat", deck, deck + 13, "yellow")
    b.prism("block", "yellow", rounded(66, 12, 5.5, at=(0, 15)), 1, 21, place,
            4)
    b.block("back", deck, deck + 20, "yellow")
    for x in (-29.5, 29.5):
        b.prism("block", "yellow", rounded(12, 37, 5.5, at=(x, 0)), 1, 16,
                place, 4)
        b.block("arm", deck, deck + 15, "yellow")


def cactus(b, deck):
    """A giant potted cactus in flower."""
    place = move(-14, 9, deck)
    b.lathe("block", "pot", [(17, 0), (21, 11), (24.5, 12), (25, 18),
                             (23.5, 19), (21.5, 18), (21, 14)], place, 64)
    b.lathe("block", "soil", [(21.4, 14.5), (0.1, 15)], place, 48)
    b.block("pot", deck, deck + 18, "pot", ROUND_OUTLINE)
    ribs, sides, rows, points = 11, 176, 16, []

    def at(h, a, out):
        r = 18 * math.cos(h * 0.985) ** 0.8 * out
        return r * math.cos(a), r * math.sin(a), 14 + 21 * math.sin(h)

    for i in range(rows):
        for j in range(sides):
            a = 2 * math.pi * j / sides
            points.append(at(math.pi / 2 * i / (rows - 1), a, 0.94
                             + 0.13 * abs(math.cos(a * ribs / 2)) ** 0.8))
    b.add("block", "cactus", points, bands(rows, sides), place, 70)
    for k in range(ribs):
        for i in range(1, 7):
            x, y, z = at(i * 0.2, 2 * math.pi * k / ribs, 1.08)
            b.ball("block", "salt", place @ move(x, y, z + 0.5), 0.95, 8)
    for k in range(7):
        a = 2 * math.pi * k / 7
        b.ball("block", "rose", place
               @ move(4.6 * math.cos(a), 4.6 * math.sin(a), 35.4), 2.9, 12)
    b.ball("block", "yellow", place @ move(0, 0, 36.8), 2.8, 14)
    b.block("cactus", deck + 18, deck + 33, "cactus", ROUND_OUTLINE)


def cat(b, deck):
    """A giant cat asleep on a cushion."""
    place = move(-14, 8, deck)
    b.lathe("block", "powder", [(29, 0), (33, 2.5), (33.5, 5), (31, 8),
                                (26, 8.6), (22, 6), (0.1, 5.4)], place, 72)
    b.block("cushion", deck, deck + 8, "powder", ROUND_OUTLINE)

    def arc(r, start, turn, steps, z):
        return [place @ Vector((r * math.cos(start + turn * i / steps),
                                r * math.sin(start + turn * i / steps), z))
                for i in range(steps + 1)]

    def girth(t):
        if t > 0.12:
            return 10.5 - 1.6 * t
        return 10.5 * math.sqrt(1 - (1 - t / 0.12) ** 2 * 0.85)

    body = arc(13, 0.2, 4.35, 40, 14)
    b.tube("block", "fur", body, girth, 24)
    for i in range(5, 38, 4):           # stripes over the back
        p = body[i]
        along = (body[i + 1] - p).normalized()
        side = Vector((-along.y, along.x, 0))
        r = girth(i / 40) + 0.25
        b.tube("block", "stripe", [
            p + Vector((0, 0, r * math.sin(u))) - side * r * math.cos(u)
            for u in (0.45 + 0.16 * k for k in range(15))],
            lambda t: 0.25 + 1.1 * math.sin(math.pi * t), 8)
    b.tube("block", "fur", arc(24.5, 0.1, -2.5, 28, 11),
           lambda t: 3.8 - 1.0 * t if t < 0.96 else 1.6, 14)
    b.ball("block", "salt", place @ move(
        24.5 * math.cos(-2.4), 24.5 * math.sin(-2.4), 11), 3.4, 14)
    a = 5.05                            # the head, its chin on the tail
    head = (place @ move(14 * math.cos(a), 14 * math.sin(a), 18,
                         math.degrees(a) + 30)
            @ Matrix.Rotation(-0.55, 4, "Y") @ Matrix.Scale(1.18, 4))
    b.ball("block", "fur", head, 10)
    for way in (1, -1):
        lean = Matrix.Rotation(way * -0.75, 4, "X")
        b.lathe("block", "fur", [(4.2, 0), (2.6, 4.5), (0.1, 8)],
                head @ move(-3.5, way * 6.2, 5.5) @ lean, 12)
        b.lathe("block", "rose", [(2.4, 0), (0.1, 5.4)],
                head @ move(-2.3, way * 6.6, 6.6) @ lean, 10)
        b.tube("block", "dark", [
            head @ Vector((5.6 + math.sin(math.pi * k / 6),
                           way * (2 + 0.7 * k), 7.9 - 0.18 * k))
            for k in range(7)], 0.5, 6)
    b.ball("block", "salt", head @ move(7.6, 0, 4.2), 4.2, 16)
    b.ball("block", "rose", head @ move(10.2, 0, 7.2), 1.4, 10)
    b.block("cat", deck + 6, deck + 22, "fur", ROUND_OUTLINE)


def terrace(b):
    """Four narrow houses under one roof."""
    low, high = b.row["edge"]
    width, depth = b.row["size"]
    fronts = ("coral", "butter", "teal", "ivory")
    b.prism("walls", "ivory", rounded(width, depth, b.row["radius"]), 0,
            low + 1)
    for side in (0, 2):
        for i in range(4):
            x = 75 - 50 * i if side else -75 + 50 * i
            wide = 49.6 if i in (1, 2) else 48
            b.panel(side, fronts[i], x, 0, wide, low - 1, 0.9, 0.3, 0.6)
            b.panel(side, "stone", x, 0, wide, 7, 1.6, 0.6, 0.6)
            for k in (-1, 1):
                b.window(side, x + k * 11.5, 33, 13, 14, "white",
                         "glow" if (i + k) % 3 == 0 else "glass")
            if side == 0:
                b.door(0, x - 12, ("teal", "navy", "butter", "coral")[i])
                b.window(0, x + 11, 8, 18, 15, "white",
                         "glow" if i % 2 else "glass", 2)
            else:
                b.window(2, x, 8, 18, 15, bars=2)
        for x in (-50, 0, 50):          # downpipes between them
            b.panel(side, "white", x, 0, 2.6, low - 1, 2.6, 0.8, 1)
    for side in (1, 3):
        b.panel(side, "coral" if side == 3 else "ivory", 0, 0, depth - 10,
                low - 1, 0.9, 0.3, 0.6)
        b.panel(side, "stone", 0, 0, depth - 10, 7, 1.6, 0.6, 0.6)
        for x in (-18, 18):
            for z in (8, 33):
                b.window(side, x, z, 13, 14)
    b.awnings((3, 3, 3, 3), ("white", "coral"), 1.4)
    hip_roof(b, "claytile", "clayridge")
    rise, half = b.row["ridge"][0], depth / 2 + b.row["overhang"]

    def at(y):
        return high + rise * (1 - abs(y) / half)

    for x in (-50, 0, 50):              # the party walls, through the tiles
        for way in (1, -1):
            b.tube("roof", "white", [(x, way * y, at(y) + 2.4)
                                     for y in (0, half / 2, half - 1.5)], 2.6,
                   12)
        y = 13 if x else -13
        b.chimney(x, y, at(y) - 4, 24, 15, pots=2)
    slope = math.degrees(math.atan2(rise, half))
    for x, y in ((-69.75, -33), (-25, -26), (25, -26), (69.75, -33)):
        place = move(x, y, at(y) + 1.6, 0, slope)
        b.prism("roof", "white", rounded(13, 15, 2), 0, 4.2, place, 0.9)
        b.prism("roof", "glow" if x == 25 else "glass", rounded(9, 11, 1.2),
                3, 4.6, place, 0.2)


def dock(b, ornament="anchor", line="CARGO"):
    """A port's warehouse."""
    deck = b.shell("sheet", "teal", "teal", "stone", 9, 5.5, 5)
    for side in range(4):               # ribbed sheet
        length = b.wall(side)[1]
        for i in range(int((length - 16) / 5)):
            b.panel(side, "sheet", 10 + 5 * i - length / 2, 9, 2.4, 39, 1.4,
                    0.8, 0.8)
    for x in (-46, 0, 46):
        b.panel(0, "white", x, 0, 32, 33, 2.4, 0.8, 1.5)
        b.panel(0, "glow" if x == 46 else "steel", x, 0, 27, 30, 2.8, 0.2,
                0.6)
        for k in range(0 if x == 46 else 7):
            b.panel(0, "steel", x, 1 + 4.1 * k, 27, 3.1, 3.6, 0.9, 0.5)
    for side in (1, 2, 3):
        for x in ((-46, 0, 46) if side == 2 else (-20, 20)):
            b.window(side, x, 30, 20, 11, bars=2, sill=False)
    b.awnings((9,), ("teal", "white"), 1.2)
    for i in range(4):
        saw_tooth(b, -69 + 34.5 * i, deck)
    b.sign(line, -27, -26, deck + 4, 76, 20, "teal", "white", 22)
    b.block("sign", deck, deck + 8, "teal")
    {"anchor": anchor, "coil": coil}[ornament](b, deck)


def saw_tooth(b, left, deck):
    """One tooth of the roof: glass to the west, ribbed sheet to the east."""
    south, north, middle, tall = -9.0, 38.0, 14.5, 15.0
    foot, top, right = left + 1, left + 8, left + 33.5
    b.add("block", "glass", [
        (foot, south, deck + 1), (foot, north, deck + 1),
        (top, north, deck + tall), (top, south, deck + tall)], [(0, 1, 2, 3)])
    for k in range(6):
        y = south + 1 + 9 * k
        b.tube("block", "white", [(foot, y, deck + 1.6),
                                  (top, y, deck + tall + 0.6)], 0.9, 8)
    points = []
    for j in range(142):
        y = south + j / 3
        rib = 0.9 * abs(math.sin(math.pi * (y - south) / 5.2)) ** 0.7
        points += [(top - 0.6, y, deck + tall + rib),
                   (right, y, deck + 0.6 + rib)]
    b.add("block", "rust", points, bands(142, 2, False), sharp=80)
    for y in (south, north):
        b.add("block", "white", [(left, y, deck), (right, y, deck),
                                 (top, y, deck + tall)], [(0, 1, 2)])
        b.tube("block", "white", [(foot, y, deck + 1.4),
                                  (top, y, deck + tall + 0.6)], 1.3, 8)
        b.tube("block", "white", [(top, y, deck + tall + 0.6),
                                  (right, y, deck + 1.4)], 1.3, 8)
    b.tube("block", "white", [(top, y, deck + tall + 0.6)
                              for y in (south, middle, north)], 1.5, 8)
    b.slopes("tooth", "white",
             (deck, 34, north - south + 1, (left + right) / 2, middle),
             (deck + tall + 1, 2, north - south + 1, top, middle))


def anchor(b, deck):
    """A giant anchor."""
    place = move(41, -26, deck + 3.4)

    def line(*points):
        return [place @ Vector((x, y, 0)) for x, y in points]

    b.tube("block", "coral", line((-13, 0), (0, 0), (14, 0)), 2.7)
    b.tube("block", "coral", line(*(
        (1 + 13 * math.cos(a), 13.5 * math.sin(a))
        for a in (-1.25 + 0.25 * i for i in range(11)))),
        lambda t: 1.6 + 2.0 * math.sin(math.pi * t))
    for way in (1, -1):
        b.prism("block", "coral", [(-4.4, 0), (3, -3.4), (3, 3.4)], -1.6, 1.8,
                place @ move(3.6, way * 13.4, 0, way * 25), 0.6)
    b.tube("block", "coral", line((-9, -8), (-9, 0), (-9, 8)), 2.1)
    b.tube("block", "chrome", line(*(
        (-17.5 + 4.5 * math.cos(a), 4.5 * math.sin(a))
        for a in (math.pi * i / 12 for i in range(25)))), 1.3)
    b.block("anchor", deck, deck + 5.5, "coral")


def coil(b, deck):
    """A giant coil of rope and a buoy."""
    place = move(36, -26, deck)
    for z in (2, 5):
        path = []
        for i in range(85):
            a, r = math.pi * i / 14, 5 + 2.9 * i / 28
            path.append(place @ Vector((r * math.cos(a), r * math.sin(a), z)))
        b.tube("block", "rope", path, 1.75, 10)
    b.tube("block", "rope", [
        place @ Vector((14.5 + 3 * t, 6 * t * t + 3 * t, 4 - 2.4 * t))
        for t in (0, 0.25, 0.5, 0.75, 1)], 1.7, 10)
    b.block("coil", deck, deck + 6, "rope")
    place = move(59, -31, deck)
    b.lathe("block", "coral", [(8, 0), (8.6, 2), (8.6, 7), (6, 11), (2, 13),
                               (0.1, 13.2)], place)
    b.block("buoy", deck, deck + 11, "coral")


def hotel(b, ornament="bell"):
    deck = b.shell("white", "blue", "blue", "deck", 12, 7, 6)
    (width, depth), radius = b.row["size"], b.row["radius"]
    for floor in range(1, 4):           # a rounded slab round every floor
        b.frame("walls", "white", rounded(width + 5, depth + 5, radius + 2.5),
                rounded(width - 6, depth - 6, radius - 3), 27 * floor + 2,
                27 * floor + 5, 1.0)
    for side in range(4):
        count = 4 if side % 2 else 5
        step = (b.wall(side)[1] - 30) / count
        for i in range(count):
            x = (i - (count - 1) / 2) * step
            for floor in range(1, 4):
                z = 27 * floor + 5
                lit = (3 * i + floor + side) % 5 == 0
                b.window(side, x, z, 16, 17, "white",
                         "glow" if lit else "glass", 1, False)
                b.panel(side, "blue", x, z, 22, 6.4, 5.4, 1.2, 3)
                b.panel(side, "chrome", x, z + 6.2, 22, 1.3, 5.8, 0.5, 0.6)
            if side or abs(x) > 30:
                b.window(side, x, 7, 17, 16, "white",
                         "glow" if side < 2 else "glass", 1)
    b.panel(0, "blue", 0, 0, 44, 26, 4, 1.4, 4)
    b.panel(0, "glow", 0, 0, 36, 21, 4.6, 0.3, 2)
    for x in (-9, 0, 9):
        b.panel(0, "chrome", x, 0, 1.4, 21, 5.4, 0.3, 0.4)
    b.awnings((7,), ("blue", "white"), 2.2)
    {"bell": bell, "suitcase": suitcase, "key": key}[ornament](b, deck)
    bathing(b, deck)
    b.sign("HOTEL", -22, -40, deck + 5, 92, 22, "blue", "white", 24)
    b.block("sign", deck, deck + 9, "blue")
    b.stairs(56, -40, deck, 22, 14, "white", "blue")


def bathing(b, deck):
    """The hotel's pool, with its loungers under a parasol."""
    x, y = 39, 22
    b.box("roof", "terrace", x, y - 4, deck, 72, 60, 0.6, 0.2, radius=8)
    b.frame("block", "white", rounded(62, 40, 19, at=(x, y)),
            rounded(52, 30, 14.5, at=(x, y)), deck, deck + 5, 1.6)
    b.prism("block", "water", rounded(54, 32, 15, at=(x, y)), deck, deck + 2.6)
    for k in range(3):
        b.tube("block", "sky", [
            (x - 17 + 2.6 * i, y - 8 + 8 * k + 1.2 * math.sin(1.2 * i + k),
             deck + 2.5) for i in range(14)], 0.45, 6)
    ring = move(x + 11, y + 3, deck + 3.6)
    for i in range(8):
        b.tube("block", ("melon", "salt")[i % 2], [
            ring @ Vector((5.6 * math.cos(a), 5.6 * math.sin(a), 0))
            for a in (math.pi / 4 * (i + j / 6) for j in range(7))], 2.3, 12)
    b.block("pool", deck, deck + 5, "white", ROUND_OUTLINE)
    for k, x in enumerate((17, 28, 52, 63)):
        place = move(x, -9, deck, 4 - 8 * (k % 2))
        b.prism("block", "wood", rounded(7.5, 15, 1), 1.4, 2.8, place, 0.4)
        b.prism("block", ("blue", "melon")[k % 2], rounded(6, 13, 1), 2.6, 4,
                place, 0.6)
    b.block("loungers", deck, deck + 4, "wood")
    for i in range(8):
        b.add("block", ("blue", "white")[i % 2], [
            (r * math.cos(a), r * math.sin(a), 15 - 5 * (r / 11) ** 1.6)
            for r in (0.2, 4, 8, 11)
            for a in (math.pi / 4 * (i + j / 6) for j in range(7))],
            bands(4, 7, False), move(40, -9, deck), 60)
    b.ball("block", "yellow", move(40, -9, deck + 15.4), 1.6)
    b.block("parasol", deck + 9, deck + 14, "blue")


def bell(b, deck):
    """A giant reception bell."""
    place = move(-39, 16, deck)
    b.lathe("block", "leather", [(28, 0), (30, 1.4), (30, 4.6), (28, 6),
                                 (0.1, 6)], place, 72)
    b.block("base", deck, deck + 6, "leather", ROUND_OUTLINE)
    b.lathe("block", "brass", [
        (26, 6.4), (26.6, 7.4), (26, 9), (23.6, 10), (22.4, 14), (18.6, 20),
        (12.5, 24.4), (5, 26.4), (0.1, 26.6)], place, 72)
    b.lathe("block", "chrome", [(3, 26), (3, 29), (5, 30), (5, 32),
                                (3.4, 33.4), (0.1, 33.8)], place, 32)
    b.block("bell", deck + 6, deck + 22, "brass", ROUND_OUTLINE)


def suitcase(b, deck):
    """A giant suitcase with its stickers."""
    place = move(-39, 20, deck, 10)
    b.prism("block", "leather", rounded(58, 40, 7), 0, 17, place, 2.6)
    b.prism("block", "dark", rounded(58.6, 40.6, 7), 8, 9.4, place)
    for x in (-17, 17):
        b.prism("block", "waffle", rounded(6, 41.4, 0.8, at=(x, 0)), -0.4,
                17.8, place, 0.5)
        b.prism("block", "brass", rounded(8, 6, 1, at=(x, -13)), 17, 18.8,
                place, 0.5)
    for x in (-25.2, 25.2):
        for y in (-16.2, 16.2):
            b.prism("block", "brass", rounded(9, 9, 3.5, at=(x, y)), 1, 17.9,
                    place, 1.4)
    b.lathe("block", "powder", [(6.6, 16.8), (6.4, 17.5), (0.1, 17.6)],
            place @ move(0, 7, 0), 32)
    b.lathe("block", "salt", [(4.4, 17.4), (0.1, 17.9)],
            place @ move(0, 7, 0), 5)
    b.prism("block", "melon", rounded(13, 8, 1), 16.8, 17.5,
            place @ move(1, -8, 0, 16), 0.2)
    b.prism("block", "salt", rounded(13, 2.4, 0.2), 17, 17.7,
            place @ move(1, -8, 0, 16), 0.1)
    b.block("suitcase", deck, deck + 17, "leather")
    b.tube("block", "dark", [place @ Vector((x, y, 9)) for x, y in (
        (-8, -20), (-7, -25), (0, -26), (7, -25), (8, -20))], 1.9, 12)
    b.block("handle", deck + 6, deck + 10, "dark")


def key(b, deck):
    """A giant room key on its tag."""
    place = move(-38, 17, deck + 4, 35)

    def ring(x, y, r, z, lift):
        return [place @ Vector((x + r * math.cos(a), y + r * math.sin(a),
                                z + lift * math.sin(a)))
                for a in (math.pi * i / 20 for i in range(41))]

    tag = place @ move(0, 0, 0, -8)
    b.prism("block", "melon", rounded(34, 21, 8, at=(-13, -21)), -3, 3, tag,
            1.4)
    b.text("block", "white", "7", tag @ move(-9, -21, 2.8), 13, 12)
    b.block("tag", deck, deck + 7, "melon")
    b.tube("block", "brass", ring(-15, 0, 11, 2, 0), 3.6)
    b.tube("block", "brass", [place @ Vector((x, 0, 2)) for x in (-4, 12, 30)],
           3.2)
    for x, y in ((18, 8), (25.5, 10.5)):
        b.prism("block", "brass", rounded(4.6, y, 0.8, at=(x, y / 2 + 1)), 0,
                4.4, place, 0.8)
    b.tube("block", "chrome", ring(-19, -11, 5, 4, 1.5), 0.9, 8)
    b.block("key", deck + 2, deck + 9, "brass")


def containers(b, line="FLOUR"):
    """Four containers and a crooked one on top."""
    high = b.row["edge"][1]
    for floor, names in enumerate((("orange", "teal"), ("teal", "burgundy"))):
        for i, name in enumerate(names):
            container(b, "roof", name, move(0, 20 * i - 10, 25 * floor), 24.4)
    top = move(1, -1, high + 0.3, 7)
    container(b, "block", "white", top, 23)
    b.prism("block", "orange", rounded(60, 14.6, 1.5), 21, 23.8, top, 0.4)
    b.text("block", "white", line, top @ move(0, 0, 23.6), 9.5, 52)
    b.block("container", high, high + 23, "white")


def container(b, layer, name, place, height):
    width, depth = 89, 19.4
    b.prism(layer, name, rounded(width - 1.6, depth - 1.6, 0.6, 2), 0.8,
            height - 1.4, place)
    for x in (-width / 2, width / 2):
        inside = math.copysign(1, -x)
        for y in (-depth / 2 + 1.7, depth / 2 - 1.7):
            b.prism(layer, name, rounded(3.4, 3.4, 0.6, 3,
                                         (x + 1.7 * inside, y)),
                    0, height + 0.4, place, 0.15)
        for z in (0, height - 2.8):
            b.prism(layer, name, rounded(2.6, depth, 0.5, 2,
                                         (x + 1.3 * inside, 0)),
                    z, z + 2.8, place, 0.5)
        b.prism(layer, "white", rounded(0.6, 0.8, 0.1, 1, (x, 0)), 3,
                height - 3, place)      # the doors, with their bars
        for y in (-5.6, -2.6, 2.6, 5.6):
            b.prism(layer, "chrome", rounded(1.4, 1.1, 0.3, 2,
                                             (x + 0.4 * inside, y)),
                    2, height - 2, place, 0.2)
    for y in (-depth / 2 + 1.3, depth / 2 - 1.3):
        for z in (0, height - 2.8):
            b.prism(layer, name, rounded(width, 2.6, 0.5, 2, (0, y)), z,
                    z + 2.8, place, 0.5)
    for i in range(15):                 # corrugated sides and lid
        b.prism(layer, name, rounded(2.9, depth - 0.4, 0.4, 2,
                                     (5.5 * i - 38.5, 0)),
                2.8, height - 0.1, place, 0.3)


def ring_of(width, depth, corners=ROUND_OUTLINE, at=(0.0, 0.0)):
    """An ellipse, for slopes."""
    return [(at[0] + width / 2 * math.cos(2 * math.pi * i / corners),
             at[1] + depth / 2 * math.sin(2 * math.pi * i / corners))
            for i in range(corners)]


def raise_ball(b, name, colour, low, centre, radius):
    """The blocks of what was added last, a ball: plain sides up to its
    middle, then a dome."""
    x, y, z = centre
    b.block(name, low, z, colour, ROUND_OUTLINE)
    b.slopes(name, colour, *(
        (round(z + radius * math.sin(a), 1),
         ring_of(2 * radius * math.cos(a), 2 * radius * math.cos(a),
                 at=(x, y))) for a in (0.0, 0.65, 1.15)))


def barn(b):
    """Red boards under a ridge, and a giant hen on her nest."""
    low, high = b.row["edge"]
    width, depth = b.row["size"]
    rise = b.row["ridge"][0]
    b.prism("walls", "barnred", rounded(width, depth, b.row["radius"]), 0,
            low + 1)
    for side in range(4):               # upright boards between white posts
        length = b.wall(side)[1]
        count = int((length - 10) / 6)
        for i in range(count):
            b.panel(side, "barnred", 6 * (i - (count - 1) / 2), 0, 5, low - 1,
                    1.4, 0.8, 0.6)
        b.panel(side, "stone", 0, 0, length - 4, 5, 2.2, 0.7, 0.6)
        for way in (-1, 1):
            b.panel(side, "white", way * (length / 2 - 4), 0, 4, low - 1, 2.4,
                    0.8, 1)
        for x in ((-46, 46) if side % 2 == 0 else (-24, 24)):
            b.window(side, x, 16, 15, 15, "white",
                     "glow" if side < 2 else "glass", 1)
    for side in (0, 2):                 # doors with a white cross
        place = b.wall(side)[0]
        for way in (-1, 1):
            x = way * 13
            b.panel(side, "white", x, 0, 25, 36, 2.6, 0.8, 1)
            b.panel(side, "barnred", x, 2.5, 20, 31, 3.0, 0.3, 0.6)
            for lean in (-1, 1):
                b.tube("walls", "white", [
                    place @ Vector((x + lean * way * s * 9.5, 18 + s * 15,
                                    3.2)) for s in (-1, 0, 1)], 1.3, 8)
    b.awnings((5,), ("white", "barnred"), 1.6)
    hip_roof(b, "slatetile", "white")
    top = high + rise
    place = move(-22, 0, top - 3)
    b.lathe("block", "yellow", [(11, 0), (19, 2), (22, 6), (20, 10), (15, 9),
                                (0.1, 6)], place, 48)
    spin = random.Random(3)
    for i in range(70):                 # straws
        a, r = spin.uniform(0, 2 * math.pi), spin.uniform(15, 21)
        t = a + spin.uniform(-0.5, 0.5)
        b.tube("block", "straw", [
            place @ Vector((r * math.cos(u), r * math.sin(u),
                            10.4 - 0.1 * (r - 17) ** 2 + spin.uniform(0, 1)))
            for u in (t - 0.25, t, t + 0.25)], 0.7, 6)
    b.block("nest", top - 8, top + 7, "yellow", ROUND_OUTLINE)
    body = place @ move(1, 0, 13, -28) @ Matrix.Diagonal((1.3, 1, 0.85, 1))
    b.ball("block", "salt", body, 13, 40)
    for way in (1, -1):                 # wings, tail, comb and beak
        b.ball("block", "white", place @ move(1, 0, 13, -28)
               @ move(-1, way * 8.5, 5, way * 8)
               @ Matrix.Diagonal((1.5, 0.62, 0.7, 1)), 7.5, 28)
    for turn in (-24, 0, 24):
        b.ball("block", "salt", place @ move(1, 0, 13, -28)
               @ move(-14, 0, 4, turn) @ move(-5, 0, 2)
               @ Matrix.Diagonal((1.6, 0.6, 0.7, 1)), 5, 20)
    head = place @ move(1, 0, 13, -28) @ move(14, 0, 10)
    b.ball("block", "salt", head, 7.4, 32)
    for x in (-3.6, 0, 3.6):
        b.ball("block", "melon", head @ move(x, 0, 7 - 0.07 * x * x)
               @ Matrix.Diagonal((1.2, 0.6, 1, 1)), 2.7, 16)
    b.lathe("block", "orange", [(2.6, 0), (0.1, 6)], head @ move(6.2, 0, 0)
            @ Matrix.Rotation(math.pi / 2, 4, "Y"), 12)
    for way in (1, -1):
        b.ball("block", "dark", head @ move(4, way * 4.6, 4), 1.2, 10)
    b.block("hen", top + 5, top + 23, "salt", ROUND_OUTLINE)


def greenhouse(b):
    """Glass over rows of basil, and a giant tomato."""
    low, high = b.row["edge"]
    (width, depth), grow = b.row["size"], b.row["overhang"]
    rise, end = b.row["ridge"]
    b.prism("walls", "pane", rounded(width, depth, b.row["radius"]), 0,
            low + 1)
    for side in range(4):
        length = b.wall(side)[1]
        b.panel(side, "brick", 0, 0, length - 2, 7, 1.8, 0.7, 0.6)
        b.panel(side, "white", 0, 7, length - 1, 2, 2.4, 0.6, 0.6)
        for i in range(int(length / 10)):       # the leaves behind the glass
            x = 10 * i + 7 - length / 2
            b.panel(side, "leaf", x, 9, 7, 7 + 4 * math.sin(2.1 * i + side),
                    0.4, 0.2, 3)
        count = round(length / 15)
        for i in range(count + 1):
            b.panel(side, "white", (length - 5) * (i / count - 0.5), 7, 1.9,
                    low - 7, 2.4, 0.6, 0.6)
    b.door(0, 0, "green")
    b.awnings((3,), ("green", "white"), 1.4)
    half_w, half_d = width / 2 + grow, depth / 2 + grow
    corner = b.row["radius"] + grow
    b.frame("roof", "white", rounded(2 * half_w, 2 * half_d, corner),
            rounded(2 * half_w - 8, 2 * half_d - 8, corner - 2), low, high,
            1.2)

    def at(x, y, more=0.0):
        """The point's height on the glass."""
        t = min((half_d - abs(y)) / half_d,
                (half_w - abs(x)) / (half_w - end))
        return x, y, high - 1 + rise * t + more

    corners = [(half_w - 2, half_d - 2), (half_w - 2, 2 - half_d),
               (2 - half_w, 2 - half_d), (2 - half_w, half_d - 2)]
    points = [at(*p) for p in corners] + [at(end, 0), at(-end, 0)]
    b.add("roof", "pane", points, [(0, 1, 4), (1, 2, 5, 4), (2, 3, 5),
                                   (3, 0, 4, 5)], sharp=10.0)
    spin = random.Random(8)
    for x in range(-50, 51, 5):         # basil, dim under the panes
        for y in (-19, -11, 11, 19):
            px, py, z = at(x + spin.uniform(-1, 1), y + spin.uniform(-1, 1))
            if z < high + 2.5:
                continue
            b.ball("roof", "basil", move(px, py, z - 1.6)
                   @ Matrix.Diagonal((1.3, 1, 0.5, 1)),
                   spin.uniform(2.6, 3.6), 12)
    for i in range(9):                  # bars
        x = (half_w - 3) * (i / 4 - 1)
        limit = half_d - 3 if abs(x) <= end else (
            half_d * (half_w - abs(x)) / (half_w - end))
        for way in (1, -1):
            if limit > 4:
                foot = half_d - 3
                top = half_d - limit if abs(x) > end else 0
                b.tube("roof", "white", [at(x, way * (foot + (top - foot) * t),
                                            1.2) for t in (0, 0.5, 1)], 1.1,
                       8)
    for way in (1, -1):
        b.tube("roof", "white", [at(x, way * half_d / 2, 1.0) for x in
                                 (-half_w + 12, 0, half_w - 12)], 0.9, 8)
        for side in (1, -1):
            b.tube("roof", "white", [
                at(side * (end + (half_w - 3 - end) * t),
                   way * (half_d - 3) * t, 1.4) for t in (0, 0.5, 1)], 1.6, 10)
    top = high + rise
    b.tube("roof", "white", [(x, 0, top) for x in (-end, 0, end)], 2.0, 12)
    giant_tomato(b, move(20, 0, top - 4, 20), 17)
    raise_ball(b, "tomato", "red", top - 8, (20, 0, top + 6), 16)


def giant_tomato(b, place, radius):
    """Fat ribs and a green star."""
    sides, rows, points = 80, 24, []
    for i in range(rows):
        h = math.pi * i / (rows - 1)
        for j in range(sides):
            a = 2 * math.pi * j / sides
            r = radius * max(math.sin(h), 0.004) ** 0.85 * (
                1 - 0.07 * abs(math.cos(2.5 * a)) ** 6)
            dip = 0.22 * radius * math.exp(-(r / radius / 0.3) ** 2)
            points.append((r * math.cos(a), r * math.sin(a), radius * 0.78
                           * (1 - math.cos(h)) - (dip if i > rows / 2 else 0)))
    b.add("block", "red", points, bands(rows, sides), place, 70)
    top = radius * 1.36
    for k in range(5):
        a = 2 * math.pi * k / 5 + 0.3
        b.tube("block", "leaf", [
            place @ Vector((r * math.cos(a + 0.1 * r / radius * 5),
                            r * math.sin(a + 0.1 * r / radius * 5),
                            top + z)) for r, z in (
                (0, 1.0), (0.2 * radius, 2.0), (0.42 * radius, 2.2),
                (0.66 * radius, 0.2))],
            lambda t: 2.3 * (1 - t) ** 0.7 + 0.4, 10)
    b.tube("block", "leaf", [place @ Vector(p) for p in (
        (0, 0, top), (0.5, 0.5, top + 4), (2.5, 1.5, top + 7))], 1.7, 10)


def villa(b):
    """White walls, a pool, and giant sunglasses left on the roof."""
    deck = b.shell("white", "coral", "white", "terrace", 6, 6, 5)
    for side in range(4):
        for x in ((-46, 46) if side == 0 else (-38, 0, 38) if side == 2
                  else (-24, 24)):
            b.window(side, x, 6, 22, 17, "wood", "glow" if side < 2
                     else "glass", 1, True)
        for x in ((-24, 24) if side == 0 else ()):
            b.panel(side, "leaf", x, 0, 8, 12, 4, 1.8, 3)
    b.door(0, 0, "coral")
    b.awnings((5,), ("coral", "white"), 1.8)
    x, y = 26, 20
    b.box("roof", "deck", x, y, deck, 64, 42, 0.6, 0.2, radius=7)
    b.frame("block", "white", rounded(54, 32, 15, at=(x, y)),
            rounded(45, 23, 11, at=(x, y)), deck, deck + 5, 1.5)
    b.prism("block", "water", rounded(47, 25, 12, at=(x, y)), deck, deck + 2.6)
    for k in range(3):
        b.tube("block", "sky", [
            (x - 14 + 2.4 * i, y - 6 + 6 * k + math.sin(1.2 * i + k),
             deck + 2.5) for i in range(12)], 0.45, 6)
    b.block("pool", deck, deck + 5, "white", ROUND_OUTLINE)
    turn = Matrix.Rotation(0.2, 2)
    for way in (1, -1):                 # an arm folded behind each lens
        a, c = (Vector((-8, -21)) + turn @ Vector(p)
                for p in ((way * 34, 6), (way * -22, 15 + 2 * way)))
        b.tube("roof", "melon", [(*(a + (c - a) * t), deck + 2.4)
                                 for t in (0, 0.5, 1)], 1.9, 12)
    b.tube("roof", "melon", [
        (*(Vector((-8, -21)) + turn @ Vector((x, 4 + z))), deck + 5)
        for x, z in ((-7, 0), (0, 2.5), (7, 0))], 2.2, 12)
    for way in (1, -1):
        def ring(width, depth):
            return [Vector((-8, -21)) + turn @ Vector((x + way * 20, y))
                    for x, y in rounded(width, depth, 0.42 * depth)]

        b.frame("block", "melon", ring(35, 30), ring(27, 22), deck, deck + 9,
                2.0)
        b.prism("block", "glass", ring(28, 23), deck + 3, deck + 6)
        x, y = Vector((-8, -21)) + turn @ Vector((way * 20 - 3, 3))
        b.tube("block", "sky", [(x - 5, y - 2, deck + 6.2),
                                (x - 1, y + 3, deck + 6.2),
                                (x + 5, y + 4, deck + 6.2)], 1.0, 8)
        b.block("lens", deck, deck + 8, "melon", ROUND_OUTLINE)
    b.lathe("block", "chrome", [(1.4, 0), (1.4, 14)], move(-24, 16, deck), 16)
    for k in range(12):                 # a parasol
        points = [(r * math.cos(a), r * math.sin(a), 12 + z)
                  for r, z in ((0.1, 6), (6, 4.6), (12, 1.6), (15, -1))
                  for a in (math.pi * (k + i / 6) / 6 for i in range(7))]
        b.add("block", ("yellow", "white")[k % 2], points, bands(4, 7, False),
              move(-24, 16, deck))
    b.ball("block", "yellow", move(-24, 16, deck + 18), 1.8, 16)
    b.block("parasol", deck + 11, deck + 17, "yellow", ROUND_OUTLINE)
    for x in (-60, -48):
        b.bush(x, 38, deck, 5)
    b.fan(-50, 12, deck, 7)


def even(ring, count):
    """The outline with as many points, all as far from the next."""
    ends = ring[1:] + ring[:1]
    total = sum(math.dist(p, q) for p, q in zip(ring, ends))
    points, walked = [], 0.0
    for (x, y), (x1, y1) in zip(ring, ends):
        length = math.dist((x, y), (x1, y1))
        while (len(points) < count
               and len(points) * total / count <= walked + length):
            t = (len(points) * total / count - walked) / max(length, 1e-9)
            points.append((x + (x1 - x) * t, y + (y1 - y) * t))
        walked += length
    return points


def arena(b):
    """A bowl of seats round a pitch, with a giant ball on it."""
    low, high = b.row["edge"]
    (width, depth), radius = b.row["size"], b.row["radius"]
    top, field = high + 34, high + 8

    def ring(less, steps=24):
        return rounded(width - less, depth - less, radius - less / 2, steps)

    b.prism("walls", "ivory", ring(0), 0, low + 1)
    b.frame("walls", "stone", ring(-3), ring(6), 0, 9, 0.8)
    b.frame("walls", "teal", ring(-3), ring(6), 38, 42, 0.8)
    outline = ring(0)
    for floor in (0, 1):                # arches all around
        for i in range(0, len(outline), 2):
            (x, y), (x1, y1) = outline[i - 1], outline[(i + 1) % len(outline)]
            place = (move(*outline[i], 0, math.degrees(math.atan2(
                y1 - y, x1 - x))) @ Matrix.Rotation(math.pi / 2, 4, "X"))
            z = 42 * floor
            b.prism("walls", "white", rounded(12, 27, 5.5, 5, (0, z + 23)),
                    -2, 1.4, place, 0.5)
            b.prism("walls", "glow" if (i // 2 + floor) % 3 == 0 else "glass",
                    rounded(8.6, 23, 4.2, 5, (0, z + 23)), 0, 1.8, place, 0.2)
    b.panel(0, "teal", 0, 0, 70, 34, 5, 1.6, 4)
    b.panel(0, "glow", 0, 0, 58, 26, 5.6, 0.3, 2)
    for x in (-19.3, 0, 19.3):
        b.panel(0, "chrome", x, 0, 1.6, 26, 6.4, 0.3, 0.4)
    place = b.wall(0)[0]
    b.panel(0, "teal", 0, 45, 96, 24, 7, 1.6, 6)
    b.panel(0, "white", 0, 48, 90, 18, 8, 0.6, 5)
    b.text("walls", "teal", "ARENA", place @ move(0, 57, 8), 14, 80)
    b.awnings((9,), ("teal", "white"), 1.8)
    b.frame("roof", "white", ring(-12), ring(8), low, high, 2.5)

    def band(name, columns, *levels):
        """A strip round the bowl; name takes the column."""
        rows = [even(rounded(width - less, depth - less, radius - less / 2,
                             23), 96) for less, _ in levels]
        for i in range(0, 96, columns):
            points = [(*rows[k][(i + j) % 96], levels[k][1])
                      for k in range(len(levels)) for j in range(columns + 1)]
            b.add("block", name(i // columns), points,
                  bands(len(levels), columns + 1, False), sharp=30.0)

    band(lambda i: ("teal", "white")[i % 2], 4, (0, high - 1), (22, top - 2),
         (24, top))                     # the canopy, from outside
    band(lambda i: "white", 96, (24, top), (26, top + 2), (40, top + 2),
         (44, top - 1))
    seats = ("coral", "coral", "yellow", "yellow", "blue", "blue")
    steps = [(44, top - 1)]
    for i in range(8):                  # tiers
        less, z = 44 + 10 * i, top - 3 - 2.8 * i
        steps += [(less, z), (less + 10, z)]
    band(lambda i: seats[i % 6] if i % 4 != 3 else "stone", 4, *steps)
    band(lambda i: "white", 96, (124, field + 3), (124, field + 5),
         (127, field + 5), (127, field))
    b.prism("block", "turf", ring(126), field - 3, field)
    for i in range(9):                  # mown stripes
        x = 24 * i - 96
        half = min(74, 76 * math.sqrt(max(1 - (max(abs(x) - 30, 0) / 78) ** 2,
                                          0)) - 5)
        if i % 2 and half > 4:
            b.box("block", "mown", x, 0, field - 1, 24, 2 * half, 1.2, 0.05)
    b.frame("block", "salt", rounded(158, 104, 2), rounded(155, 101, 1),
            field, field + 0.7)
    b.box("block", "salt", 0, 0, field, 1.6, 101, 0.7, 0.05)
    b.frame("block", "salt", ring_of(52, 52, 48), ring_of(49, 49, 48), field,
            field + 0.7)
    for way in (1, -1):
        b.frame("block", "salt", rounded(26, 46, 1, at=(way * 65, 0)),
                rounded(23, 43, 0.5, at=(way * 65, 0)), field, field + 0.7)
    b.slopes("bowl", "turf", *(
        (z, ring(less, 5)) for less, z in ((0, high), (24, top + 1),
                                           (42, top + 1.5), (126, field))))
    football(b, move(0, 0, field + 15), 17)
    raise_ball(b, "ball", "salt", field, (0, 0, field + 14), 17)


def football(b, place, radius):
    """White, with twelve dark patches and their seams."""
    b.ball("block", "salt", place, radius, 48)
    gold = (1 + math.sqrt(5)) / 2
    turn = Matrix.Rotation(0.5, 3, "X") @ Matrix.Rotation(0.3, 3, "Z")
    tips = [turn @ Vector(p).normalized() for s in (1, -1) for t in (gold,
            -gold) for p in ((0, s, t), (s, t, 0), (t, 0, s))]
    for tip in tips:
        side = tip.orthogonal().normalized()
        up = tip.cross(side)
        near = min((t for t in tips if t is not tip),
                   key=lambda t: (t - tip).length)
        first = math.atan2((near - tip).dot(up), (near - tip).dot(side))
        corners = [tip * 0.945 + 0.325 * (
            math.cos(first + 2 * math.pi * (k + 0.5) / 5) * side
            + math.sin(first + 2 * math.pi * (k + 0.5) / 5) * up)
            for k in range(5)]
        points = [tip * radius * 1.012]
        for k in range(5):
            for j in range(4):
                p = corners[k].lerp(corners[(k + 1) % 5], j / 4)
                points.append(p.normalized() * radius * 1.012)
        b.add("block", "dark", points, [(0, 1 + k, 1 + (k + 1) % 20)
                                        for k in range(20)], place)
        for corner in corners:
            end = corner + 0.62 * (corner - tip * corner.dot(tip))
            b.tube("block", "stone", [
                place @ (corner.lerp(end, t).normalized() * radius)
                for t in (0, 0.5, 1)], 0.35, 6)


def terminal(b):
    """An airport's long glass front, and a giant paper plane."""
    deck = b.shell("white", "blue", "blue", "stone", 6, 6, 5)
    for side in range(4):
        length = b.wall(side)[1]
        count = round((length - 16) / 22)
        step = (length - 16) / count
        for floor in (0, 1):
            low, tall = (6, 17) if floor == 0 else (29, 16)
            b.panel(side, "glass", 0, low, length - 14, tall, 1.0, 0.2, 2)
            for i in range(count):
                if (3 * i + floor + side) % 4 == 0:
                    b.panel(side, "glow", (i - (count - 1) / 2) * step,
                            low + 1, step - 2, tall - 2, 1.3, 0.2, 1)
        for i in range(count + 1):      # fat white mullions
            b.panel(side, "white", (i - count / 2) * step, 5, 3.2, 41, 2.8,
                    0.9, 1.2)
        b.panel(side, "blue", 0, 23.5, length - 8, 5, 2.6, 1, 1.5)
    for x in (-60, 0, 60):
        b.panel(0, "blue", x, 0, 32, 25, 4, 1.2, 3)
        b.panel(0, "glow", x, 0, 25, 21, 4.6, 0.3, 1.5)
        b.panel(0, "chrome", x, 0, 1.4, 21, 5.4, 0.3, 0.4)
    b.awnings((13,), ("blue", "white"), 1.6)
    for x, wide in ((-92, 84), (96, 80)):       # long roof lights
        b.box("block", "white", x, 27, deck, wide, 24, 6, 1.6, radius=5)
        b.box("block", "glass", x, 27, deck + 5, wide - 7, 17, 2.4, 0.6,
              radius=3)
        for i in range(1, 5):
            b.box("block", "white", x + wide * (i / 5 - 0.5), 27, deck + 5, 2,
                  18, 3, 0.6)
        b.block("light", deck, deck + 8, "white")
    b.sign("AIRPORT", -72, -30, deck + 5, 128, 24, "blue", "white", 24)
    b.block("sign", deck, deck + 9, "blue")
    for x in (56, 82):
        b.fan(x, -32, deck, 9)
    b.stairs(120, -31, deck, 26, 18, "white", "blue")
    paper_plane(b, move(6, 10, deck + 9, -32))


def paper_plane(b, place):
    """Folded from a sheet of ruled paper."""
    nose, tail = Vector((44, 0, 4)), -34
    for way in (1, -1):
        fold = Vector((tail + 6, way * 3, 6))
        tip = Vector((tail, way * 35, 13))
        edge = Vector((tail + 2, way * 9, 7))
        b.add("block", "salt", [place @ v for v in (nose, tip, edge, fold)],
              [(0, 1, 2, 3)], sharp=5.0).modifiers.new(
                  "thick", "SOLIDIFY").thickness = 0.18
        b.tube("block", "powder", [place @ (nose.lerp(tip, t)
                                            + Vector((-3, -way * 3.4, 1.1)))
                                   for t in (0.12, 0.5, 0.94)], 0.55, 6)
        for k in range(2, 6):           # the paper's lines
            t = k / 6.5
            a = nose.lerp(tip, t)
            c = nose.lerp(edge, t)
            b.tube("block", "powder", [
                place @ (c.lerp(a, s) + Vector((0, 0, 1.2)))
                for s in (0.12, 0.5, 0.82)], 0.4, 6)
        b.block("wing", place.translation.z - 4, place.translation.z + 9,
                "white")
    b.add("block", "stone", [place @ Vector(p) for p in (
        (44, 0, 4), (tail + 6, 3.2, 6), (tail - 2, 0, -6),
        (tail + 6, -3.2, 6))], [(0, 1, 2), (0, 2, 3)], sharp=5.0)
    b.block("fold", place.translation.z - 4, place.translation.z + 5, "stone")


def hangar(b):
    """A wide vault with its number, and a giant propeller."""
    deck = b.shell("sheet", "yellow", "navy", "stone", 7, 6, 5)
    for side in range(4):
        length = b.wall(side)[1]
        for i in range(int((length - 16) / 5)):
            b.panel(side, "sheet", 10 + 5 * i - length / 2, 7, 2.4, 36, 1.4,
                    0.8, 0.8)
    b.panel(0, "white", 0, 0, 158, 38, 2.4, 0.9, 2)     # sliding doors
    b.panel(0, "glow", 0, 0, 50, 34, 2.8, 0.2, 0.6)
    for x in (-64, -39, 39, 64):
        b.panel(0, "navy", x, 0, 24, 35, 3.6, 0.8, 1)
        b.window(0, x, 19, 15, 10, "white", "glass", 1, False)
        for k in range(2):
            b.panel(0, "yellow", x, 5 + 6 * k, 18, 2.6, 4.2, 0.4, 0.8)
    for side in (1, 2, 3):
        for x in ((-70, -35, 0, 35, 70) if side == 2 else (-45, 0, 45)):
            b.window(side, x, 24, 22, 12, bars=2, sill=False)
    top = deck + 27
    b.text("block", "white", "7", move(0, 17, top + 1.6), 74, 60)
    barrel_roof(b, deck, 94.0, 96.0, 19.0, 26.0,
                ((-62, 0), (-62, 38), (62, 0), (62, 38)))
    place = move(-46, -54, deck + 6, 9)
    b.lathe("block", "steel", [(9, -6), (8, 0), (6, 4)], place, 32)
    for way in (1, -1):                 # each blade twists
        points = []
        for i in range(25):
            t = i / 24
            half = 9.5 * min(1, 0.4 + 1.5 * t) * math.sqrt(
                max(1 - (max(t - 0.75, 0) / 0.252) ** 2, 0))
            pitch = 0.7 - 0.5 * t
            for v in (-1, -0.5, 0, 0.5, 1):
                points.append((way * (3 + 43 * t), way * v * half,
                               5 + v * half * math.sin(pitch) * 0.6
                               + 1.2 * (1 - v * v)))
        for name, first, last in (("wood", 0, 18), ("yellow", 17, 21),
                                  ("wood", 20, 25)):
            b.add("block", name, points[5 * first:5 * last],
                  bands(last - first, 5, False), place, 70).modifiers.new(
                      "thick", "SOLIDIFY").thickness = 0.2
    b.block("propeller", deck, deck + 11, "wood")
    b.lathe("block", "red", [(9, 3), (9, 7), (7.6, 12), (4, 15.4),
                             (0.1, 16.4)], place, 40)
    b.block("hub", deck + 8, deck + 20, "red", 16)
    b.sign("HANGAR", 48, -54, deck + 4, 84, 24, "navy", "white", 22)
    b.block("sign", deck, deck + 9, "navy")


def round_tower(b, stripe, rings):
    """A round shaft with rings of another colour, from z to z."""
    size = b.row["size"][0]
    for low, high in rings:
        b.frame("walls", stripe, ring_of(size + 1.6, size + 1.6, 96),
                ring_of(size - 6, size - 6, 96), low, high, 0.7)
    b.frame("walls", "stone", ring_of(size + 4, size + 4, 96),
            ring_of(size - 6, size - 6, 96), 0, 6, 1.2)


def control_tower(b):
    """An airport's control tower, with giant binoculars."""
    deck = b.shell("white", "orange", "white", "stone", 3, 5, 3)
    round_tower(b, "orange", ((30, 42), (66, 78)))
    b.door(0, 0, "navy")
    for side in range(4):
        for z in ((46,) if side == 0 else (12, 46)):
            b.window(side, 0, z, 12, 16, "white",
                     "glow" if side < 2 else "glass", 1)
    b.awnings((5,), ("orange", "white"), 1.6)
    b.lathe("block", "glass", [(25, 0), (26, 19), (0.1, 19)], move(0, 0, deck),
            64)
    b.block("cab", deck, deck + 19, "slate", ROUND_OUTLINE)
    lid = deck + 19
    b.lathe("block", "orange", [(26, 0), (29, 1), (30, 3.4), (28.6, 5.6),
                                (24, 6.6), (0.1, 7)], move(0, 0, lid), 72)
    b.lathe("block", "white", [(24.4, 6.6), (23.6, 7.6), (22.4, 7.6),
                               (22, 6.8)], move(0, 0, lid), 72, False)
    b.block("lid", lid, lid + 7, "orange", ROUND_OUTLINE)
    place = move(0, 0, lid + 15, 28)
    for way in (1, -1):                 # each barrel wider at the front
        lie = place @ move(way * 8.6, 0, 0, way * -2.5) @ Matrix.Rotation(
            math.pi / 2, 4, "X")
        b.lathe("block", "navy", [
            (5.4, -23), (6.4, -22), (6.4, -16), (5.6, -15), (6.2, -6),
            (8.2, 6), (8.8, 7), (8.8, 20), (8, 21.4), (7.4, 20)], lie, 40)
        b.lathe("block", "yellow", [(9.1, 16), (9.1, 18.4)], lie, 40, False)
        b.lathe("block", "glass", [(7.4, 19.6), (0.1, 20.6)], lie, 32)
        b.block("barrel", lid + 7, lid + 21, "navy")
    b.tube("block", "chrome", [place @ Vector((0, y, 2)) for y in
                               (-8, 0, 8)], 3.2, 20)
    b.block("bridge", lid + 7, lid + 19, "steel")


def lighthouse(b):
    """Red and white, with a lit lamp under a red cap."""
    deck = b.shell("white", "red", "white", "stone", 3, 4, 3)
    round_tower(b, "red", ((20, 40), (60, 80)))
    b.door(0, 0, "navy")
    for side in range(4):
        for z in ((43,) if side == 0 else (6, 43)):
            b.window(side, 0, z, 10, 14, "white", "glow", 1)
    b.awnings((3,), ("red", "white"), 1.6)
    for i in range(12):                 # the gallery's rail
        a = math.pi * i / 6
        b.ball("roof", "red", move(26.5 * math.cos(a), 26.5 * math.sin(a),
                                   deck + 6), 1.7, 14)
    b.lathe("block", "glow", [(12, 0), (12, 19), (0.1, 19)],
            move(0, 0, deck), 48)
    b.block("lamp", deck, deck + 19, "lamp", ROUND_OUTLINE)
    top = deck + 18
    b.lathe("block", "red", [(16, 0), (18, 0.6), (18, 3), (16, 5), (11, 10),
                             (5, 14), (0.1, 15)], move(0, 0, top), 64)
    for k in range(8):
        a = math.pi * k / 4
        b.tube("block", "white", [
            (r * math.cos(a), r * math.sin(a), top + z + 0.3)
            for r, z in ((16.6, 4.4), (11, 10), (5.4, 13.8))], 0.8, 8)
    b.ball("block", "brass", move(0, 0, top + 17), 4.4, 28)
    b.slopes("cap", "red", (top, ring_of(36, 36)), (top + 4, ring_of(34, 34)),
             (top + 15, ring_of(9, 9)))


def windmill(b):
    """A round mill whose sails face the sky."""
    deck = b.shell("cream", "blue", "white", "deck", 3, 5, 3)
    round_tower(b, "white", ((40, 44),))
    b.door(0, 0, "blue")
    for side in range(4):
        for z in ((51,) if side == 0 else (12, 51)):
            b.window(side, 0, z, 13, 17, "white",
                     "glow" if side < 2 else "glass", 1, True)
    b.awnings((3,), ("blue", "white"), 1.6)
    b.lathe("block", "blue", [(25, 0), (25.6, 2), (24, 6), (19, 11), (10, 15),
                              (0.1, 16)], move(0, 0, deck), 64)
    b.slopes("cap", "blue", (deck, ring_of(51, 51)),
             (deck + 6, ring_of(48, 48)), (deck + 14, ring_of(24, 24)))
    height = deck + 20
    for k in range(4):
        place = move(0, 0, height, 45 + 90 * k)
        b.tube("block", "wood", [place @ Vector((x, 0, 0)) for x in
                                 (3, 24, 44)], 1.7, 12)
        for i in range(4):              # cloth between the bars
            b.prism("block", ("salt", "coral")[i % 2],
                    rounded(7.6, 11.4, 1, at=(13.8 + 8.2 * i, 0)), -0.6, 0.7,
                    place @ Matrix.Rotation(0.12, 4, "X"), 0.5)
        for i in range(5):
            b.tube("block", "wood", [place @ Vector((9.6 + 8.2 * i, y, 1))
                                     for y in (-6.2, 0, 6.2)], 0.9, 8)
        for y in (-6, 6):
            b.tube("block", "wood", [place @ Vector((x, y, 0.8)) for x in
                                     (9.6, 26, 42.4)], 0.9, 8)
        b.block("sail", height - 1.5, height + 1.5, "wood")
    b.lathe("block", "brass", [(6, -4), (6.6, 0), (6, 3), (3.6, 5.4),
                               (0.1, 6)], move(0, 0, height), 40)
    b.block("hub", height - 4, height + 5, "brass", 16)


def clubhouse(b):
    """A green on the roof, with a giant golf ball."""
    deck = b.shell("cream", "green", "white", "turf", 9, 6, 5)
    for side in range(4):
        for x in ((-52, -28, 28, 52) if side % 2 == 0 else (-26, 0, 26)):
            for z in (9, 33):
                if side == 0 and z == 9:
                    continue
                b.window(side, x, z, 14, 14, "white",
                         "glow" if (x + z + side) % 3 == 0 else "glass", 1,
                         True, "green" if z == 33 else None)
    for x in (-54, -32, 32, 54):
        b.window(0, x, 6, 16, 17, "white", "glow", 1)
    b.door(0, 0, "green")
    b.window(0, 0, 33, 14, 14, "white", "glass", 1, True, "green")
    b.awnings((13,), ("green", "white"), 1.6)
    for i in range(6):                  # mown stripes
        b.box("roof", "mown", 25 * i - 62.5, 0, deck - 0.7, 12.5, 90, 0.8,
              0.02)
    b.prism("roof", "putt", rounded(66, 46, 21, at=(31, 20)), deck - 0.4,
            deck + 0.4)
    b.prism("roof", "deck", [(46 + r * math.cos(a), -26 + 0.6 * r * math.sin(a))
                             for r, a in ((22 + 4 * math.sin(3 * u), u) for u
                             in (math.pi * i / 24 for i in range(48)))], deck,
            deck + 1.2, bevel=0.4)
    b.lathe("roof", "dark", [(4, 1), (0.1, 1.1)], move(44, 22, deck), 32)
    b.tube("block", "white", [(44, 22, deck), (44, 22, deck + 13),
                              (44, 22, deck + 26)], 1.3, 12)
    b.add("block", "melon", [
        (44 - 26 * t, 22 + (1 - t) * v * 9 + 3 * math.sin(4 * t),
         deck + 25 - 2.4 * v * (1 - t)) for t in (i / 10 for i in range(11))
        for v in (-1, 0, 1)], bands(11, 3, False)).modifiers.new(
            "thick", "SOLIDIFY").thickness = 0.12
    b.block("flag", deck + 22, deck + 26, "melon")
    b.sign("GOLF", -26, -31, deck + 4, 74, 20, "green", "white", 22)
    b.block("sign", deck, deck + 8, "green")
    place = move(-36, 13, deck + 21)
    b.lathe("block", "coral", [(4, -21), (4, -18), (9, -15), (11, -13)],
            place, 32)
    b.ball("block", "salt", place, 21, 64)
    for i in range(1, 9):               # dimples
        h = i * math.pi / 17
        count = max(round(2 * math.pi * 21 * math.sin(h) / 7.2), 1)
        for k in range(count):
            a = 2 * math.pi * (k + 0.5 * (i % 2)) / count
            out = Vector((math.sin(h) * math.cos(a), math.sin(h) * math.sin(a),
                          math.cos(h)))
            at = (place @ Matrix.Translation(out * 20.95)
                  @ out.to_track_quat("Z", "Y").to_matrix().to_4x4())
            b.lathe("block", "dimple", [(2.2, 0), (0.1, 0.12)], at, 12, False)
    raise_ball(b, "ball", "salt", deck, (-36, 13, deck + 18), 21)
    b.fan(-2, 36, deck, 7)


def dancehall(b):
    """A lit floor under a giant mirror ball."""
    deck = b.shell("raspberry", "aubergine", "yellow", "aubergine", 9, 6, 6)
    for side in range(4):
        length = b.wall(side)[1]
        for x in ((-50, 50) if side == 0 else (-50, -17, 17, 50)
                  if side == 2 else (-32, 0, 32)):
            for z in (8, 32):
                b.window(side, x, z, 17, 14, "yellow",
                         "glow" if (x + z) % 4 else "glass", 1, False)
        for i in range(int(length / 9)):        # bulbs under the edge
            b.ball("walls", "glow", b.wall(side)[0] @ move(
                9 * i + 8 - length / 2, 27, 1.6), 1.7, 12)
    b.panel(0, "yellow", 0, 0, 58, 42, 3.6, 1.6, 5)
    b.panel(0, "glow", 0, 0, 40, 22, 4.4, 0.3, 2)
    for x in (-10, 10):
        b.panel(0, "aubergine", x, 0, 2.4, 22, 5, 0.4, 0.5)
    b.awnings((7,), ("yellow", "aubergine"), 1.8)
    colours = ("melon", "yellow", "teal", "lilac", "lime", "orange", "sky")
    b.box("roof", "dark", 0, 12, deck, 108, 63, 2, 0.6, radius=4)
    for i in range(7):
        for j in range(4):
            b.box("roof", colours[(3 * i + 5 * j) % 7], 15 * (i - 3),
                  12 + 15 * (j - 1.5), deck + 1, 13.6, 13.6, 2, 0.6, radius=2)
    place = move(0, 12, deck + 24)
    b.lathe("block", "dark", [(12, -24), (10, -18), (8, -16)], place, 32)
    b.ball("block", "stone", place, 22, 48)
    for i in range(1, 18):              # mirrors
        h = math.pi * i / 18
        count = max(round(2 * math.pi * 22 * math.sin(h) / 4.2), 1)
        for k in range(count):
            a = 2 * math.pi * k / count
            out = Vector((math.sin(h) * math.cos(a), math.sin(h) * math.sin(a),
                          math.cos(h)))
            at = (place @ Matrix.Translation(out * 21.9) @ Matrix.Rotation(
                a, 4, "Z") @ Matrix.Rotation(h, 4, "Y"))
            tint = ("salt", "zinc", "salt", "lilac", "sky")[
                (7 * i + 3 * k * k + k) % 5]
            b.prism("block", tint, rounded(3.7, 3.6, 0.4, 1), 0, 0.7, at)
    raise_ball(b, "ball", "zinc", deck, (0, 12, deck + 20), 22.5)
    for x in (-61.5, 61.5):             # speakers
        b.box("block", "dark", x, 30, deck, 13, 26, 16, 1.4, radius=3)
        for y, r in ((24, 5.4), (36, 3.8)):
            b.lathe("block", "steel", [(r, 16), (r - 0.6, 17), (1.6, 16),
                                       (0.1, 17)], move(x, y, deck), 28)
        b.block("speaker", deck, deck + 16, "slate")
    b.sign("DANCE", -20, -36, deck + 5, 90, 23, "yellow", "aubergine", 24,
           letters="yellow")
    b.block("sign", deck, deck + 9, "yellow")
    b.fan(52, -37, deck, 7)


def garage(b):
    """Two bays, one half open on its lift, and a giant wrench."""
    deck = b.shell("teal", "yellow", "yellow", "tealtile", 6, 6, 5)
    for x in (-31, 31):                 # the bays: white frame, warm inside
        b.panel(0, "white", x, 0, 54, 38, 2.4, 0.9, 2)
        b.panel(0, "glow", x, 0, 47, 35, 2.6, 0.1, 0.6)
    for k in range(8):                  # the shut door's slats
        b.panel(0, "zinc", -31, 0.4 + 4.3 * k, 47, 3.8, 3.8, 0.9, 0.7)
    b.panel(0, "yellow", -31, 0.4, 47, 3, 4.4, 0.7, 0.7)
    for k in range(3):                  # and the other, rolled half up
        b.panel(0, "zinc", 31, 22.6 + 4.3 * k, 47, 3.8, 3.8, 0.9, 0.7)
    b.panel(0, "yellow", 31, 20.4, 47, 3, 4.4, 0.7, 0.7)
    for way in (-1, 1):                 # a car up on the lift
        b.panel(0, "navy", 31 + way * 18, 0, 3.6, 21, 3.2, 0.3, 0.5)
        b.panel(0, "navy", 31 + way * 12, 11.4, 12, 2.2, 3.4, 0.3, 0.4)
        b.panel(0, "dark", 31 + way * 9.4, 10.6, 7.6, 7.6, 3.2, 0.3, 3.7)
        b.panel(0, "chrome", 31 + way * 9.4, 12.9, 3, 3, 3.5, 0.2, 1.4)
    b.panel(0, "red", 31, 14.4, 29, 7, 3.0, 0.4, 2)
    for side in (1, 2, 3):
        for x in ((-26, 26) if side % 2 else (-44, 0, 44)):
            b.window(side, x, 24, 24, 14, "white",
                     "glow" if side == 1 else "glass", 2)
    b.awnings((11,), ("yellow", "white"), 1.8)
    wrench(b, move(-1, 14, deck + 6, 21))
    b.sign("GARAGE", -8, -37, deck + 4, 96, 23, "yellow", "white", 24)
    b.block("sign", deck, deck + 9, "yellow")
    for z, turn in ((0, 0), (8.4, 0.2)):            # two tyres
        place = move(-49, 37, deck + z)
        b.lathe("block", "tyre", [
            (5.6, 0.8), (7, 0), (10, 0.8), (11, 2.4), (11, 6), (10, 7.6),
            (7.2, 8.4), (5.6, 7.6)], place, 56, False)
        for i in range(20):
            b.prism("block", "tyre", rounded(2.6, 1.7, 0.4, at=(10.4, 0)), 1.4,
                    7.2, place @ Matrix.Rotation(math.pi * i / 10 + turn, 4,
                                                 "Z"), 0.3)
    b.block("tyres", deck, deck + 16, "tyre")
    b.fan(52, -9, deck, 8)


def wrench(b, place):
    """Open at one end, a ring at the other, and a yellow grip."""
    def spot(x, y=0.0):
        return tuple((place @ Vector((x, y, 0))).xy)

    b.prism("block", "steel", [
        (-40, -4.6), (-24, -4.2), (24, -4.2), (38, -7), (38, 7), (24, 4.2),
        (-24, 4.2), (-40, 4.6)], -3.2, 3.2, place, 1.6)
    b.prism("block", "yellow", rounded(42, 12.4, 6), -4.6, 4.6, place, 2.2)
    for x in (-12, -4, 4, 12):
        b.prism("block", "orange", rounded(2.4, 8, 1.2, at=(x, 0)), 4, 5.2,
                place, 0.4)
    b.block("shaft", place.translation.z - 6, place.translation.z + 4,
            "steel")
    outer = [(47 + 15.5 * math.cos(a), 15.5 * math.sin(a)) for a in (
        math.radians(30 + 300 * i / 40) for i in range(41))]
    slot = [(58 - 1.3 * i, 7) for i in range(10)] + [
        (46 - 7 * math.sin(a), 7 * math.cos(a)) for a in (
            math.pi * i / 20 for i in range(21))]
    slot += [(46.3 + 1.3 * i, -7) for i in range(10)]
    head = place @ move(47, 0, 0, -15) @ move(-47, 0, 0)
    n = len(outer)
    b.add("block", "steel", [
        (x, y, z) for z, ring in ((-5, outer), (3.6, outer), (5, None),
                                  (5, slot), (-5, slot))
        for x, y in ring or [(47 + 0.9 * (x - 47), 0.9 * y)
                             for x, y in outer]],
          bands(5, n, False)
          + [(4 * n + i, 4 * n + i + 1, i + 1, i) for i in range(n - 1)]
          + [tuple(k * n + end for k in range(5)) for end in (0, n - 1)],
          head)
    b.block("jaw", place.translation.z - 6, place.translation.z + 6, "steel",
            ROUND_OUTLINE)
    whole = b.blocks.pop()              # lifted in three, or its slot closes
    for ring in ([p for p in outer if p[0] < 45], [
            p for p in outer if p[0] > 43 and p[1] > 0] + [(43, 6.6)], [
            (43, -6.6)] + [p for p in outer if p[0] > 43 and p[1] < 0]):
        ring = [head @ Vector((*p, 0)) for p in ring]
        while len(ring) > 12:
            del ring[1:-1:2]
        b.blocks.append({**whole, "outline": [
            (round(2 * p.x) / 2, round(-2 * p.y) / 2) for p in ring]})
    b.lathe("block", "steel", [
        (8, -3.6), (9.4, -5), (13.2, -5), (14.6, -3.4), (14.6, 3.4),
        (13.2, 5), (9.4, 5), (8, 3.6), (8, -3.6)],
        place @ move(-47, 0, 0), 64, False)
    b.block("ring", place.translation.z - 6, place.translation.z + 6, "steel",
            ROUND_OUTLINE)


def gas_station(b):
    """The shop, with a giant pump lying on its roof."""
    deck = b.shell("cream", "red", "red", "cream", 5, 6, 5)
    for x in (-29, 29):
        b.window(0, x, 5, 30, 16, "white", "glow", 2, False)
    b.panel(0, "red", 0, 0, 23, 24, 1.8, 0.7)
    b.panel(0, "glow", 0, 0, 17, 21, 2.2, 0.2)
    b.panel(0, "red", 0, 0, 1.6, 21, 2.9, 0.3, 0.4)
    for side in (1, 2, 3):
        for x in ((-16, 16) if side % 2 else (-28, 0, 28)):
            b.window(side, x, 7, 17, 12, "white",
                     "glow" if side == 1 else "glass", 1)
    b.awnings((9,), ("red", "white"), 1.8)
    fuel_pump(b, move(-25, 1, deck, 9))
    b.sign("FUEL", 21, -19, deck + 3, 46, 17, "red", "white", 22, 2.1)
    b.block("sign", deck, deck + 7, "red")
    b.fan(34, 15, deck, 7)


def fuel_pump(b, place):
    """On its back: a red cabinet, cream face, black hose and its nozzle."""
    b.prism("block", "red", rounded(31, 7, 2.4, at=(0, -21.5)), 0, 12, place,
            1.8)
    b.prism("block", "red", rounded(25, 43, 5.5, at=(0, 1.5)), 0, 13, place,
            2.6)
    b.prism("block", "cream", rounded(18.4, 32, 3, at=(0, 2.5)), 11, 14.4,
            place, 0.9)
    b.prism("block", "glass", rounded(13.4, 9, 1.6, at=(0, 11.5)), 13, 15,
            place, 0.4)
    for x in (-3.4, 0, 3.4):            # the figures, as plain bars
        b.prism("block", "glow", rounded(1.7, 5, 0.6, at=(x, 11.5)), 14, 15.3,
                place, 0.2)
    drop = [(0, 6.4)] + [(4.1 * math.cos(a), 4.1 * math.sin(a)) for a in (
        math.radians(145 + 250 * i / 24) for i in range(25))]
    b.prism("block", "red", drop, 14, 15.4, place @ move(0, -4.4, 0), 0.3)
    b.block("pump", place.translation.z, place.translation.z + 14, "red",
            ROUND_OUTLINE)
    b.tube("block", "tyre", [place @ Vector(p) for p in spline([
        (11, 17, 8), (18, 20, 7), (24, 15, 5), (24.6, 4, 3), (22.6, -7, 3),
        (18, -9.5, 5), (16.6, -4, 7), (16.4, 0, 8)], 8)], 1.9, 14)
    b.prism("block", "red", rounded(4.6, 10, 1.8, at=(16.4, 3.4)), 5.5, 11,
            place, 1.2)                 # the nozzle, in its holder
    b.tube("block", "chrome", [place @ Vector(p) for p in (
        (16.4, 8, 8.4), (16, 11.6, 8.4), (13.4, 13.6, 8.4))], 1.4, 12)
    b.block("hose", place.translation.z, place.translation.z + 9, "tyre")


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
    "apartments": ("apartments", {}, {}),
    "apartments_mint": ("apartments", {
        "coral": "mint", "teal": "burgundy", "cream": "white"},
        {"ornament": "cactus"}),
    "apartments_blue": ("apartments", {"coral": "powder", "teal": "orange"},
                        {"ornament": "cat"}),
    "terrace": ("terrace", {}, {}),
    "terrace_slate": ("terrace", {
        "claytile": "slatetile", "clayridge": "slateridge", "coral": "rose",
        "butter": "powder", "teal": "ivory", "ivory": "mint",
        "navy": "burgundy"}, {}),
    "terrace_ochre": ("terrace", {
        "claytile": "ochretile", "clayridge": "ochreridge", "coral": "green",
        "butter": "white", "teal": "burgundy", "ivory": "butter",
        "navy": "orange"}, {}),
    "dock": ("dock", {}, {}),
    "dock_navy": ("dock", {"teal": "navy", "sheet": "ivory", "rust": "zinc"},
                  {"ornament": "coil", "line": "ROPES"}),
    "hotel": ("hotel", {}, {}),
    "hotel_rose": ("hotel", {"blue": "raspberry", "white": "ivory"},
                   {"ornament": "suitcase"}),
    "hotel_green": ("hotel", {"blue": "green", "white": "mint"},
                    {"ornament": "key"}),
    "containers": ("containers", {}, {}),
    "containers_red": ("containers", {
        "orange": "red", "teal": "butter", "burgundy": "navy"},
        {"line": "TOMATO"}),
    "containers_green": ("containers", {
        "orange": "green", "teal": "powder", "burgundy": "coral"},
        {"line": "CHEESE"}),
    "bakery_gelato": ("bakery", {"brown": "rose", "butter": "mint"},
                      {"ornament": "cone", "line": "GELATO"}),
    "bakery_ices": ("bakery", {"brown": "blue", "butter": "ivory"},
                    {"ornament": "lolly", "line": "ICES"}),
    "barn": ("barn", {}, {}),
    "greenhouse": ("greenhouse", {}, {}),
    "villa": ("villa", {}, {}),
    "arena": ("arena", {}, {}),
    "terminal": ("terminal", {}, {}),
    "hangar": ("hangar", {}, {}),
    "tower": ("tower", {}, {}),
    "clubhouse": ("clubhouse", {}, {}),
    "dancehall": ("dancehall", {}, {}),
    "lighthouse": ("lighthouse", {}, {}),
    "windmill": ("windmill", {}, {}),
    "garage": ("garage", {}, {}),
    "gas_station": ("gas_station", {}, {}),
}
BUILDERS = {"pizzeria": pizzeria, "house": house, "bakery": bakery,
            "office": office, "warehouse": warehouse, "clock": clock,
            "market": market, "flats": flats, "plain": plain,
            "apartments": apartments, "terrace": terrace, "dock": dock,
            "hotel": hotel, "containers": containers, "barn": barn,
            "greenhouse": greenhouse, "villa": villa, "arena": arena,
            "terminal": terminal, "hangar": hangar, "tower": control_tower,
            "clubhouse": clubhouse, "dancehall": dancehall,
            "lighthouse": lighthouse, "windmill": windmill,
            "garage": garage, "gas_station": gas_station}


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
        return self.frame((width, depth), self.row.get("texels", ROOF_TEXELS),
                          samples, path)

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
        # The building over and behind it would leave the cloth black.
        for name, ob in self.studio.parts.items():
            ob.hide_render = name.split("_")[0] != "awning"
        for side, x, *_ in self.row["awnings"]:
            turn = Matrix.Rotation(side * math.pi / 2, 3, "Z")
            out = turn @ Vector((0.0, -1.0, 0.0))
            at = turn @ Vector((x, -(self.row["size"][1 - side % 2]
                                     + AWNING_CELL) / 2, 0.0)) / METRE
            self.light((out.x, out.y, 1.6), FILL if side < 2 else 0.0)
            self.camera.rotation_euler = (0.0, 0.0, side * math.pi / 2)
            self.camera.location = (at.x, at.y, 40.0)
            rows.append(self.frame(cell, ROOF_TEXELS, samples, path))
        for ob in self.studio.parts.values():
            ob.hide_render = False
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
            if scene.row["awnings"]:
                write_picture(base + "_awning.png",
                              scene.awning(samples, path), False)
            for block in scene.building.blocks:
                side = ("#%02X%02X%02X" % tuple(block["colour"])
                        if block["colour"] else "slope")
                print("block", name, block["name"], block["low"],
                      block["high"], side,
                      " ".join(f"{x:g},{y:g}" for x, y in block["outline"]),
                      flush=True)


main()
