"""The crates as solids and the cone's poses (DESIGN.md "Crates and cones").
Plain numbers, for art/render_crates.py and for whoever draws them.

    python3 -B art/crate_parts.py           # prints the tables of DESIGN.md

The crates' faces are written as those of post_parts.py: (cell, side,
corners), a corner is (x, y, up, u, v), x along the body, y to the left of it.
The cone's points are (x, y, up) too.
"""

import math

EYE = 540.0                         # px up
LIGHTS = 16                         # turns of 22.5 degrees
COLUMNS = 8                         # blocks in a row of a crate's sheet
DENSE = 3                           # texels per px
UPRIGHT = 1.5                       # up the sides, which are seen aslant

CRATES = {"crate": (16.0, 26.0), "heavy_crate": (28.0, 36.0)}   # half, height


def cells(name):
    """Left, top, width, height, and the px each picture covers."""
    half, up = CRATES[name]
    wide, high = int(2 * half * DENSE), int(up * UPRIGHT)
    return {"top": (1, 1, wide, wide, 2 * half, 2 * half),
            "side": (1, wide + 3, wide, high, 2 * half, up)}


def block(name):
    _, top, wide, high = cells(name)["side"][:4]
    return wide + 2, top + high + 1


def crate(name):
    """The five faces of a crate."""
    k, up = CRATES[name]
    left, top, wide, high = cells(name)["top"][:4]
    faces = [("top", 0, [(x, y, up, left + u * wide, top + v * high)
                         for x, y, u, v in ((-k, k, 0, 0), (k, k, 1, 0),
                                            (k, -k, 1, 1), (-k, -k, 0, 1))])]
    left, top, wide, high = cells(name)["side"][:4]
    for side in (0, 90, 180, -90):
        c, s = round(math.cos(math.radians(side))), round(
            math.sin(math.radians(side)))
        faces.append(("side", side, [
            (k * (c - s * r), k * (s + c * r), z, left + (r + 1) / 2 * wide,
             top + (1 - z / up) * high)
            for r, z in ((-1, up), (1, up), (1, 0.0), (-1, 0.0))]))
    return faces


# ---- The cone ---------------------------------------------------------------

BASE, PLATE = 5.0, 1.2              # half its side, and how thick
FOOT, TIP, TALL = 4.4, 0.8, 16.0    # the cone's radii, and its height
CORNER = 0.9                        # of the plate, rounded

STAND_CELL, STAND_TEXELS = 22.0, 66     # px and texels
STEP, RINGS = 0.085, 7              # of the lean, in px out for each px up
FALL_CELL, FALL_TEXELS = 25.0, 75
FALL_LIGHTS, FALL_VIEWS, FALL_COLUMNS = 8, 8, 3

SQUARE = 90.0 + math.degrees(math.atan2(BASE - TIP, TALL - PLATE / 2))
_CORNER = BASE * math.sqrt(2.0) - CORNER * (math.sqrt(2.0) - 1.0)
EDGE = 90.0 + math.degrees(math.atan2(_CORNER - TIP, TALL - PLATE / 2))
# Tilt from upright, roll round its own axis, and lean of the view.
POSES = (("falling 1", 28.0, 0.0, 0.25), ("falling 2", 56.0, 0.0, 0.25),
         ("falling 3", 84.0, 0.0, 0.25), ("rolling", EDGE, 45.0, 0.25),
         ("lying, near", SQUARE, 0.0, 0.14), ("lying, far", SQUARE, 0.0, 0.38))


def lean(ring):
    """The lean that a standing ring is made at."""
    return STEP * (ring + 0.5)


def outline():
    """The cone's outermost points, standing."""
    k, r = BASE - CORNER, CORNER
    points = []
    for quarter in range(4):
        for part in range(5):
            a = math.pi / 2 * (quarter + part / 4)
            x = math.copysign(k, math.cos(a + 1e-6)) + r * math.cos(a)
            y = math.copysign(k, math.sin(a + 1e-6)) + r * math.sin(a)
            points += [(x, y, 0.0), (x, y, PLATE)]
    return points + [(TIP * math.cos(a), TIP * math.sin(a), TALL)
                     for a in (math.pi * i / 6 for i in range(12))]


def posed(points, tilt, roll):
    """Rolled round its axis and tilted toward x about the axis' middle, which
    stays over the body's, and let down on the ground."""
    c, s = math.cos(math.radians(roll)), math.sin(math.radians(roll))
    ct, st = math.cos(math.radians(tilt)), math.sin(math.radians(tilt))

    def turned(p):
        x, y, z = c * p[0] - s * p[1], s * p[0] + c * p[1], p[2] - TALL / 2
        return x * ct + z * st, y, z * ct - x * st

    low = min(turned(p)[2] for p in outline())
    return [(x, y, z - low) for x, y, z in map(turned, points)]


def shade_points(tilt, roll):
    """What the cone's shadow is the outline of: plate and tip."""
    k = BASE - 0.2
    return posed([(x, y, 0.0) for x, y in ((-k, -k), (k, -k), (k, k), (-k, k))]
                 + [(0.0, TIP * s, TALL) for s in (-1, 1)], tilt, roll)


def seen(point, distance, towards):
    """A point as the eye sees it, distance px away towards (x, y)."""
    k = EYE / (EYE - point[2])
    return tuple(e + (p - e) * k for p, e in
                 zip(point, (distance * towards[0], distance * towards[1])))


def main():
    def written(corner):
        return ("{:g},{:g},{:g}@{:g},{:g}" if len(corner) == 5 else
                "{:g},{:g},{:g}").format(*(round(v, 1) + 0.0 for v in corner))

    for name in CRATES:
        print(f"    {name}, block {block(name)[0]} * {block(name)[1]}")
        for cell, side, corners in crate(name):
            print(f"      {cell} {side}: " + " ".join(map(written, corners)))
    print("    cone's shadow")
    for name, tilt, roll in ([("standing", 0.0, 0.0)]
                             + [p[:3] for p in POSES[:5]]):
        points = [written(p) for p in shade_points(tilt, roll)]
        print(f"      {name}:\n        " + " ".join(points))


if __name__ == "__main__":
    main()
