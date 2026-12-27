"""Renders the couriers' portraits for the interface (DESIGN.md "Interface").

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_portraits.py -- [--out DIR] [--out2x DIR]
        [--only woman|man] [--samples N]

DIR is assets/ui/ by default. Writes portrait_woman.png and portrait_man.png,
96 x 108 dots, and with --out2x the same pictures again in dots of half the
size, 192 x 216, in another folder. Colours are of 16 bits, clear around the
person, with a hard outline; inside it each dot is the mean of what it covers.

It needs nothing else: the two people, who are nobody real, their hair and
their clothes are all built here from numbers. A head is a smooth surface over
a cage of points (HEAD), on which `shape` raises the features; WOMAN and MAN
say how they differ. Hair, brows, lashes and the beard are strands. Needs
Blender 4.3 and some five minutes for each on four threads; no numpy, no
downloads.
"""

import array
import math
import os
import random
import struct
import sys
import tempfile
import zlib

import bpy
from mathutils import Vector, noise

U = 0.01                            # Blender units to a mm: 1 is 10 cm


# --- Numbers.

def clamp(v, low=0.0, high=1.0):
    return low if v < low else high if v > high else v


def smooth(v, low=0.0, high=1.0):
    t = clamp((v - low) / (high - low))
    return t * t * (3 - 2 * t)


def bell(d, wide):
    q = d / wide
    return math.exp(-q * q) if -4 < q < 4 else 0.0


def mix(a, b, t):
    return a + (b - a) * t


def table(stops, at):
    """A smooth curve through (place, value) stops (monotone slopes)."""
    if at <= stops[0][0]:
        return stops[0][1]
    if at >= stops[-1][0]:
        return stops[-1][1]
    i = 1
    while stops[i][0] < at:
        i += 1
    (x0, y0), (x1, y1) = stops[i - 1], stops[i]
    slope = (y1 - y0) / (x1 - x0)

    def tangent(j):
        if j == 0 or j == len(stops) - 1:
            return 0.0
        a = (stops[j][1] - stops[j - 1][1]) / (stops[j][0] - stops[j - 1][0])
        b = (stops[j + 1][1] - stops[j][1]) / (stops[j + 1][0] - stops[j][0])
        return 0.0 if a * b <= 0 else 2 * a * b / (a + b)
    h, t = x1 - x0, (at - x0) / (x1 - x0)
    return ((1 + 2 * t) * (1 - t) ** 2 * y0 + t * (1 - t) ** 2 * h *
            tangent(i - 1) + t * t * (3 - 2 * t) * y1 -
            t * t * (1 - t) * h * tangent(i))


def smax(a, b, k):
    h = clamp(0.5 + 0.5 * (a - b) / k)
    return mix(b, a, h) + k * h * (1 - h)


def weights(t, tight=0.55):
    """Between a curve through the points and a B-spline near them."""
    s, t2, t3 = 1 - t, t * t, t * t * t
    through = (-0.5 * t + t2 - 0.5 * t3, 1 - 2.5 * t2 + 1.5 * t3,
               0.5 * t + 2 * t2 - 1.5 * t3, -0.5 * t2 + 0.5 * t3)
    near = (s * s * s / 6, (3 * t3 - 6 * t2 + 4) / 6,
            (-3 * t3 + 3 * t2 + 3 * t + 1) / 6, t3 / 6)
    return [mix(b, a, tight) for a, b in zip(through, near)]


def across(cage, c):
    """The line that a cage's rows make at one column. A row is half a ring:
    its first and last columns are on the plane of symmetry."""
    last, ci, out = len(cage[0]) - 1, math.floor(c), []
    wc = weights(c - ci)
    for row in cage:
        x = y = z = 0.0
        for i in range(4):
            k, side = ci - 1 + i, 1
            if k < 0:
                k, side = -k, -1
            elif k > last:
                k, side = 2 * last - k, -1
            p, w = row[k], wc[i]
            x += w * p[0] * side
            y += w * p[1]
            z += w * p[2]
        out.append((x, y, z))
    return [out[0]] + out + [out[-1]] * 2


def along(line, r):
    """A place on such a line."""
    r = min(max(r, 0), len(line) - 3 - 1e-6)
    i = int(r)
    a, b, c, d = weights(r - i)
    p, q, s, t = line[i:i + 4]
    return (a * p[0] + b * q[0] + c * s[0] + d * t[0],
            a * p[1] + b * q[1] + c * s[1] + d * t[1],
            a * p[2] + b * q[2] + c * s[2] + d * t[2])


# --- The head. In mm: x to a side, f forwards from the ears, z up from the
# chin. All faces are shaped on the same average head and then stretched.

def at(z, *pairs):
    return [(x, f, z) for x, f in pairs]


HEAD = [
    at(-150, (0, 52), (24, 52), (52, 48), (84, 38), (112, 16), (130, -20),
       (125, -60), (80, -92), (0, -100)),
    at(-108, (0, 38), (16, 37), (34, 32), (54, 20), (74, 2), (88, -22),
       (86, -48), (56, -78), (0, -90)),
    at(-75, (0, 30), (13, 29), (26, 24), (39, 13), (49, -3), (56, -20),
       (56, -40), (41, -68), (0, -80)),
    at(-40, (0, 37), (12, 35), (24, 28), (35, 17), (44, 2), (50, -15),
       (51, -35), (38, -62), (0, -75)),
    [(0, 46, -13), (10, 45, -13), (20, 40, -12), (30, 29, -11), (40, 11, -8),
     (48, -9, -6), (50, -32, -5), (37, -60, -5), (0, -73, -5)],
    [(0, 66, -2), (11, 65, -2), (22, 57, -1), (32, 40, 3), (40, 21, 9),
     (47, -3, 15), (51, -30, 14), (38, -60, 14), (0, -73, 14)],
    [(0, 88, 0.5), (11, 86, 1), (22, 76, 2), (36, 53, 8), (46, 29, 17),
     (52, 2, 28), (54, -28, 31), (40, -62, 32), (0, -76, 32)],
    [(0, 97, 10), (12, 95, 10), (26, 83, 11), (40.5, 61, 15), (51, 36, 25),
     (57, 7, 38), (57, -26, 46), (42, -66, 50), (0, -81, 50)],
    at(24, (0, 94), (13, 92.5), (29, 83), (45, 63), (56, 38), (61, 7),
       (62, -28), (46, -70), (0, -87))[:4] +
    [(56, 38, 34), (61, 7, 48), (62, -28, 58), (46, -70, 64), (0, -87, 64)],
    at(43, (0, 99.5), (13, 97.5), (31, 86), (48.5, 65), (59, 40), (64, 7),
       (66, -28), (50, -74), (0, -91))[:4] +
    [(59, 40, 48), (64, 7, 59), (66, -28, 70), (50, -74, 76), (0, -91, 76)],
    at(62, (0, 99), (13, 97), (32, 88.5), (51.5, 68), (61.5, 42), (66, 7),
       (69, -28), (53, -77), (0, -94))[:4] +
    [(61.5, 42, 64), (66, 7, 71), (69, -28, 82), (53, -77, 88), (0, -94, 88)],
    at(80, (0, 95.5), (13, 93.5), (32, 88), (53, 71), (63.5, 43), (67.5, 7),
       (71, -28), (55, -78), (0, -95))[:4] +
    [(63.5, 43, 80), (67.5, 7, 84), (71, -28, 94), (55, -78, 100),
     (0, -95, 100)],
    at(98, (0, 92.5), (13, 89), (32, 84), (54, 69), (64.5, 41), (69, 6),
       (72.5, -28), (56, -78), (0, -95))[:5] +
    [(69, 6, 98), (72.5, -28, 106), (56, -78, 111), (0, -95, 111)],
    at(114, (0, 92), (13, 86), (32, 79), (54, 64.5), (64, 38), (70, 5),
       (73.5, -28), (57, -77), (0, -94))[:5] +
    [(70, 5, 113), (73.5, -28, 119), (57, -77, 122), (0, -94, 122)],
    at(131, (0, 96), (13, 95.5), (32, 91.5), (54, 72), (63.5, 40), (71, 4),
       (74, -28), (57, -75), (0, -91)),
    at(150, (0, 97), (14, 96), (33, 90), (53, 71), (64, 41), (72, 4),
       (74, -28), (55, -71), (0, -86)),
    at(171, (0, 90), (14, 88.5), (32, 82), (51, 64), (62, 37), (69, 3),
       (70, -28), (50, -63), (0, -76)),
    at(192, (0, 71), (12, 70), (27, 64), (42, 49), (52, 28), (57, 1),
       (57, -26), (40, -51), (0, -61)),
    at(207, (0, 42), (8, 41), (18, 37), (28, 28), (34, 15), (37, -1),
       (36, -20), (25, -35), (0, -41)),
    at(213, (0, 10), (2, 10), (4, 8), (6, 4), (8, 0), (8, -6), (7, -10),
       (4, -14), (0, -16)),
]
CHIN, BROW = 7, 14                  # rows
FACE_Z = [p[0][2] for p in HEAD]

EYE = (31.0, 75.5, 113.0)           # the middle of the ball
BALL, LID = 12.0, 13.1
INNER, OUTER = 16.2, 45.6           # the corners of the eye

WOMAN = {
    "stretch": (1.0, 0.99, 0.965), "jaw": 0.93, "brow": -0.3, "alar": 0.94,
    "nose": 0.94, "bridge": 0.92, "lips": 1.22, "mouth": 23.6, "open": 0.98,
    "tilt": 1.5, "fold": 4.2, "crease": 0.22, "chin": 0.0, "larynx": 0.0,
    "cheek": 1.0, "smile": 1.7, "tip": 1.4, "hollow": 0.2,
}
MAN = {
    "stretch": (1.045, 1.04, 1.055), "jaw": 1.09, "brow": 1.0, "alar": 1.30,
    "nose": 0.98, "bridge": 1.25, "lips": 1.38, "mouth": 27.5, "open": 0.90,
    "tilt": 0.6, "fold": 3.2, "crease": 0.6, "chin": 1.0, "larynx": 1.0,
    "cheek": 0.6, "smile": 1.3, "tip": 0.0, "hollow": 0.9,
}


def lids(who, x):
    """The edges of the lids over x: low, high. The same outside the eye."""
    t = clamp((x - INNER) / (OUTER - INNER))
    base = EYE[2] - 1.6 + (1.6 + who["tilt"]) * t
    up = 5.7 * who["open"] * (math.sin(math.pi * t ** 0.80)) ** 0.72
    down = 3.9 * who["open"] * (math.sin(math.pi * t ** 1.18)) ** 0.85
    return base - down - 0.12, base + up + 0.12


NOSE = [(57, 0, 0), (60.5, 0.4, 0), (62, 2.2, 0.6), (64, 8.0, -0.6),
        (66, 13.2, -1.4), (68, 17.0, -1.2), (71, 20.0, -0.4), (74, 20.9, 0),
        (77, 19.6, 0), (80, 17.3, 0), (90, 11.4, 0), (100, 6.4, 0),
        (108, 2.6, 0),
        (117, 0, 0)]
NOSE_F = [(v, f) for v, f, _ in NOSE]
NOSE_Z = [(v, z) for v, _, z in NOSE]
NOSE_WIDE = [(60, 11), (66, 10.6), (71, 10), (76, 9.8), (82, 9.4), (90, 8.6),
             (100, 8.0), (110, 8.4), (117, 9)]
UPPER = [(0, -4.6), (0.10, -1.2), (0.22, 0.9), (0.5, 2.9), (0.85, 2.4),
         (1.0, 1.7), (1.25, 0.6), (1.8, 0)]
LOWER = [(0, -4.6), (0.10, -0.9), (0.24, 1.7), (0.5, 4.0), (0.8, 2.9),
         (1.0, 1.1), (1.35, -0.5), (2.0, -0.4), (2.6, 0)]


def lips(who, x):
    """The line of the mouth over x, and how high each lip is there."""
    s = clamp(x / who["mouth"])
    line = (43.0 - 0.7 * bell(x, 4) + 0.7 * bell(x - 9, 6) +
            who["smile"] * s ** 4)
    upper = (7.6 * (1 - s ** 1.9) - 1.0 * bell(x, 2.4) +
             0.7 * bell(x - 5.5, 3)) * who["lips"]
    lower = 8.6 * (1 - s ** 2.6) ** 0.8 * who["lips"]
    return line, max(0.25, upper), max(0.25, lower)


def warp(who, x, z):
    """Moves the rows so that they run along the lids and the mouth."""
    line = lips(who, x)[0]
    dz = (line - 43.0) * smooth(1 - abs(z - 43) / 14)
    if 100 < z < 130:
        low, high = lids(who, x)
        away = smooth(1 - max(0.0, INNER - x) / 6) * smooth(
            1 - max(0.0, x - OUTER) / 8)
        if z >= 114:
            dz += (high - 114) * away * (1 - smooth(z, 114, 130))
        elif z <= 112:
            dz += (low - 112) * away * smooth(z, 100, 112)
        else:
            dz += mix(low - 112, high - 114, (z - 112) / 2) * away
    return dz


def shape(who, x, f, z):
    """The features over the smooth head, for x >= 0. Also gives how much of
    the lips' red there is."""
    red = 0.0
    if f > 0 and 0 < z < 160:
        # The big forms.
        f += (1.5 + 2.5 * who["brow"]) * bell(z - 130, 7) * bell(x - 27, 17)
        f -= (0.8 * who["brow"]) * bell(z - 131, 7) * bell(x, 6)
        f -= 3.6 * bell(x - 15.5, 6) * bell(z - 119, 7)
        f -= 1.6 * bell(x - 47, 8) * bell(z - 119, 8)
        b = bell(x - 49, 12) * bell(z - 95, 10) * who["cheek"]
        f, x = f + 2.0 * b, x + 1.4 * b
        b = bell(x - 51, 13) * bell(z - 58, 13)
        b *= smooth(f, 0, 25) * who["hollow"]
        f, x = f - 1.6 * b, x - 1.4 * b
        f += 1.6 * bell(x - 33, 11) * bell(z - 80, 12) * who["cheek"]
        f -= 0.5 * bell(x - (18 + (102 - z) * 0.6), 4) * bell(z - 99, 7)
        # From the nose to the corner of the mouth.
        if 36 < z < 76:
            line = 20.5 + (72 - z) * 0.40 + 0.004 * (72 - z) ** 2
            deep = who["crease"] * smooth(z, 38, 50) * (1 - smooth(z, 68, 76))
            f += deep * (1.5 * bell(x - line - 4.5, 4.5) - 1.5 * bell(
                x - line, 2.0))
        # The chin.
        f += (1.6 + 1.2 * who["chin"]) * bell(x, 12) * bell(z - 11, 9)
        f += 1.2 * who["chin"] * bell(x - 11, 6) * bell(z - 9, 7)
        # Philtrum.
        tall = smooth(z, 48, 52) * (1 - smooth(z, 58, 62))
        f += tall * (0.8 * bell(x - 4.6, 2.0) - 0.9 * bell(x, 2.4))
        # The mouth.
        wide = who["mouth"]
        if x < wide + 8 and 18 < z < 64:
            line, up, down = lips(who, x)
            s = x / wide
            full = 1 - clamp(s) ** 3
            shut = 1 - smooth(s, 0.93, 1.06)
            t = z - line
            y = table(UPPER, t / up) if t > 0 else table(LOWER, -t / down)
            if y < 0 and abs(t) < 2.2:      # the slit is as thin all along
                y = min(0.0, y) * shut * mix(0.6, 1.0, full)
            else:
                y *= full * who["lips"]
            f += y
            f -= 1.5 * bell(x - wide - 1.5, 5.0) * bell(t, 6)
            if s < 1.0:
                edge = 0.7
                red = (smooth(up - t, -edge, edge) if t > 0 else
                       smooth(down + t, -edge, edge * 1.6))
                red *= 1 - smooth(s, 0.93, 1.0)
        # The nose.
        if x < 34 and 56 < z < 118:
            z0 = z
            a = table(NOSE_WIDE, z0) * mix(
                who["alar"], who["bridge"], smooth(z0, 74, 92))
            w = math.exp(-(abs(x) / a) ** mix(2.0, 2.5, smooth(z0, 72, 88)))
            wing = 12.8 * who["alar"]
            f += w * table(NOSE_F, z0) * who["nose"]
            z += w * (table(NOSE_Z, z0) + who["tip"] * bell(z0 - 70, 7))
            f += 1.2 * bell(x - 3.4, 4.8) * bell(
                z0 - 72.5, 5.5)
            under = smooth(z0, 59, 62) * (1 - smooth(z0, 66, 70))
            z += under * (1.7 * bell(x - 7.4 * who["alar"], 3.0) - 0.7 * bell(
                x, 2.6))
            q = ((x - wing) / (6.4 * who["alar"] ** 0.5)) ** 2 + (
                (z0 - 69.0) / 7.2) ** 2
            if q < 1:
                b = (1 - q) ** 0.62
                f, x = f + 6.2 * b, x + 1.6 * b
            f -= 1.5 * bell(math.sqrt(q) - 1.12, 0.17) * smooth(
                x, wing - 1, wing + 4)
            qx = x - 7.2 * who["alar"]
            qz = z0 - 64.0 - 0.10 * qx
            q = (qx / (4.2 * who["alar"])) ** 2 + (qz / 1.45) ** 2
            if q < 1:
                b = smooth(1 - q, 0, 0.6)
                f, z = f - 7.0 * b, z + 5.5 * b
        # The eye.
        px, pz = x - EYE[0], z - EYE[2]
        far = px * px + pz * pz
        if far < 26 ** 2:
            far = math.sqrt(far)
            ball = EYE[1] + (math.sqrt(LID * LID - far * far) if far < 12.2
                             else 4.77 - 2.56 * (far - 12.2))
            low, high = lids(who, x)
            if ball > f - 5.5:
                f = smax(f, ball, 3.0 if z > 113 else mix(
                    3.0, 5.5, smooth(113 - z, 0, 6)))
            inside = smooth(x, INNER - 5, INNER + 3) * (
                1 - smooth(x, OUTER - 1, OUTER + 6))
            fold = high + who["fold"] * (0.55 + 0.45 * math.sin(
                math.pi * clamp((x - INNER) / (OUTER - INNER))))
            if z > high:
                f -= 1.5 * inside * bell(z - fold, 0.95)
                f += 1.5 * inside * bell(z - fold - 3.2, 2.6)
            else:
                f -= 0.2 * inside * bell(z - low + 5.5, 1.8)
                f += 0.4 * inside * bell(z - low + 2.2, 1.6)
            if INNER < x < OUTER and low < z < high:
                deep = min(z - low, high - z)
                ball = EYE[1] + math.sqrt(max(0.0, BALL * BALL - far * far))
                f = mix(f, ball - 2.5, smooth(deep, 0.05, 0.9))
    return x, f, z, red


def cage_of(who):
    out = []
    for i, row in enumerate(HEAD):
        wide = mix(1.0, who["jaw"], smooth(i, 4, 6) * (1 - smooth(i, 8, 12)))
        neck = 1.0 + 0.13 * who["brow"] * (1 - smooth(i, 3, 6))
        if who is WOMAN and i < 6:
            neck = mix(0.90, 1.0, smooth(i, 3, 6))
        out.append([(x * wide * neck, mix(-20, f, neck) if i < 5 else f, z)
                    for x, f, z in row])
    return out


def rows_of():
    """Where the rows of the mesh are, along the cage's rows."""
    def row_at(z):
        i = CHIN
        while FACE_Z[i + 1] < z:
            i += 1
        return i + (z - FACE_Z[i]) / (FACE_Z[i + 1] - FACE_Z[i])
    out = [i * 0.25 for i in range(12)] + [3 + i * 0.1 for i in range(40)]
    z = 10.0
    while z < 131:
        out.append(row_at(z))
        fine = min(abs(z - 43) / 8, abs(z - 113) / 9, abs(z - 65) / 6)
        z += clamp(0.42 + 0.35 * (fine - 0.4), 0.42, 1.1)
    # Rows that lie exactly on the lids and in the mouth.
    for z in (43.0, 112.0, 114.0, 111.8, 114.2, 112.2, 113.8):
        r = row_at(z)
        i = min(range(len(out)), key=lambda k: abs(out[k] - r))
        out[i] = r
    out += [BROW + i * 0.12 for i in range(1, 46)]
    return sorted(set(out))


def columns_of():
    out, c = [], 0.0
    while c < 8:
        out.append(c)
        c += (0.045 if c < 1.5 else 0.033 if c < 3 else 0.05 if c < 4
              else 0.10)
    return out + [8.0]


def head_mesh(who):
    """Points of the whole head in mm, faces, and the lips' red."""
    cage, rows, columns = cage_of(who), rows_of(), columns_of()
    half = len(columns)
    lines, grid = [across(cage, c) for c in columns], []
    for r in rows:
        line = []
        for c, curve in zip(columns, lines):
            x, f, z = along(curve, r)
            if 7 < r < 14 and c < 5:
                for _ in range(2):
                    want = z if _ else z + warp(who, x, z)
                    if not _:
                        goal = want
                    x1, f1, z1 = along(curve, r + 0.02)
                    slope = (z1 - z) / 0.02
                    r2 = r + (goal - z) / slope if abs(slope) > 1 else r
                    x, f, z = along(curve, r2)
                    r = r2 if _ == 0 else r
                r = rows[len(grid)]
            line.append(shape(who, max(0.0, x), f, z))
        grid.append(line)
    points, reds = [], []
    wide = 2 * half - 2
    for line in grid:
        ring = [(p, 1) for p in line] + [(p, -1) for p in line[-2:0:-1]]
        for (x, f, z, red), side in ring:
            points.append((x * side, f, z))
            reds.append(red)
    faces = [(j * wide + i, j * wide + (i + 1) % wide,
              (j + 1) * wide + (i + 1) % wide, (j + 1) * wide + i)
             for j in range(len(grid) - 1) for i in range(wide)]
    return points, faces, reds


def stretched(who, p):
    """From the average head to this one's; nobody's halves are the same."""
    x, f, z = p
    sx, sf, sz = who["stretch"]
    lean = 0.9 * smooth(z, 20, 120) * bell(f - 100, 60)
    x += 0.7 * bell(z - 60, 35) * bell(f - 100, 40) - 0.3 * lean
    z += 0.007 * x * bell(z - 60, 45) * bell(f - 90, 40)
    if x > 0:
        z += 0.7 * bell(z - 122, 16) * smooth(x, 8, 25) * smooth(f, 20, 60)
    return x * sx, f * sf, z * sz


def place(who, p):
    """In Blender's space: the face looks along -y."""
    x, f, z = stretched(who, p)
    return x * U, -f * U, z * U


def mesh_of(name, points, faces, material=None, levels=0):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points, [], faces)
    mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
    if material:
        mesh.materials.append(material)
    made = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(made)
    if levels:
        more = made.modifiers.new("fine", "SUBSURF")
        more.levels = more.render_levels = levels
    return made


# --- Materials.

SKIN = {"woman": (0.62, 0.345, 0.225), "man": (0.215, 0.098, 0.055)}
LIPS = {"woman": (0.50, 0.150, 0.130), "man": (0.205, 0.068, 0.056)}
RED, CREAM = (0.44, 0.016, 0.014), (0.70, 0.60, 0.43)


def paint(kind, name, **given):
    """A material of one principled shader. `colour` may be "points", the
    mesh's own; `bumps` are (scale to a mm, height in mm, detail)."""
    made = bpy.data.materials.new(name)
    made.use_nodes = True
    tree = made.node_tree
    tree.nodes.clear()
    end = tree.nodes.new("ShaderNodeOutputMaterial")
    main = tree.nodes.new("ShaderNodeBsdfPrincipled")
    tree.links.new(main.outputs[0], end.inputs["Surface"])
    where = tree.nodes.new("ShaderNodeNewGeometry").outputs["Position"]

    def noisy(scale, detail, kind="Noise"):
        n = tree.nodes.new(f"ShaderNodeTex{kind}")
        tree.links.new(where, n.inputs["Vector"])
        n.inputs["Scale"].default_value = scale / U
        if kind == "Noise":
            n.inputs["Detail"].default_value = detail
        return n.outputs[0]
    colour = given.pop("colour", (0.5, 0.5, 0.5))
    if colour == "points":
        n = tree.nodes.new("ShaderNodeAttribute")
        n.attribute_name = "colour"
        colour = n.outputs["Color"]
        for scale, low, high in given.pop("mottle", ()):
            t = tree.nodes.new("ShaderNodeMapRange")
            tree.links.new(noisy(scale, 3.0), t.inputs["Value"])
            for k, v in (("From Min", 0.3), ("From Max", 0.7),
                         ("To Min", low), ("To Max", high)):
                t.inputs[k].default_value = v
            # Blood is seen more in green and blue than in red.
            split = tree.nodes.new("ShaderNodeCombineXYZ")
            root = tree.nodes.new("ShaderNodeMath")
            root.operation, root.inputs[1].default_value = "POWER", 0.4
            tree.links.new(t.outputs[0], root.inputs[0])
            tree.links.new(root.outputs[0], split.inputs[0])
            tree.links.new(t.outputs[0], split.inputs[1])
            tree.links.new(t.outputs[0], split.inputs[2])
            n = tree.nodes.new("ShaderNodeVectorMath")
            n.operation = "MULTIPLY"
            tree.links.new(colour, n.inputs[0])
            tree.links.new(split.outputs[0], n.inputs[1])
            colour = n.outputs[0]
        tree.links.new(colour, main.inputs["Base Color"])
    else:
        main.inputs["Base Color"].default_value = (*colour, 1.0)
    normal = None
    for scale, high, detail in given.pop("bumps", ()):
        n = tree.nodes.new("ShaderNodeBump")
        n.inputs["Distance"].default_value = high * U
        n.inputs["Strength"].default_value = 1.0
        tree.links.new(noisy(scale, detail, "Voronoi" if detail < 0
                             else "Noise"), n.inputs["Height"])
        if normal:
            tree.links.new(normal, n.inputs["Normal"])
        normal = n.outputs[0]
    if normal:
        tree.links.new(normal, main.inputs["Normal"])
    shine = given.pop("shine", None)
    if shine:                           # roughness from the points
        n = tree.nodes.new("ShaderNodeAttribute")
        n.attribute_name = "rough"
        tree.links.new(n.outputs["Fac"], main.inputs["Roughness"])
    if kind == "skin":
        main.inputs["Subsurface Weight"].default_value = 1.0
        main.inputs["Subsurface Radius"].default_value = (1.0, 0.36, 0.20)
    for k, v in given.items():
        main.inputs[k.replace("_", " ")].default_value = v
    return made


def hair_paint(name, melanin, redness, rough=0.32):
    made = bpy.data.materials.new(name)
    made.use_nodes = True
    tree = made.node_tree
    tree.nodes.clear()
    end = tree.nodes.new("ShaderNodeOutputMaterial")
    n = tree.nodes.new("ShaderNodeBsdfHairPrincipled")
    n.parametrization = "MELANIN"
    for k, v in (("Melanin", melanin), ("Melanin Redness", redness),
                 ("Roughness", rough), ("Radial Roughness", 0.45),
                 ("Random Color", 0.35), ("Random Roughness", 0.2)):
        n.inputs[k].default_value = v
    tree.links.new(n.outputs[0], end.inputs["Surface"])
    return made


def coloured(made, colours, roughs=None):
    mesh = made.data
    layer = mesh.attributes.new("colour", "FLOAT_COLOR", "POINT")
    layer.data.foreach_set("color", [v for c in colours for v in (*c, 1.0)])
    if roughs:
        layer = mesh.attributes.new("rough", "FLOAT", "POINT")
        layer.data.foreach_set("value", roughs)
    return made


def times(colour, *others):
    out = list(colour)
    for tint, much in others:
        out = [a * mix(1.0, b, much) for a, b in zip(out, tint)]
    return out


# --- Skin: its colours and shine by the place on the average head.

def brow_line(who, x):
    """The middle and the half height of an eyebrow over x."""
    t = (x - 9.0) / 43.0
    if who is WOMAN:
        return (table([(0, 126.5), (0.35, 130.5), (0.66, 133.5), (1, 129.0)],
                      t), table([(0, 2.6), (0.3, 2.7), (0.7, 1.9), (1, 0.5)],
                                t))
    return (table([(0, 126.5), (0.35, 129.8), (0.68, 132.0), (1, 127.0)], t),
            table([(0, 3.8), (0.3, 4.1), (0.7, 3.3), (1, 1.0)], t))


def brow_at(who, x, f, z):
    if f < 30 or not 8 < x < 54:
        return 0.0
    middle, half = brow_line(who, x)
    return (1 - smooth(abs(z - middle), half * 0.55, half * 1.25)) * smooth(
        x, 8, 14) * (1 - smooth(x, 47, 54))


def beard_at(who, x, f, z, red):
    """How dense the man's beard is."""
    if who is WOMAN or z > 112 or z < -14 or f < 2:
        return 0.0
    line, up, down = lips(who, x)
    # From the sideburn down the cheek, to the corner of the mouth.
    top = table([(20, 47), (30, 50), (40, 56), (50, 65), (58, 76), (62, 92),
                 (66, 118)], x)
    cheek = 1 - smooth(z, top - 3.5, top + 3.0)
    cheek *= smooth(z, -13, -3) * smooth(f, 4, 14)
    lip = 0.0
    if x < 34:
        roof = 60.5 - 0.022 * max(0.0, x - 8) ** 2
        lip = smooth(z, line + up + 0.6, line + up + 2.4) * (
            1 - smooth(z, roof - 1.5, roof + 1.5))
        if z > line and x < who["mouth"] + 1:
            cheek = 0.0
        if z <= line and x < who["mouth"] + 2:
            under = line - down - z
            cheek *= smooth(under, 0.8, 3.0) if x < 6 else mix(
                0.6, 1.0, smooth(x, 12, 22) + smooth(under, 7, 10)
            ) * smooth(under, 1.2, 4.5)
    return max(clamp(cheek), 1.5 * lip) * (1 - red)


def scalp_at(who, x, f, z):
    """How dense the hair of the head is."""
    if z < 60:
        return 0.0
    back = smooth(z, 62, 74) * (1 - smooth(f, -20, -12))
    side = smooth(z, 100, 108) * (1 - smooth(f, 26, 36))
    if who is WOMAN:
        side *= 0.30 * smooth(z, 108, 122) * (1 - smooth(f, 14, 32))
    return max(back, side)


def skin_at(name, who, x, f, z, red):
    """Colour and roughness; x >= 0."""
    base = SKIN[name]
    rosy, dark, pale = (1.06, 0.74, 0.70), (0.76, 0.66, 0.68), (1.06, 1.08,
                                                               1.02)
    if name == "man":
        rosy, dark, pale = (1.12, 0.92, 0.86), (0.66, 0.60, 0.60), (
            1.18, 1.18, 1.14)
    front = smooth(f, 10, 50)
    blush = front * (0.5 * bell(x - 42, 15) * bell(z - 84, 14) +
                     0.9 * bell(x, 15) * bell(z - 70, 8) +
                     0.45 * bell(x, 12) * bell(z - 10, 9))
    low, high = lids(who, clamp(x, INNER, OUTER))
    eye = front * bell(x - 31, 17) * (
        bell(z - high - 3, 5) if z > high else 0.8 * bell(low - z - 3, 5))
    edge = front * (1 - smooth(min(abs(z - low), abs(z - high)), 0.2, 1.1)
                    ) * smooth(x, INNER - 2, INNER + 1) * (
                        1 - smooth(x, OUTER, OUTER + 2))
    light = front * (0.5 * bell(x - 10, 22) * bell(z - 150, 18) + 0.4 * bell(
        x, 5) * bell(z - 92, 18) + 0.5 * bell(x - 30, 11) * bell(z - 93, 6))
    colour = times(base, (rosy, blush), (dark, 0.65 * eye), (pale, light),
                   ((1.0, 0.55, 0.5), 0.6 * edge),
                   ((0.16, 0.12, 0.11), (0.95 if name == "woman" else 0.6)
                    * edge * smooth(z, low + 1.5, high)),
                   ((0.70, 0.62, 0.60), 0.55 * bell(x, 17) * bell(
                       z - 63.5, 2.5) * front * 0.5))
    shadow = max(beard_at(who, x, f, z, red), brow_at(who, x, f, z) * 0.7,
                 scalp_at(who, x, f, z))
    colour = [mix(c, d, 0.80 * min(1.0, shadow)) for c, d in zip(colour, (
        0.030, 0.021, 0.016) if name == "man" else (0.16, 0.085, 0.055))]
    if red:
        lines = 1 + 0.5 * noise.noise((x * 1.3, z * 0.22, 2.0))
        colour = [mix(c, d * lines, red * 0.92)
                  for c, d in zip(colour, LIPS[name])]
    rough = 0.55 - front * (0.12 * bell(x, 20) * bell(z - 150, 25) +
                            0.06 * bell(x, 12) * bell(z - 78, 22) +
                            0.05 * bell(x - 45, 12) * bell(z - 95, 12))
    rough = mix(rough, 0.33, red) + 0.42 * min(
        1.0, shadow) - 0.12 * edge
    return colour, rough


# --- Eyes.

def turned_by(turn, p):
    """A place of the ball, which looks along f, turned to a side."""
    x, f, z = p
    c, s = math.cos(turn), math.sin(turn)
    return x * c + f * s, f * c - x * s, z


def eyes(name, who, gaze, looks):
    iris_edge = math.asin(5.75 / BALL)
    flat = BALL * math.cos(iris_edge) - 0.25
    tint, tint2 = (((0.075, 0.026, 0.009), (0.17, 0.066, 0.022))
                   if name == "woman" else
                   ((0.050, 0.018, 0.008), (0.115, 0.045, 0.018)))
    angles = [0.004] + [iris_edge * i / 26 for i in range(1, 27)] + [
        iris_edge + 0.012] + [iris_edge + 0.012 + (2.2 - iris_edge) * i / 40
                              for i in range(1, 41)]
    around = 96
    for side in (1, -1):
        middle = (EYE[0] * side, EYE[1], EYE[2])
        points, colours, shell = [], [], []
        for a in angles:
            r = BALL * math.sin(a)
            for i in range(around):
                b = math.tau * i / around
                x, z = r * math.cos(b), r * math.sin(b)
                f = BALL * math.cos(a)
                if a <= iris_edge:
                    f = flat - 0.5 * (1 - a / iris_edge)
                    streak = noise.noise((math.cos(b) * 9, math.sin(b) * 9,
                                          r * 0.35 + side * 7))
                    k = clamp(0.45 + 0.7 * streak + 0.35 * bell(r - 3.0, 0.9))
                    c = [mix(p, q, k) for p, q in zip(tint, tint2)]
                    c = times(c, ((0.10,) * 3, smooth(r, 4.7, 5.7)),
                              ((0.02,) * 3, 1 - smooth(r, 1.9, 2.35)))
                else:
                    vein = noise.noise((x * 0.8, z * 2.2, side * 3.0))
                    c = times((0.66, 0.61, 0.57) if name == "woman" else
                              (0.56, 0.49, 0.43),
                              ((1.0, 0.70, 0.64), clamp(
                                  smooth(abs(x), 6, 12) * (0.5 + vein))),
                              ((0.45, 0.40, 0.38), 1 - smooth(
                                  r if a < 1.5 else 12, 5.7, 6.6)))
                seen = turned_by(gaze, (x, f, z))
                # Its sides turn away, and the upper lid shades it.
                high = lids(who, clamp(EYE[0] + seen[0] * side, INNER, OUTER)
                            )[1] - EYE[2]
                c = times(c, ((0.42, 0.36, 0.35), max(
                    0.9 * (1 - smooth(high - z, 0.0, 3.2)),
                    0.7 * smooth(abs(seen[0]), 8.5, 13))))
                points.append(seen)
                colours.append(c)
                bulge = 1.1 * smooth(1 - r / 7.0, 0, 0.8) if a < 1 else 0
                shell.append(turned_by(gaze, (
                    x * 1.006, BALL * 1.006 * math.cos(a) + bulge,
                    z * 1.006)))
        n = len(angles)
        faces = [(j * around + i, j * around + (i + 1) % around,
                  (j + 1) * around + (i + 1) % around, (j + 1) * around + i)
                 for j in range(n - 1) for i in range(around)]
        faces.append(tuple(range(around)))

        def put(p):
            return place(who, [a + b for a, b in zip(middle, p)])
        coloured(mesh_of("ball", [put(p) for p in points], faces,
                         looks["ball"]), colours)
        mesh_of("cornea", [put(p) for p in shell], [
            face[::-1] for face in faces], looks["cornea"])
        # The wet edge of the lower lid, and the inner corner.
        line = []
        for i in range(25):
            x = mix(INNER + 0.8, OUTER - 0.8, i / 24)
            z = lids(who, x)[0] + 0.25
            far = math.hypot(x - EYE[0], z - EYE[2])
            line.append(place(who, (x * side, EYE[1] + math.sqrt(max(
                0.0, (BALL + 0.25) ** 2 - far * far)), z)))
        tube("wet", line, 0.38, looks["wet"])
        x = INNER + 1.5
        sphere("corner", place(who, (x * side, EYE[1] + 3.4, sum(
            lids(who, x)) / 2 - 0.2)), (2.0, 2.4, 1.5), looks["wet"])


def tube(name, line, wide, material, closed=False):
    curve = bpy.data.curves.new(name, "CURVE")
    curve.dimensions, curve.bevel_depth = "3D", wide * U
    curve.bevel_resolution = 3
    s = curve.splines.new("POLY")
    s.points.add(len(line) - 1)
    s.points.foreach_set("co", [v for p in line for v in (*p, 1.0)])
    s.use_cyclic_u, s.use_smooth = closed, True
    curve.use_fill_caps = True
    curve.materials.append(material)
    made = bpy.data.objects.new(name, curve)
    bpy.context.scene.collection.objects.link(made)
    return made


def sphere(name, middle, radii, material, turn=None, power=1.0):
    points, faces, n, m = [], [], 24, 40
    for j in range(n + 1):
        a = math.pi * j / n
        for i in range(m):
            b = math.tau * i / m
            v = Vector((radii[0] * math.sin(a) * math.cos(b),
                        radii[1] * math.sin(a) * math.sin(b),
                        radii[2] * math.copysign(
                            abs(math.cos(a)) ** power, math.cos(a)))) * U
            points.append(tuple(Vector(middle) + (turn @ v if turn else v)))
    for j in range(n):
        for i in range(m):
            faces.append((j * m + i, j * m + (i + 1) % m,
                          (j + 1) * m + (i + 1) % m, (j + 1) * m + i))
    return mesh_of(name, points, faces, material)


# --- Ears.

def ears(name, who, looks):
    turns, levels = 96, 40
    for side in (1, -1):
        points, colours, roughs = [], [], []
        for j in range(levels + 9):
            t = max(0.02, j / levels)
            for i in range(turns):
                b = math.tau * i / turns
                cb, sb = math.cos(b), math.sin(b)
                deg = math.degrees(b)
                deg = deg - 360 if deg > 180 else deg
                # u goes back, w up. Below is the lobe.
                wide = 15.0 * (1 + 0.20 * sb) * (0.90 if cb < 0 else 1.0)
                tall = 30.0 if sb > 0 else 29.0
                u, w = wide * cb * min(t, 1.0), tall * sb * min(t, 1.0)
                lobe = smooth(-sb, 0.62, 0.92)
                upper = 1 - lobe
                back = smooth(cb, -0.2, 0.5)
                h = 0.0
                h += 5.4 * upper * bell(t - 0.93, 0.085) * mix(
                    0.55, 1.0, smooth(sb, -0.5, 0.3))
                h -= 3.2 * upper * bell(t - 0.77, 0.07) * smooth(
                    cb, -0.7, 0.2)
                h += 4.2 * upper * back * bell(t - 0.58, 0.12)
                h += 2.0 * upper * smooth(sb, 0.3, 0.8) * bell(
                    t - 0.60, 0.13) * (1 - back)
                # The bowl, before and under the middle.
                du, dw = u + 3.0, w + 4.0
                h -= 9.0 * math.exp(-((du / 7.4) ** 2 + (dw / 10.5) ** 2) **
                                    1.6)
                h += 4.6 * bell(u + 11.5, 3.2) * bell(w + 4.5, 5.0)
                h += 3.4 * bell(u + 2.0, 4.0) * bell(w + 15.5, 3.0)
                h += 1.4 * lobe * bell(t - 0.7, 0.3)
                h -= 1.0 * smooth(t, 0.95, 1.0)
                if j > levels:          # its back, down to the head
                    k = (j - levels) / 8
                    h -= 3.2 * math.sin(k * math.pi / 2) + 9 * max(
                        0.0, k - 0.4)
                    u, w = u * (1 - 0.35 * k ** 2) - 1.5 * k, w * (
                        1 - 0.25 * k ** 2)
                # On the head: its front edge is on it, the back one away.
                lean, tilt = math.radians(36), math.radians(-9)
                out = (u + 14) * math.sin(lean) + h * math.cos(lean)
                back_ = u * math.cos(lean) - h * math.sin(lean) * 0.7
                f = -12 - back_ * math.cos(tilt) + w * math.sin(tilt)
                z = 97 + w * math.cos(tilt) + back_ * math.sin(tilt) * -1
                x = 66.5 + out + 0.03 * max(0.0, w)
                points.append(place(who, (x * side, f, z)))
                thin = smooth(t, 0.55, 1.0)
                colours.append(times(
                    SKIN[name], ((1.08, 0.72, 0.68) if name == "woman" else (
                        1.10, 0.86, 0.80), 0.22 + 0.2 * thin),
                    ((0.30, 0.18, 0.16), clamp(-h / 5.0))))
                roughs.append(0.46)
        faces = [(j * turns + i, j * turns + (i + 1) % turns,
                  (j + 1) * turns + (i + 1) % turns, (j + 1) * turns + i)
                 for j in range(levels + 8) for i in range(turns)]
        coloured(mesh_of("ear", points, faces, looks["skin"], 1), colours,
                 roughs)


# --- Hair: real strands.

class Strands:
    def __init__(self):
        self.lines, self.wide = [], []

    def add(self, line, wide, tip=0.25):
        n = len(line)
        self.lines.append(line)
        self.wide += [wide * U * mix(1.0, tip, (i / (n - 1)) ** 2) / 2
                      for i in range(n)]

    def make(self, name, material):
        curves = bpy.data.hair_curves.new(name)
        curves.add_curves([len(line) for line in self.lines])
        curves.attributes["position"].data.foreach_set(
            "vector", [v for line in self.lines for p in line for v in p])
        layer = (curves.attributes.get("radius") or
                 curves.attributes.new("radius", "FLOAT", "POINT"))
        layer.data.foreach_set("value", self.wide)
        curves.materials.append(material)
        made = bpy.data.objects.new(name, curves)
        bpy.context.scene.collection.objects.link(made)


class Skin:
    """Places on the head, by a density given at its points."""

    def __init__(self, who, points, faces, reds):
        self.who, self.points, self.faces, self.reds = (
            who, points, faces, reds)
        self.real = [Vector(place(who, p)) for p in points]

    def scatter(self, rng, count, dense):
        have = [dense(abs(p[0]), p[1], p[2], r)
                for p, r in zip(self.points, self.reds)]
        chosen, total, sums = [], 0.0, []
        for face in self.faces:
            d = sum(have[i] for i in face) / 4
            if d > 0.02:
                a, b, c, e = (self.real[i] for i in face)
                total += d * (c - a).cross(e - b).length
                chosen.append(face)
                sums.append(total)
        for face in rng.choices(chosen, cum_weights=sums, k=count):
            s, t = rng.random(), rng.random()
            w = ((1 - s) * (1 - t), s * (1 - t), s * t, (1 - s) * t)
            a, b, c, e = (self.real[i] for i in face)
            normal = (c - a).cross(e - b).normalized()
            p = [sum(k * self.points[i][axis] for k, i in zip(w, face))
                 for axis in range(3)]
            if normal.dot(Vector((p[0], -p[1] - 10, 0.0))) < 0:
                normal = -normal
            yield p, sum((k * self.real[i] for k, i in zip(w, face)),
                         Vector()), normal, sum(
                             k * have[i] for k, i in zip(w, face))


def eyebrows(who, skin, rng, looks):
    out = Strands()
    man = who is MAN
    for p, root, up, _ in skin.scatter(
            rng, 1050 if man else 720,
            lambda x, f, z, r: brow_at(who, x, f, z)):
        side, x = math.copysign(1, p[0]), abs(p[0])
        t = clamp((x - 9) / 43)
        middle, half = brow_line(who, x)
        rise = mix(1.7, -0.55, smooth(t, 0.0, 0.85)) - 0.5 * clamp(
            (p[2] - middle) / half, -1, 1)
        way = Vector((side, 0.0, rise + rng.gauss(0, 0.22)))
        way = (way - up * way.dot(up)).normalized()
        long = rng.uniform(5.0, 8.5) * (0.8 if t > 0.8 else 1.0) * U
        out.add([root + way * long * s + up * (
            0.9 * math.sin(s * 2.4) + 0.1) * U + Vector((
                side * 0.3, 0, -0.25)) * long * s * s
            for s in (0, 0.25, 0.5, 0.75, 1.0)],
            0.17 if man else 0.13)
    out.make("brows", looks["brow"])


def lashes(who, rng, looks):
    out = Strands()
    man = who is MAN
    for side in (1, -1):
        for upper in (True, False):
            count = (120 if upper else 50) if not man else (
                95 if upper else 40)
            for i in range(count):
                t = (i + rng.random()) / count
                t = mix(0.10, 0.99, t)
                x = mix(INNER, OUTER, t)
                low, high = lids(who, x)
                z = high if upper else low
                far = math.hypot(x - EYE[0], z - EYE[2])
                f = EYE[1] + math.sqrt(max(0.0, 12.9 ** 2 - far * far))
                long = (mix(3.8, 7.6, smooth(t, 0, 0.75)) if upper else
                        mix(2.0, 4.0, t)) * (0.6 if man else 1.0)
                long *= rng.uniform(0.75, 1.1)
                fan = (t - 0.42) * 1.1 + rng.gauss(0, 0.12)
                line = []
                for k in range(6):
                    s = k / 5
                    # Forwards first, then curled away.
                    go = long * s
                    rise = go * (0.10 + 0.75 * s) * (1 if upper else -0.8)
                    line.append(place(who, (
                        (x + go * fan * 0.8) * side,
                        f + go * (0.95 - 0.35 * s), z + rise)))
                out.add(line, 0.21 if upper else 0.10, 0.25)
    out.make("lashes", looks["lash"])


def curled(root, way, up, long, ring, turns, rng, steps=9):
    """A strand that winds about its way."""
    a = way.cross(Vector((0.3, 0.2, 1.0))).normalized()
    b = way.cross(a)
    start = rng.random() * math.tau
    line = []
    for i in range(steps):
        s = i / (steps - 1)
        angle = start + s * turns * math.tau
        r = ring * U * min(1.0, s * 3)
        line.append(root + way * long * s * U + a * (
            math.cos(angle) - math.cos(start)) * r + b * (
                math.sin(angle) - math.sin(start)) * r)
    return line


def man_hair(who, skin, rng, looks):
    out = Strands()
    for p, root, up, d in skin.scatter(
            rng, 19000, lambda x, f, z, r: beard_at(who, x, f, z, r)):
        side = math.copysign(1, p[0])
        lip = p[2] > 47 and abs(p[0]) < 26
        way = up * 0.75 + Vector((side * (0.5 if lip else 0.1), -0.1, -0.75))
        way = (way + Vector([rng.gauss(0, 0.28) for _ in range(3)])
               ).normalized()
        long = rng.uniform(3.6, 6.2) * mix(0.35, 1.0, smooth(d, 0.1, 0.9))
        if lip:
            long *= 0.8
        long *= 1 + 0.6 * bell(p[0], 22) * bell(p[2] - 4, 12)
        out.add(curled(root, way, up, long, 0.6, 1.3, rng), 0.17, 0.5)
    for p, root, up, d in skin.scatter(
            rng, 9000, lambda x, f, z, r: scalp_at(who, x, f, z) *
            (1 - smooth(z, 150, 160))):
        way = (up + Vector([rng.gauss(0, 0.35) for _ in range(3)])
               ).normalized()
        out.add(curled(root, way, up, rng.uniform(2.5, 4.5), 0.7, 1.4, rng),
                0.17, 0.5)
    out.make("curls", looks["hair"])


TIE = 126.0                         # how high the ponytail begins


def woman_hair(who, rng, looks):
    out, cage = Strands(), cage_of(who)
    lines = [across(cage, 8 * i / 160) for i in range(161)]

    def scalp(c, r, side, off):
        """On the head, `off` mm from it."""
        i = clamp(c, 0, 8) * 20
        k = min(159, int(i))
        a, b = along(lines[k], r), along(lines[k + 1], r)
        x, f, z = (mix(p, q, i - k) for p, q in zip(a, b))
        # Round the ear, over its top.
        away = math.hypot(x, f + 10) or 1.0
        return ((x + off * x / away) * side, f + off * (f + 10) / away, z)

    # Swept back over the ears into the tie.
    locks = [(rng.uniform(4.1, 7.7), rng.uniform(11.0, 16.5),
              rng.random()) for _ in range(170)]
    for i in range(15000):
        side = 1 if i % 2 else -1
        c0, r0, depth = rng.choice(locks)
        c = c0 + rng.gauss(0, 0.13)
        r = r0 + rng.gauss(0, 0.16)
        if c < 5.6 and r < 13.6:        # no hair before the ear or in it
            r = rng.uniform(13.6, 16.5)
        if c < 4.35 + 0.12 * abs(r - 14.6):
            c = 4.35 + rng.random() * 0.5
        level = 0.8 + 3.2 * depth + rng.random() * 1.0
        line = []
        for k in range(12):
            s = k / 11
            q = s ** 0.9
            row = mix(r, 13.05 + (r - 13.5) * 0.10, smooth(s, 0, 1) * 0.6 +
                      0.4 * s)
            row -= 0.5 * math.sin(math.pi * s) * (r < 14.2)
            off = level * min(1.0, 0.25 + 3 * s) + 2.0 * smooth(s, 0.8, 1)
            line.append(place(who, scalp(mix(c, 8.0, q), row, side, off)))
        out.add(line, 0.16, 0.8)
    # Short hair at the temple and before the ear, and what comes loose.
    for i in range(2600):
        side = 1 if i % 2 else -1
        c, r = 4.0 + 1.0 * rng.random() ** 0.62, rng.uniform(12.5, 15.0)
        c += 0.24 * abs(r - 13.6)
        long = rng.uniform(12, 30) * (1 if i % 9 else 1.4)
        rise = max(0.15, (14.35 - r) * rng.uniform(0.75, 1.0))
        level, line = rng.uniform(0.3, 2.2), []
        for k in range(9):
            s = k / 8
            line.append(place(who, scalp(
                c + long / 14 * s, r + rise * math.sin(s * 1.5), side,
                0.1 + level * math.sin(s * 2.4))))
        out.add(line, 0.14, 0.3)
    # The ponytail, over the shoulder nearer the light.
    path = [Vector(p) for p in (
        (0, -92, TIE), (-8, -114, TIE + 8), (-34, -126, 108),
        (-60, -118, 70), (-74, -106, 28), (-78, -100, -14), (-72, -104, -54),
        (-70, -112, -95), (-70, -116, -130))]
    path = [path[0]] + path + [path[-1]]
    locks = [(rng.random() * math.tau, math.sqrt(rng.random()), rng.uniform(
        0, 9), rng.uniform(0.8, 1.0)) for _ in range(60)]
    for i in range(6500):
        angle, far, phase, end = rng.choice(locks)
        tight = rng.uniform(0.12, 0.30)
        a2, r2 = rng.random() * math.tau, math.sqrt(rng.random())
        end *= rng.uniform(0.85, 1.0)
        line, loose = [], rng.random() < 0.05
        for k in range(20):
            s = k / 19 * end
            m = s * 8
            j = min(7, int(m))
            w = weights(m - j, 1.0)
            p = sum((w[q] * path[j + q] for q in range(4)), Vector())
            ahead = (path[j + 2] - path[j + 1]).normalized()
            a = ahead.cross(Vector((0.3, 1.0, 0.2))).normalized()
            b = ahead.cross(a)
            wide = table([(0, 6), (0.10, 10), (0.35, 22), (0.6, 21),
                          (1.0, 8)], s)
            turn = angle + 0.7 * math.sin(s * 5 + phase * 0.2)
            u = far * math.cos(turn) + tight * r2 * math.cos(a2)
            v = far * math.sin(turn) + tight * r2 * math.sin(a2)
            sway = 3.6 * math.sin(s * 11 + phase) * smooth(s, 0.05, 0.4)
            p = p + a * (u * wide + sway) + b * (v * wide * 0.8)
            if loose:
                p += a * 10 * s * math.cos(a2) + b * 8 * s * math.sin(a2)
            line.append(place(who, p))
        out.add(line, 0.17, 0.5)
    out.make("hair", looks["hair"])
    ring = []
    for i in range(24):
        a = math.tau * i / 24
        ring.append(place(who, (-3 + 9 * math.cos(a), -99,
                                TIE + 2 + 9 * math.sin(a))))
    tube("tie", ring, 2.6, looks["tie"], closed=True)


# --- The cap.

def cap_at(turn, high):
    """On the cap: `turn` from the front, `high` 0 at its rim, 1 on top."""
    a = high * math.pi / 2
    out = math.cos(a) ** 0.82
    x, f = 79.0 * math.sin(turn) * out, 2 + 101.0 * math.cos(turn) * out
    rim = 134.0 + 0.185 * f - 0.0007 * x * x
    front = max(0.0, math.cos(turn))
    z = rim + (228 - 134 - 0.185 * f + 0.0007 * x * x) * math.sin(a) ** 1.12
    f += 3.5 * front * math.sin(2 * a)
    z += 4.0 * front * math.sin(a) ** 2 * math.cos(a)
    return x, f, z


SEAMS = [0.0] + [s * math.radians(d) for d in (57, 118) for s in (1, -1)] + [
    math.pi]


def cap(who, rng, looks):
    turns, levels, points, colours = 360, 90, [], []
    for j in range(-6, levels + 1):
        for i in range(turns):
            a = math.tau * i / turns
            a = a - math.tau if a > math.pi else a
            high = max(0.0, j / levels) * 0.995
            x, f, z = cap_at(a, high)
            away = math.hypot(x, f) or 1.0
            near = min(abs(a - s) for s in SEAMS + [-math.pi]) * away
            sink = -1.0 * bell(near, 0.9) + 0.5 * bell(near - 2.6, 1.5)
            sink += 0.9 * noise.noise((x * 0.03, f * 0.03, z * 0.045))
            sink += 0.4 * noise.noise((x * 0.09, f * 0.09, z * 0.12 + 9))
            if j < 0:                   # turned in
                sink -= 1.6 + 0.4 * -j
                z += 0.9 * (-j - 1)
            sink -= 0.5 * bell(high * 140 - 9, 0.8)      # the band's seam
            points.append(place(who, (x + sink * x / away, f + sink * f /
                                      away, z + sink * high)))
            colours.append(CREAM if abs(a) < math.radians(57) else RED)
    faces = [(j * turns + i, j * turns + (i + 1) % turns,
              (j + 1) * turns + (i + 1) % turns, (j + 1) * turns + i)
             for j in range(levels + 6) for i in range(turns)]
    faces.append(tuple(range((levels + 6) * turns, (levels + 7) * turns)))
    coloured(mesh_of("cap", points, faces, looks["cloth"]), colours)
    sphere("button", place(who, (0, 2, 228)), (7, 7, 4), looks["red"])
    # Stitches on both sides of the seams.
    for s in SEAMS[:5]:
        for side in (-1, 1):
            for k in range(26):
                line = []
                for q in (0, 0.5, 1):
                    h = 0.04 + (k + 0.62 * q) / 29
                    x, f, z = cap_at(s, h)
                    x, f, z = cap_at(s + side * 2.6 / max(
                        12, math.hypot(x, f)), h)
                    away = math.hypot(x, f)
                    line.append(place(who, (x * (1 + 0.6 / away), f * (
                        1 + 0.6 / away), z + 0.5 * h)))
                tube("stitch", line, 0.28, looks["thread"])
    # The brim: a bent sheet, its ends in the rim.
    points, colours, across_, deep = [], [], 90, 40
    for under in (0, 1):
        for j in range(deep + 1):
            t = j / deep
            for i in range(across_ + 1):
                a = math.radians(64) * (2 * i / across_ - 1)
                x0, f0, z0 = cap_at(a, 0.0)
                long = 62 * max(0.0, 1 - (abs(a) / math.radians(64)) ** 2.6
                                ) ** 0.55
                x = x0 * (1 + 0.05 * t) * 0.985
                f = f0 * 0.985 + long * t
                z = z0 + 2.0 - 0.0024 * x * x * t * smooth(
                    long, 0, 45) - 0.00002 * long * (
                    long * t * t) * 12 + 3.0 * t * bell(x, 40)
                rows_ = 0.35 * bell((t * long) % 9 - 4.5, 0.6) if (
                    long > 30 and t < 0.95) else 0
                thick = 2.6 * math.sqrt(max(0.0, 1 - max(
                    0.0, (t - 0.94) / 0.06) ** 2))
                z += -thick / 2 if under else thick / 2 - rows_
                points.append(place(who, (x, f, z)))
                colours.append(times(RED, ((0.8,) * 3, 1.0)) if under
                               else RED)
    wide, faces = across_ + 1, []
    n = (deep + 1) * wide
    for under in (0, 1):
        for j in range(deep):
            for i in range(across_):
                k = under * n + j * wide + i
                face = (k, k + 1, k + wide + 1, k + wide)
                faces.append(face if not under else face[::-1])
    coloured(mesh_of("brim", points, faces, looks["cloth"], 1), colours)
    badge(who, rng, looks)


def badge(who, rng, looks):
    """A pizza of enamel on the front of the cap."""
    middle = Vector(place(who, cap_at(0.0, 0.42)))
    side = Vector(place(who, cap_at(0.1, 0.42))) - Vector(
        place(who, cap_at(-0.1, 0.42)))
    rise = Vector(place(who, cap_at(0.0, 0.46))) - Vector(
        place(who, cap_at(0.0, 0.38)))
    side.normalize()
    rise = (rise - side * rise.dot(side)).normalized()
    out = side.cross(rise).normalized()
    if out.y > 0:
        out = -out

    def on(u, v, h):
        return tuple(middle + (side * u + rise * v + out * (
            h - 0.0045 * u * u)) * U)
    turns, levels, points, colours = 120, 34, [], []
    meat = [(-7.5, 6.0, 4.6), (7.0, 7.4, 4.5), (0.4, -7.6, 4.8),
            (10.2, -5.0, 3.9), (-10.0, -5.0, 3.9), (0.5, 1.5, 4.2)]
    for j in range(levels + 4):
        t = min(1.0, max(0.01, j / levels))
        for i in range(turns):
            b = math.tau * i / turns
            r = 20.5 * t
            u, v = r * math.cos(b), r * math.sin(b)
            crust = bell(r - 17.9, 2.3)
            n = noise.noise((u * 0.35, v * 0.35, 4.0))
            h = 2.0 + 2.6 * crust + 0.6 * n
            c = [mix(p, q, clamp(0.5 + n)) for p, q in zip(
                (0.78, 0.36, 0.045), (0.86, 0.52, 0.10))]
            c = [mix(p, q, smooth(r, 14.2, 16.2)) for p, q in zip(
                c, times((0.52, 0.22, 0.055), ((0.6, 0.45, 0.4), clamp(
                    0.5 + 1.2 * n))))]
            for mu, mv, mr in meat:
                d = math.hypot(u - mu, v - mv)
                k = 1 - smooth(d, mr - 0.45, mr + 0.25)
                h += 0.9 * k - 0.4 * k * bell(d, mr * 0.7)
                c = [mix(p, q, k) for p, q in zip(c, times(
                    (0.42, 0.030, 0.018), ((0.6,) * 3, smooth(
                        d, mr * 0.6, mr))))]
            if j > levels:
                h = -1.5
            points.append(on(u, v, h))
            colours.append(c)
    faces = [(j * turns + i, j * turns + (i + 1) % turns,
              (j + 1) * turns + (i + 1) % turns, (j + 1) * turns + i)
             for j in range(levels + 3) for i in range(turns)]
    coloured(mesh_of("badge", points, faces, looks["enamel"]), colours)


# --- The clothes. In mm of the picture, not stretched as the head is.

TORSO = [
    [(0, 30, -72), (16, 29, -70), (32, 22, -66), (46, 10, -60), (54, -6, -55),
     (58, -22, -51), (56, -42, -49), (40, -66, -47), (0, -76, -46)],
    [(0, 42, -86), (20, 42, -84), (40, 34, -79), (58, 18, -70), (70, -4, -63),
     (76, -23, -59), (72, -46, -57), (50, -72, -56), (0, -84, -55)],
    [(0, 66, -112), (32, 68, -110), (66, 60, -102), (98, 34, -86),
     (118, 2, -76), (126, -26, -73), (116, -56, -73), (74, -90, -76),
     (0, -102, -78)],
    [(0, 86, -145), (42, 92, -146), (88, 86, -138), (132, 54, -114),
     (158, 6, -95), (166, -28, -91), (150, -64, -94), (90, -104, -102),
     (0, -114, -106)],
    [(0, 98, -190), (48, 109, -194), (98, 101, -190), (152, 64, -160),
     (188, 10, -128), (195, -30, -122), (174, -72, -126), (98, -114, -145),
     (0, -122, -150)],
    [(0, 102, -250), (50, 118, -255), (100, 108, -250), (156, 66, -230),
     (205, 12, -200), (212, -32, -195), (186, -76, -198), (100, -116, -210),
     (0, -124, -215)],
    [(0, 102, -330), (50, 120, -330), (100, 108, -330), (156, 66, -320),
     (212, 12, -310), (218, -32, -305), (190, -76, -305), (100, -116, -310),
     (0, -124, -315)],
]


def plain(p):
    return p[0] * U, -p[1] * U, p[2] * U


def clothes(who, rng, looks):
    man = who is MAN
    wide, down = (1.16, 16) if man else (0.93, 18)
    seam = 142 if man else 128
    cage = [[(x * mix(1.0, wide, smooth(i, 0, 2.5)) * (1.09 if man else 0.94),
              f * (1.06 if man else 0.95), z + down) for x, f, z in row]
            for i, row in enumerate(TORSO)]
    columns = [8 * i / 220 for i in range(221)]
    lines = [across(cage, c) for c in columns]
    points, colours, rows_ = [], [], 230
    band = 15.0
    for j in range(rows_ + 1):
        r = 5.2 * j / rows_
        ring = [along(line, r) for line in lines]
        ring = [(p, 1) for p in ring] + [(p, -1) for p in ring[-2:0:-1]]
        for (x, f, z), side in ring:
            x *= side
            ax, colour, push = abs(x), RED, 0.0
            front = f > 0
            # Drawn from the shoulders and the armpits: long, soft folds.
            q = noise.noise((x * 0.016 + 3, z * 0.034 + 0.4 * ax * 0.03,
                             f * 0.012 + (5 if man else 1)))
            push += 5.0 * (1 - abs(q) * 3.2 if abs(q) < 0.31 else 0) * smooth(
                r, 1.2, 2.6)
            push += 2.6 * noise.noise((x * 0.03, z * 0.05, f * 0.03 + 11)
                                      ) * smooth(r, 0.8, 2.0)
            push += 0.7 * noise.noise((x * 0.1, z * 0.13, f * 0.1))
            if front and ax < 24:       # the strip that closes it
                push *= 0.45
                push += 1.5 * (1 - smooth(ax, band - 0.5, band + 0.7))
                push -= 0.8 * bell(ax - band + 2.6, 0.6)
                push -= 1.0 * bell(ax - band - 1.2, 0.8)
            line = seam + (4 if man else 0) + 0.10 * (z + 100)
            d = ax - line
            push *= 1 - 0.7 * bell(d - 1.5, 7)
            push -= 1.8 * bell(d, 1.3)
            push += 1.0 * bell(d + 3.0, 2.0)
            if man:
                colour = [mix(p, q, smooth(d, -0.8, 0.8))
                          for p, q in zip(RED, CREAM)]
            else:
                on = smooth(d, -1.8, -0.4) * (1 - smooth(d, 4.0, 5.4))
                colour = [mix(p, q, on) for p, q in zip(RED, CREAM)]
                push += 1.2 * on
            away = Vector((x, f + 15, 40 * smooth(r, 0.8, 2.5))).normalized()
            points.append(plain((x + away.x * push, f + away.y * push,
                                 z + away.z * push)))
            colours.append(colour)
    turns = 440
    faces = [(j * turns + i, j * turns + (i + 1) % turns,
              (j + 1) * turns + (i + 1) % turns, (j + 1) * turns + i)
             for j in range(rows_) for i in range(turns)]
    coloured(mesh_of("shirt", points, faces, looks["cloth"], 1), colours)
    for r in ((0.95, 2.15, 3.2) if man else (1.0, 2.1, 3.1)):
        x, f, z = along(lines[0], r)
        x2, f2, z2 = along(lines[0], r + 0.1)
        lean = math.atan2(f2 - f, z - z2)
        turn = Vector((0, -math.cos(lean), math.sin(lean))).to_track_quat(
            "Z", "Y")
        k = 6.6 if man else 5.2
        sphere("button", plain((0, f + 1.9, z + 0.8)), (k, k, 1.7),
               looks["button"], turn, 0.5)
    collar(who, looks)


def collar(who, looks):
    """A stand round the neck, folded over; open in front, with points."""
    man = who is MAN
    kx, kf = (1.10, 1.07) if man else (0.90, 0.95)
    around, steps, points = 200, 44, []
    opening = math.radians(11 if man else 13)
    for i in range(around + 1):
        a = opening + (math.tau - 2 * opening) * i / around
        s, c = math.sin(a), math.cos(a)
        near = smooth(c, 0.25, 0.98)        # to the front
        base = -56 - 21 * smooth(c, -0.6, 1.0) + (18 if man else 18)
        # (how far out, how high) across it.
        profile = [(-1, -4), (-2, 8), (-2, mix(26, 20, near)),
                   (1, mix(31, 25, near)), (6, mix(29, 23, near)),
                   (11, mix(19, 12, near)), (17, mix(5, -6, near)),
                   (mix(20, 27, near), mix(-6, -27, near))]
        line = [(p[0], p[1], 0.0) for p in profile]
        line = [line[0]] + line + [line[-1]] * 2
        for j in range(steps + 1):
            o, h, _ = along(line, 7 * j / steps)
            x = (57 + o) * s * kx
            f = -23 + (54 + o) * c * kf
            # Its points spread from the middle.
            x += math.copysign(9.0, s) * near * smooth(j / steps, 0.55, 1.0)
            f += 5 * near * smooth(j / steps, 0.6, 1.0)
            h += 0.8 * noise.noise((x * 0.03, f * 0.03, j * 0.05))
            points.append(plain((x, f, base + h)))
    n = steps + 1
    faces = [(i * n + j, (i + 1) * n + j, (i + 1) * n + j + 1, i * n + j + 1)
             for i in range(around) for j in range(steps)]
    made = coloured(mesh_of("collar", points, faces, looks["cloth"]),
                    [CREAM] * len(points))
    thick = made.modifiers.new("thick", "SOLIDIFY")
    thick.thickness, thick.offset = 2.2 * U, 0.0
    fine = made.modifiers.new("fine", "SUBSURF")
    fine.levels = fine.render_levels = 1


# --- The picture.

DOTS = 96, 108
FINE = 8                            # texels rendered for a dot
CRISP = 0.12
SAMPLES = 256
TALL = 346.0                        # mm from the bottom to the top
MIDDLE = {"woman": (-3.0, 67.0), "man": (3.0, 81.0)}    # mm: x, z
TURNED = {"woman": 17.0, "man": -17.0}   # degrees: they face each other
SEEDS = {"woman": 11, "man": 23}


def lamp(name, at_, toward, size, power, colour, mirrored=True):
    light = bpy.data.lights.new(name, "AREA")
    light.shape, light.size, light.energy = "DISK", size, power
    light.color = colour
    made = bpy.data.objects.new(name, light)
    made.location = at_
    made.visible_glossy = mirrored      # not a second light in the eyes
    made.rotation_mode = "QUATERNION"
    made.rotation_quaternion = (Vector(at_) - Vector(toward)).to_track_quat(
        "Z", "Y")
    bpy.context.scene.collection.objects.link(made)


def materials(name):
    woman = name == "woman"
    made = {
        "skin": paint("skin", "skin", colour="points", shine=True,
                      Subsurface_Scale=(0.034 if woman else 0.022),
                      Specular_IOR_Level=0.42 if woman else 0.40,
                      mottle=((0.09, 0.92, 1.08), (0.45, 0.95, 1.05)),
                      bumps=((0.25, 0.14, 2.0), (1.1, 0.16, -1),
                             (1.6, 0.12, 2.0))),
        "ball": paint("eye", "ball", colour="points", Roughness=0.6,
                      Specular_IOR_Level=0.0),
        "wet": paint("eye", "wet", colour=(0.55, 0.20, 0.16) if woman else
                     (0.34, 0.12, 0.10), Roughness=0.10,
                     Subsurface_Weight=0.5, Subsurface_Scale=0.01),
        "cloth": paint("cloth", "cloth", colour="points", Roughness=0.85,
                       Specular_IOR_Level=0.25, Sheen_Weight=0.12,
                       Sheen_Roughness=0.4,
                       mottle=((0.05, 0.94, 1.06), (0.8, 0.90, 1.10)),
                       bumps=((0.9, 0.35, 2.0), (0.12, 0.8, 2.0))),
        "red": paint("cloth", "red", colour=RED, Roughness=0.8),
        "thread": paint("cloth", "thread", colour=(0.55, 0.42, 0.30),
                        Roughness=0.7),
        "tie": paint("cloth", "tie", colour=RED, Roughness=0.7),
        "button": paint("button", "button", colour=(0.62, 0.54, 0.40),
                        Roughness=0.25, Coat_Weight=0.6),
        "enamel": paint("enamel", "enamel", colour="points", Roughness=0.32,
                        Coat_Weight=0.8, Coat_Roughness=0.06),
        "hair": hair_paint("hair", 0.66 if woman else 0.985, 0.62 if woman
                           else 0.3, 0.30 if woman else 0.42),
        "lash": hair_paint("lash", 1.0, 0.3),
        "brow": hair_paint("brow", 0.80 if woman else 0.99, 0.5),
    }
    cornea = bpy.data.materials.new("cornea")
    cornea.use_nodes = True
    tree = cornea.node_tree
    tree.nodes.clear()
    end = tree.nodes.new("ShaderNodeOutputMaterial")
    both = tree.nodes.new("ShaderNodeMixShader")
    fresnel = tree.nodes.new("ShaderNodeFresnel")
    fresnel.inputs["IOR"].default_value = 1.45
    gloss = tree.nodes.new("ShaderNodeBsdfGlossy")
    gloss.inputs["Roughness"].default_value = 0.03
    tree.links.new(fresnel.outputs[0], both.inputs[0])
    tree.links.new(tree.nodes.new("ShaderNodeBsdfTransparent").outputs[0],
                   both.inputs[1])
    tree.links.new(gloss.outputs[0], both.inputs[2])
    tree.links.new(both.outputs[0], end.inputs["Surface"])
    made["cornea"] = cornea
    return made


def build(name):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    who, rng = {"woman": WOMAN, "man": MAN}[name], random.Random(SEEDS[name])
    looks = materials(name)
    points, faces, reds = head_mesh(who)
    skin = Skin(who, points, faces, reds)
    seen = [skin_at(name, who, abs(p[0]), p[1], p[2], r)
            for p, r in zip(points, reds)]
    coloured(mesh_of("head", [tuple(p) for p in skin.real], faces,
                     looks["skin"], 1), [c for c, _ in seen],
             [r for _, r in seen])
    eyes(name, who, math.radians(-TURNED[name] * 0.9), looks)
    ears(name, who, looks)
    eyebrows(who, skin, rng, looks)
    lashes(who, rng, looks)
    if name == "man":
        man_hair(who, skin, rng, looks)
    else:
        woman_hair(who, rng, looks)
    cap(who, rng, looks)
    clothes(who, rng, looks)


def light_up(name, samples, scale=1.0):
    scene = bpy.context.scene
    world = bpy.data.worlds.new("sky")
    scene.world, world.use_nodes = world, True
    sky = next(n for n in world.node_tree.nodes if n.type == "BACKGROUND")
    sky.inputs["Color"].default_value = (0.80, 0.86, 1.0, 1.0)
    sky.inputs["Strength"].default_value = 0.22
    # The camera goes round them. The lamps go with it.
    turn = math.radians(-TURNED[name])
    away = Vector((math.sin(turn), -math.cos(turn), 0.0)).normalized()
    side = Vector((math.cos(turn), math.sin(turn), 0.0))
    up = Vector((0.0, 0.0, 1.0))
    x, z = MIDDLE[name]
    middle = side * x * U + up * z * U - Vector((0, 40 * U, 0))
    face = Vector((0, -60 * U, 80 * U))
    far = 17.0
    camera = bpy.data.cameras.new("camera")
    camera.sensor_fit = "VERTICAL"
    camera.angle = 2 * math.atan(TALL * U / 2 / far)
    seen = bpy.data.objects.new("camera", camera)
    seen.location = middle + away * far
    seen.rotation_mode = "QUATERNION"
    seen.rotation_quaternion = away.to_track_quat("Z", "Y")
    scene.collection.objects.link(seen)
    scene.camera = seen

    def spot(right, ahead, high):
        return face + side * right + away * ahead + up * high
    lamp("key", spot(-4.2, 7.0, 3.6), face, 3.6, 940, (1.0, 0.93, 0.84))
    lamp("fill", spot(6.0, 6.0, 0.2), face, 5.0, 190, (0.80, 0.88, 1.0), False)
    lamp("rim", spot(5.0, -4.5, 3.0), face, 2.0, 420, (1.0, 0.90, 0.78))
    lamp("rim2", spot(-5.0, -5.0, 2.2), face, 2.0, 110, (0.85, 0.92, 1.0))
    render = scene.render
    render.engine = "CYCLES"
    scene.cycles.samples = samples
    scene.cycles.use_adaptive_sampling = True
    scene.cycles.adaptive_threshold = 0.02
    scene.cycles.use_denoising = False
    scene.cycles.seed = 1
    scene.cycles.sample_clamp_indirect = 2.5
    scene.cycles.max_bounces = 8
    scene.cycles.transparent_max_bounces = 12
    scene.cycles_curves.shape = "RIBBONS"
    render.film_transparent = True
    render.threads_mode, render.threads = "FIXED", 4
    render.resolution_x = round(DOTS[0] * FINE * scale)
    render.resolution_y = round(DOTS[1] * FINE * scale)
    render.image_settings.file_format = "PNG"
    render.image_settings.color_mode = "RGBA"
    render.image_settings.color_depth = "8"
    scene.view_settings.view_transform = "Standard"
    scene.view_settings.look = "None"
    scene.view_settings.exposure = 0.0


def picture_of(path):
    """A PNG as (width, height, top-down RGBA bytes)."""
    image = bpy.data.images.load(path)
    width, height = image.size
    pixels = array.array("f", bytes(16 * width * height))
    image.pixels.foreach_get(pixels)
    bpy.data.images.remove(image)
    data = bytes(int(v * 255.0 + 0.5) for v in pixels)
    row = 4 * width
    return width, height, b"".join(
        data[y * row:(y + 1) * row] for y in range(height - 1, -1, -1))


def write_png(path, width, height, data):
    def chunk(kind, body):
        return (struct.pack(">I", len(body)) + kind + body +
                struct.pack(">I", zlib.crc32(kind + body)))
    raw = b"".join(b"\0" + data[y * 4 * width:(y + 1) * 4 * width]
                   for y in range(height))
    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(
            ">IIBBBBB", width, height, 8, 6, 0, 0, 0)) + chunk(
                b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


BAYER = ((0, 8, 2, 10), (12, 4, 14, 6), (3, 11, 1, 9), (15, 7, 13, 5))


def in_16_bits(colour, x, y):
    out = []
    for v, top in zip(colour, (31, 63, 31)):
        level = min(top, math.floor(v / 255 * top + (
            BAYER[y % 4][x % 4] + 0.5) / 16))
        out.append(round(level * 255 / top))
    return out


def dotted(image, fine):
    """Each dot is the mean of what it covers, or strands and pores would be
    noise; its outline is still hard: a dot is there or not."""
    width, height, data = image
    wide, tall, out = width // fine, height // fine, bytearray()

    def mean(x, y):
        total, much = [0.0, 0.0, 0.0], 0
        for j in range(y * fine, (y + 1) * fine):
            for i in range(x * fine, (x + 1) * fine):
                k = 4 * (j * width + i)
                a = data[k + 3]
                much += a
                for n in range(3):
                    total[n] += a * data[k + n]
        return [v / much for v in total] if much else None, much / (
            255 * fine * fine)
    dots = [[mean(x, y) for x in range(wide)] for y in range(tall)]

    def colour(x, y):
        return dots[min(max(y, 0), tall - 1)][min(max(x, 0), wide - 1)][0]
    for y in range(tall):
        for x in range(wide):
            here, much = dots[y][x]
            if much < 0.5:
                out += b"\0\0\0\0"
                continue
            # A little sharper, as so few dots need it.
            near = [c for c in (colour(x - 1, y), colour(x + 1, y), colour(
                x, y - 1), colour(x, y + 1)) if c]
            here = [clamp(v + CRISP * (v - sum(c[n] for c in near) / len(
                near)), 0, 255) if near else v for n, v in enumerate(here)]
            out += bytes((*in_16_bits(here, x, y), 255))
    return wide, tall, bytes(out)


def main():
    given = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    options = dict(zip(given[::2], given[1::2]))
    folder = os.path.abspath(options.get("--out", os.path.join(
        os.path.dirname(os.path.abspath(__file__)), "..", "assets", "ui")))
    double = options.get("--out2x")
    folders = [(folder, 1)] + ([(os.path.abspath(double), 2)] if double
                               else [])
    for name in ([options["--only"]] if "--only" in options else TURNED):
        with tempfile.TemporaryDirectory() as temp:
            path = os.path.join(temp, "portrait.png")
            build(name)
            light_up(name, int(options.get("--samples", SAMPLES)))
            bpy.context.scene.render.filepath = path
            bpy.ops.render.render(write_still=True)
            image = picture_of(path)
        for where, times_ in folders:
            os.makedirs(where, exist_ok=True)
            write_png(os.path.join(where, f"portrait_{name}.png"), *dotted(
                image, FINE // times_))
        print("wrote", name, flush=True)


main()
