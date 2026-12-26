"""Renders the icons (DESIGN.md "Icons").

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_icons.py -- [--out DIR] [--samples N]

DIR is assets/icons/ by default. For fuel and wrench it writes:
    map_<name>.png          the minimap's marker, a flat drawing
    item_<name>.png         the pickup lying on the road, from above
    item_<name>_shadow.png  its ground shadow
Uses the vehicles' sky and sun and the buildings' shapes and materials. Needs
Blender 4.3; no numpy, no downloads.
"""

import math
import os
import sys
import tempfile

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
rounded, move = parts["rounded"], parts["move"]
# Brighter than the roofs' steel, which is as dark as the asphalt, and all of
# it clean: stains read as dirt at this size.
parts["MATERIALS"]["steel"] = ((0.60, 0.65, 0.71), 0.35, 0.25, 1.0, 0.0)
parts["CLEAN"] = tuple(parts["MATERIALS"])


# --- The items, in px: +x east, +y north, z up, the origin the pivot.

ITEM_CELL, ITEM_TEXELS = 32, 4      # px, and texels per px
SHADOW_CELL = 64                    # px, at the vehicles' SHADOW_TEXELS
HOVER = 3.0                         # px from the road to the item's underside
RIM = 1.0                           # px of light edge around an item
RIM_LIT, RIM_SHADED = (255, 247, 228), (214, 194, 156)


def fuel(b):
    """A pump on its back, its head raised a little so that the top shows."""
    place = move(-4.8, 1.0, HOVER + 4.4, 0, 14)

    def slab(name, x, y, width, height, low, high, radius, bevel):
        b.prism("item", name, rounded(width, height, radius, at=(x, y)), low,
                high, place, bevel)

    slab("red", 0, 0.8, 16, 24.4, 0, 9, 4.2, 1.8)
    slab("red", 0, -11.2, 19, 4.6, -0.4, 10, 1.8, 1.2)
    slab("cream", 0, 1.4, 11.6, 19.0, 8, 10, 2.6, 0.8)
    slab("dark", 0, 6.0, 8.0, 6.0, 9, 10.5, 1.4, 0.4)
    # A drop, instead of lettering.
    drop = [(2.7 * math.cos(a), 2.7 * math.sin(a) - 3.6)
            for a in (math.radians(150 + 240 * i / 20) for i in range(21))]
    b.prism("item", "red", drop + [(0.0, 2.0)], 9, 11, place, 0.5)
    hose = [(7, -6.4, 5), (10, -7.6, 5), (12.6, -7.4, 5), (14.3, -5.4, 5),
            (14.6, -2, 5), (14.6, 1.4, 5)]
    b.tube("item", "tyre", [place @ p for p in smooth(hose)], 1.75)
    grip = [(14.6, 0.4, 5.4), (14.6, 3, 5.4), (14.3, 7.0, 5.4)]
    b.tube("item", "red", [place @ p for p in smooth(grip)], 2.5)
    spout = [(14.3, 6.8, 5.4), (13.4, 9.6, 5.4), (10.6, 11.0, 5.4),
             (6.5, 11.2, 5.4)]
    b.tube("item", "steel", [place @ p for p in smooth(spout)], 1.7)


def wrench(b):
    """A ring and an open jaw on a fat yellow grip, from south west to north
    east."""
    place = move(0, 0, HOVER, 45)
    ring, jaw = -11.2, 10.4

    def circle(x, radius, sides=48, turn=0.0):
        return [(x + radius * math.cos(2 * math.pi * i / sides + turn),
                 radius * math.sin(2 * math.pi * i / sides + turn))
                for i in range(sides)]

    # frame takes no place, so the ring is given already turned.
    turned = [[(place @ Vector((x, y, 0))).xy for x, y in outline]
              for outline in (circle(ring, 6.4), circle(ring, 3.3))]
    b.frame("item", "steel", *turned, HOVER, HOVER + 6, 1.3)
    b.prism("item", "steel", rounded(14, 5.6, 1), 1, 5.4, place, 1.2)
    lean, half, radius = math.radians(-15), 3.1, 7.2
    start = math.asin(half / radius)
    outline = [(radius * math.cos(a), radius * math.sin(a)) for a in (
        start + (2 * math.pi - 2 * start) * i / 44 for i in range(45))]
    outline += [(-0.4, -half), (-2.2, 0), (-0.4, half)]
    head = place @ Matrix.Translation((jaw, 0, 0)) @ Matrix.Rotation(
        lean, 4, "Z")
    b.prism("item", "steel", outline, 0, 6, head, 1.2)
    b.prism("item", "yellow", rounded(12.6, 7.6, 3.4), -0.4, 7, place, 2.2)


def smooth(points, steps=8):
    """A Catmull-Rom curve through the points."""
    points = [Vector(p) for p in points]
    last, path = len(points) - 1, []
    for i in range(last):
        a, b, c, d = (points[max(0, min(last, i + k))] for k in (-1, 0, 1, 2))
        for t in (j / steps for j in range(steps)):
            path.append(0.5 * (2 * b + (c - a) * t
                               + (2 * a - 5 * b + 4 * c - d) * t * t
                               + (3 * b - a - 3 * c + d) * t ** 3))
    return path + [points[-1]]


def edged(image):
    """The item with its light rim, lit from the north west. The rim's colour
    is under the transparent texels too."""
    width, height, data = image
    reach, out = RIM * ITEM_TEXELS, bytearray()
    span = math.ceil(reach) + 1
    around = sorted((math.hypot(x, y), x, y) for x in range(-span, span + 1)
                    for y in range(-span, span + 1))
    light = [(a + b) / 2 for a, b in zip(RIM_LIT, RIM_SHADED)]
    for y in range(height):
        for x in range(width):
            at = 4 * (y * width + x)
            alpha = data[at + 3] / 255
            if alpha == 1:
                out += data[at:at + 4]
                continue
            near, away = 99.0, (0, 0)
            for far, dx, dy in around:
                if far > near + 1:
                    break
                if 0 <= x + dx < width and 0 <= y + dy < height:
                    cover = data[4 * ((y + dy) * width + x + dx) + 3] / 255
                    if cover > 0.05 and far + 0.5 - cover < near:
                        near, away = far + 0.5 - cover, (dx, dy)
            colour = light
            if away != (0, 0):
                lit = 0.5 + 0.5 * (away[0] + away[1]) / (
                    math.sqrt(2) * math.hypot(*away))
                colour = [s + (l - s) * lit
                          for l, s in zip(RIM_LIT, RIM_SHADED)]
            under = min(max(reach + 0.5 - near, 0.0), 1.0)
            total = alpha + under * (1 - alpha)
            share = alpha / total if total else 0.0
            out += bytes(int(data[at + k] * share + colour[k] * (1 - share)
                             + 0.5) for k in range(3))
            out.append(int(total * 255 + 0.5))
    return width, height, bytes(out)


def render_item(name, build, folder, samples, path):
    def load(spec, given):
        model = parts["Building"]({})
        build(model)
        return model.parts

    # The studio empties the scene before it asks for its model.
    vehicle["load_car"] = load
    vehicle["dress"] = lambda *unused: None
    studio = vehicle["Studio"](name, None, 0)
    studio.turn(0)
    base = os.path.join(folder, "item_" + name)
    vehicle["write_png"](base + ".png", edged(studio.frame(
        (ITEM_CELL, ITEM_CELL), ITEM_CELL * ITEM_TEXELS, samples, path)))
    studio.cast_shadow()
    vehicle["write_png"](base + "_shadow.png", vehicle["soften"](studio.frame(
        (SHADOW_CELL, SHADOW_CELL),
        round(SHADOW_CELL * vehicle["SHADOW_TEXELS"]), samples, path)))


# --- The markers: flat, 64 texels square, x right and y down from the middle.

MAP_SIZE, FINE = 64, 6              # texels, and samples a side in each
CREAM, INK = (255, 244, 220), (43, 38, 44)
RED, TEAL = (212, 36, 28), (0, 128, 138)


def box(x, y, cx, cy, width, height, radius):
    """The distance to a rectangle with round corners, negative inside."""
    dx = abs(x - cx) - width / 2 + radius
    dy = abs(y - cy) - height / 2 + radius
    return (math.hypot(max(dx, 0), max(dy, 0)) + min(max(dx, dy), 0) - radius)


def line(x, y, points, radius):
    """The distance to a thick line with round ends."""
    best = 99.0
    for (ax, ay), (bx, by) in zip(points, points[1:]):
        dx, dy = bx - ax, by - ay
        t = min(max(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy), 0),
                1)
        best = min(best, math.hypot(x - ax - t * dx, y - ay - t * dy))
    return best - radius


def fuel_shape(x, y):
    body = min(box(x, y, -5.5, 0, 21, 34, 4.5),
               box(x, y, -5.5, 15, 26, 6.5, 2.5))
    window = box(x, y, -5.5, -7.5, 11.5, 9.5, 2)
    hose = line(x, y, [(4, 9), (13.5, 9), (15.5, 6.5), (15.5, -7), (9, -14)],
                3.1)
    return min(max(body, -window), hose)


def wrench_shape(x, y):
    # Along the wrench, to the top right, and across it.
    u, v = (x - y) / math.sqrt(2), (x + y) / math.sqrt(2)
    ring = abs(math.hypot(u + 13.9, v) - 6.2) - 2.9
    shaft = box(u, v, 0, 0, 18, 8, 1)
    jaw = max(math.hypot(u - 13.2, v) - 10.4,
              -box(u, v, 23, 0, 21, 8.4, 1.5))
    return min(ring, shaft, jaw)


def marker(colour, shape):
    """The shape on a round badge with a light rim and a thin dark line around
    it, which keeps the rim visible over sand."""
    out = bytearray()
    for row in range(MAP_SIZE):
        for column in range(MAP_SIZE):
            total, cover = [0, 0, 0], 0
            for i in range(FINE * FINE):
                x = column + (i % FINE + 0.5) / FINE - MAP_SIZE / 2
                y = row + (i // FINE + 0.5) / FINE - MAP_SIZE / 2
                r = math.hypot(x, y)
                if r > 31:
                    continue
                cover += 1
                ink = (INK if r > 29.2 else CREAM if r > 25.4
                       or shape(x, y) < 0 else colour)
                for k in range(3):
                    total[k] += ink[k]
            out += (bytes(round(t / cover) for t in total) if cover
                    else bytes(INK))
            out.append(round(255 * cover / FINE ** 2))
    return MAP_SIZE, MAP_SIZE, bytes(out)


ICONS = {"fuel": (fuel, RED, fuel_shape),
         "wrench": (wrench, TEAL, wrench_shape)}


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    folder, samples = os.path.join(HERE, "..", "assets", "icons"), 512
    while args:
        word = args.pop(0)
        if word == "--out":
            folder = args.pop(0)
        elif word == "--samples":
            samples = int(args.pop(0))
        else:
            sys.exit("unknown argument: " + word)
    folder = os.path.abspath(folder)
    os.makedirs(folder, exist_ok=True)
    with tempfile.TemporaryDirectory() as temp:
        for name, (build, colour, shape) in ICONS.items():
            vehicle["write_png"](os.path.join(folder, f"map_{name}.png"),
                                 marker(colour, shape))
            render_item(name, build, folder, samples,
                        os.path.join(temp, "cell.png"))


main()
