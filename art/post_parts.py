"""The solids of the posts and where their pictures are (DESIGN.md "Posts as
solids"). Plain numbers, for art/render_posts.py and for whoever draws them.

    python3 -B art/post_parts.py            # prints the table of DESIGN.md

A part has its own frame: x out, y to the left of x, and up, in px. Its turn is
that of x from the travel of the traffic, toward the left, in degrees. A face
is (cell, side, corners); a corner is (x, y, up, u, v), with u and v in texels
of a block; clockwise from the top left, seen from outside.
"""

import math

DENSE = 8.0 / 3.0                   # texels per px
BLOCK, BLOCKS = (128, 80), (4, 2)   # texels; turns of 45 degrees, row by row

FOOT, FOOT_TOP = 2.9, 2.7           # half its side, and its height
POLE, POLE_TOP = 1.7, 39.74         # half the width of the pole and the arms
BEND, ARM = (0.0, 39.0), 45.0       # the middle of the neck's two ends: out, up
OUT = 6.5
REACH = {"signal": 24.0, "lamp": 19.5, "lamp_double": 16.8}
SIGNAL_TURN = 90.0                  # the arm goes straight across, as a lamp's

TILT = math.radians(90.0)           # upright: the lamps look at the traffic
FACE = (-2.7, 24.0, 47.0)           # of the head, its middle on the arm's end
HEAD, DEEP = (14.7, 4.8), 5.4       # half its face; how deep
PITCH = 9.8                         # from lamp to lamp
BROW, BROW_AT, BROW_OUT = 4.0, (4.0, 4.7), 0.6  # half; over its lamp; how far

GLOBE = ((2.9, 44.0), (4.1, 47.0), (2.75, 50.5))         # radius, up
GLOBE_CELL = 8.4
LIT, LIT_CELL = 13.0, 36            # px and texels of a lit lens

SLOPE = math.atan2(ARM - BEND[1], OUT)
NECK = 10.28                        # px of the neck's pictures
ARM_FROM, ARM_CELL = 5.84, 18.2     # of the arm's: from here, this long
CHORD = 2.0 * GLOBE[1][0] * math.sin(math.pi / 8.0)
PANEL = math.hypot(GLOBE[1][1] - GLOBE[0][1],
                   (GLOBE[1][0] - GLOBE[0][0]) * math.cos(math.pi / 8.0))

# Of each picture in a block: left, top, width, height, and the px it covers.
CELLS = {
    "head_face": (1, 1, 78, 26, 2 * HEAD[0], 2 * HEAD[1]),
    "head_side": (1, 29, 78, 14, 2 * HEAD[0], DEEP),
    "head_far": (81, 25, 26, 14, 2 * HEAD[1], DEEP),
    "head_near": (81, 41, 26, 14, 2 * HEAD[1], DEEP),
    "brow_out": (81, 57, 22, 6, 2 * BROW, BROW_OUT),
    "brow_under": (81, 65, 22, 6, 2 * BROW, BROW_OUT),
    "brow_front": (81, 73, 22, 2, 2 * BROW, BROW_AT[1] - BROW_AT[0]),
    "arm_top": (1, 45, 48, 9, ARM_CELL, 2 * POLE),
    "arm_side": (1, 56, 48, 9, ARM_CELL, 2 * POLE),
    "neck_top": (51, 45, 27, 9, NECK, 2 * POLE),
    "neck_side": (51, 56, 27, 9, NECK, 2 * POLE),
    "pole": (118, 25, 9, 50, 2 * POLE, POLE_TOP - FOOT_TOP),
    "foot_top": (105, 1, 16, 16, 2 * FOOT, 2 * FOOT),
    "foot_side": (1, 67, 16, 6, 2 * FOOT, FOOT_TOP),
    "globe_top": (81, 1, 22, 22, GLOBE_CELL, GLOBE_CELL),
    "globe_side": (20, 67, 9, 9, CHORD, PANEL),
}


def corner(cell, point, right, down):
    """A corner at right, down px from the top left of its picture."""
    left, top, width, height, wide, high = CELLS[cell]
    return (*point, left + right / wide * width, top + down / high * height)


def upright_box(cell, half, low, high):
    """The four sides of a square box round the axis."""
    faces = []
    for side in (0, 90, 180, -90):
        c, s = round(math.cos(math.radians(side))), round(
            math.sin(math.radians(side)))
        # Seen from outside, the right is a quarter turn to the left.
        faces.append((cell, side, [
            corner(cell, (half * (c - s * r), half * (s + c * r), up),
                   half * (1 + r), high - up)
            for r, up in ((-1, high), (1, high), (1, low), (-1, low))]))
    return faces


def foot():
    k = FOOT
    return [("foot_top", 0, [corner("foot_top", (x, y, FOOT_TOP), x + k, k - y)
                             for x, y in ((-k, k), (k, k), (k, -k),
                                          (-k, -k))])] + upright_box(
        "foot_side", FOOT, 0.0, FOOT_TOP)


def pole():
    return upright_box("pole", POLE, FOOT_TOP, POLE_TOP)


def beam(top, side, ends, place, under=False):
    """A tilted length of arm. ends is its top and bottom (x, up) at the start
    and at the far end, place gives a point's px along and down its side."""
    k = POLE
    (t0, b0), (t1, b1) = ends

    def at(cell, p, y, down):
        return corner(cell, (p[0], y, p[1]), place(p)[0], down)

    faces = [(top, 0, [at(top, t0, k, 0), at(top, t1, k, 0),
                       at(top, t1, -k, 2 * k), at(top, t0, -k, 2 * k)])]
    for y, turn, order in ((-k, -90, (t0, t1, b1, b0)),
                           (k, 90, (t1, t0, b0, b1))):
        faces.append((side, turn, [at(side, p, y, place(p)[1])
                                   for p in order]))
    if under:
        faces.append((side, 0, [at(side, t, y, d) for t, y, d in
                                ((b1, -k, 0), (b1, k, 2 * k), (b0, k, 2 * k),
                                 (b0, -k, 0))]))
    return faces


def neck(twin=False):
    start = (((0.0, 41.31), (0.0, 38.26)) if twin
             else ((-POLE, POLE_TOP), (POLE, 38.26)))
    c, s = math.cos(SLOPE), math.sin(SLOPE)

    def place(p):
        x, up = p[0] + POLE, p[1] - POLE_TOP
        return x * c + up * s, x * s - up * c
    return beam("neck_top", "neck_side",
                (start, ((ARM_FROM, ARM + POLE), (7.16, ARM - POLE))), place,
                under=True)


def arm(reach):
    return beam("arm_top", "arm_side", (
        ((ARM_FROM, ARM + POLE), (7.16, ARM - POLE)),
        ((reach, ARM + POLE), (reach, ARM - POLE))),
        lambda p: (p[0] - ARM_FROM, ARM + POLE - p[1]))


def on_head(a, b, out):
    """A point a px up the head's face, b to the left and out of it."""
    c, s = math.cos(TILT), math.sin(TILT)
    return (FACE[0] + a * c - out * s, FACE[1] + b, FACE[2] + a * s + out * c)


def head_sides():
    (a, b), d = HEAD, DEEP
    return [(cell, side, [corner(cell, on_head(*p, out), right, -out)
                          for p, right, out in
                          ((first, 0.0, 0.0), (last, wide, 0.0),
                           (last, wide, -d), (first, 0.0, -d))])
            for cell, side, first, last, wide in (
                ("head_near", 180, (-a, b), (-a, -b), 2 * b),
                ("head_far", 0, (a, -b), (a, b), 2 * b),
                ("head_side", -90, (-a, -b), (a, -b), 2 * a))] + [
        ("head_side", 90, [corner("head_side", on_head(x, b, out), x + a, -out)
                           for x, out in ((a, 0.0), (-a, 0.0), (-a, -d),
                                          (a, -d))]),
        # The back, plain, with the picture of a side.
        ("head_side", 0, [corner("head_side", on_head(x, y, -d), x + a,
                                 (y + b) / (2 * b) * d)
                          for x, y in ((a, -b), (a, b), (-a, b), (-a, -b))])]


def head_face():
    a, b = HEAD
    return [("head_face", 180, [corner("head_face", on_head(x, y, 0.0), x + a,
                                     b - y)
                              for x, y in ((-a, b), (a, b), (a, -b),
                                           (-a, -b))])]


def lens(lamp):
    """The square of a lit lens: 0 red, 1 amber, 2 green. Only its corners."""
    k, at = LIT / 2.0, (1 - lamp) * PITCH
    return [on_head(at + x, y, 0.0) for x, y in ((-k, k), (k, k), (k, -k),
                                                 (-k, -k))]


def brow(lamp):
    b, out, at = BROW, BROW_OUT, (1 - lamp) * PITCH
    low, high = at + BROW_AT[0], at + BROW_AT[1]
    return [
        ("brow_out", 0, [corner("brow_out", on_head(high, y, z), y + b, out - z)
                         for y, z in ((-b, out), (b, out), (b, 0), (-b, 0))]),
        ("brow_under", 180, [corner("brow_under", on_head(low, y, z), b - y,
                                    out - z)
                             for y, z in ((b, out), (-b, out), (-b, 0),
                                          (b, 0))]),
        ("brow_front", 180, [corner("brow_front", on_head(a, y, out), b - y,
                                  high - a)
                           for a, y in ((high, b), (high, -b), (low, -b),
                                        (low, b))])]


def globe_sides():
    """Never turned: side k looks 45 * k degrees clockwise of east. Here y is
    the north."""
    (low, floor), (wide, middle), _ = GLOBE
    faces = []
    for k in range(8):
        def at(radius, turn, up, down):
            a = -math.radians(45.0 * k) + turn * math.pi / 8.0
            half = radius * math.sin(math.pi / 8.0) * turn
            return corner("globe_side", (radius * math.cos(a),
                                         radius * math.sin(a), up),
                          CHORD / 2.0 + half, down)
        faces.append(("globe_side", -45 * k, [
            at(wide, -1, middle, 0.0), at(wide, 1, middle, 0.0),
            at(low, 1, floor, PANEL), at(low, -1, floor, PANEL)]))
    return faces


def globe_top():
    """The eight slopes and the flat top, all of one picture."""
    def ring(k):
        radius, up = k
        points = []
        for i in range(8):
            a = -math.radians(45.0 * i - 22.5)
            x, y = radius * math.cos(a), radius * math.sin(a)
            points.append(corner("globe_top", (x, y, up), GLOBE_CELL / 2 + x,
                                 GLOBE_CELL / 2 - y))
        return points
    outer, inner = ring(GLOBE[1]), ring(GLOBE[2])
    # Clockwise from above: a slope's outer edge runs clockwise.
    slopes = [("globe_top", 0, [outer[i], outer[(i + 1) % 8],
                                inner[(i + 1) % 8], inner[i]])
              for i in range(8)]
    return slopes, [("globe_top", 0, inner)]


def block_of(angle, turn, side):
    """angle: the post's, clockwise from east, in degrees."""
    return math.floor((angle - turn - side) / 45.0 + 0.5) % 8


def main():
    slopes, top = globe_top()
    parts = (("foot", foot()), ("pole", pole()), ("neck", neck()),
             ("neck, twin", neck(True)), ("arm, to 19.2", arm(19.2)),
             ("head", head_sides() + head_face()),
             ("brow, red", brow(0)), ("brow, amber", brow(1)),
             ("brow, green", brow(2)),
             ("globe", globe_sides()[:1] + slopes[:1] + top))
    for name, faces in parts:
        print(f"    {name}")
        for cell, side, corners in faces:
            print(f"      {cell} {side}:")
            line = "       "
            for c in corners:
                item = " {:g},{:g},{:g}@{:g},{:g}".format(
                    *(round(v, 2) + 0.0 for v in c))
                if len(line + item) > 79:
                    print(line)
                    line = "       "
                line += item
            print(line)
    print("    lit lenses")
    for lamp, name in enumerate(("red", "amber", "green")):
        print(f"      {name}: " + " ".join("{:g},{:g},{:g}".format(
            *(round(v, 2) for v in p)) for p in lens(lamp)))


if __name__ == "__main__":
    main()
