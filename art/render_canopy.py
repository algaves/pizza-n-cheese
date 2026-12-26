"""Renders the canopy of the filling station (DESIGN.md "Buildings").

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_canopy.py -- [--out DIR] [--samples N]

It writes to DIR, assets/sprites/, as for the trees, but one cell and not
square, all from straight above:
    gas_canopy.png         the roof on its posts, for over the vehicles
    gas_canopy_base.png    the island with its pumps and posts, for under them
    gas_canopy_shadow.png  the soft shadow of both
Uses the vehicles' sky and sun, from render_vehicle.py, and the buildings'
parts. It never turns, so the sun stays in the north west. Needs Blender 4.3;
no numpy, no downloads.

Points are in px from the middle of the island: x east, y north, z up.
"""

import math
import os
import sys
import tempfile

import bpy
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))


def functions_of(script):
    """A sibling script's definitions, without running it."""
    path = os.path.join(HERE, script)
    scope = {"__file__": path}
    with open(path) as source:
        exec(source.read().rsplit("\nmain()", 1)[0], scope)
    return scope


parts = functions_of("building_parts.py")
vehicle, move, rounded = parts["vehicle"], parts["move"], parts["rounded"]
METRE = parts["METRE"]
TEXELS = 8.0 / 3.0                      # per px, as the trees
SIZE, RADIUS = (130, 80), 14            # of the roof
LOW, HIGH = 34, 42                      # its edge
POSTS = (-43, 43)                       # their x, on the island
SHADE = 0.78                            # of the light, under the roof
# px, and the middle from the island's: east, south.
CELLS = {"": ((138, 87), (0, 0)), "_base": ((108, 30), (0, 0)),
         "_shadow": ((180, 132), (18, 18))}


def roof(b):
    width, depth = SIZE
    b.frame("canopy", "red", rounded(width, depth, RADIUS),
            rounded(width - 13, depth - 13, RADIUS - 6.5), LOW, HIGH, 3.2)
    deck = HIGH - 4
    b.prism("canopy", "cream", rounded(width - 7, depth - 7, RADIUS - 3.5),
            LOW + 1, deck)
    for x in (-39, 39):                 # roof lights over the lanes
        b.box("canopy", "white", x, 0, deck, 21, 44, 2.4, 0.9, radius=4)
        b.box("canopy", "glass", x, 0, deck + 1, 15.6, 38.6, 2, 0.4, radius=2)
        for y in (-7, 7):
            b.box("canopy", "white", x, y, deck + 1, 17, 1.7, 2.6, 0.5)
    b.lathe("canopy", "red", [(17.6, 0), (17.6, 1.6), (16.8, 2.4), (0.1, 2.6)],
            move(0, 0, deck), 72)
    drop = [(0, 13)] + [(8.4 * math.cos(a), 8.4 * math.sin(a)) for a in (
        math.radians(145 + 250 * i / 40) for i in range(41))]
    b.prism("canopy", "white", drop, deck + 2, deck + 4, move(0, -2.4, 0), 0.7)


def island(b):
    b.box("base", "stone", 0, 0, 0, 100, 19, 2, 0.7, radius=9.4)
    b.box("base", "cream", 0, 0, 1, 95, 14, 1.8, 0.6, radius=6.9)
    for x in POSTS:
        b.lathe("base", "red", [(4.6, 2), (4.6, 4), (3.6, 5)], move(x, 0, 0),
                32)
        b.lathe("base", "white", [(2.9, 3), (2.9, LOW + 1)], move(x, 0, 0), 32)
    for x in (-18, 18):                 # each pump serves both sides
        b.box("base", "red", x, 0, 2, 17, 11, 2, 0.6, radius=2)
        b.box("base", "red", x, 0, 3, 14.6, 8.6, 14, 1.5, radius=2.6)
        for way in (-1, 1):
            b.box("base", "cream", x, way * 4.2, 5, 9.4, 1.8, 9, 0.5)
            b.tube("base", "tyre", [
                (x + way * dx, way * y, z) for dx, y, z in (
                    (6.4, 0.5, 15), (9.4, 1.4, 15), (10.6, 3.4, 11),
                    (10, 5.6, 6), (8, 6.4, 6), (7, 5, 9))], 0.9, 10)
            b.box("base", "steel", x + way * 6.6, way * 4.6, 8, 2.2, 2.6, 4,
                  0.5)
        b.box("base", "cream", x, 0, 16.4, 11, 5, 1.6, 0.6, radius=1.8)
    for way in (-1, 1):                 # a bin at each end
        b.lathe("base", "teal", [(2.6, 2), (3, 7), (2.4, 7.6), (0.1, 7.8)],
                move(way * 34, 0, 0), 24)


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    options = {"--out": os.path.join(HERE, "..", "assets", "sprites"),
               "--samples": "256"}
    for option in options:
        if option in args:
            options[option] = args[args.index(option) + 1]
    samples = int(options["--samples"])

    def build(*unused):
        made = parts["Building"]({})
        roof(made)
        island(made)
        return made.parts

    # The studio empties the scene before it asks for its model.
    vehicle["load_car"], vehicle["dress"] = build, lambda *unused: None
    studio = vehicle["Studio"]("gas_canopy", None, 0)
    studio.turn(0)
    studio.camera.sensor_fit = "HORIZONTAL"
    place = studio.scene.camera.location
    with tempfile.TemporaryDirectory() as temp:
        for suffix, (cell, middle) in CELLS.items():
            texels = TEXELS
            if suffix == "_shadow":
                for ob in studio.parts.values():
                    ob.hide_render = False
                studio.cast_shadow()
                texels = vehicle["SHADOW_TEXELS"]
            else:
                for name, ob in studio.parts.items():
                    ob.visible_camera = name.startswith(
                        "base" if suffix else "canopy")
                    # In its own even shade, or the island would be too dark.
                    ob.hide_render = bool(suffix) and not ob.visible_camera
            place.xy = middle[0] / METRE, -middle[1] / METRE
            picture = studio.frame(cell, round(cell[0] * texels), samples,
                                   os.path.join(temp, "cell.png"))
            if suffix == "_shadow":
                picture = vehicle["soften"](picture)
            elif suffix:
                width, height, data = picture
                picture = (width, height, bytes(
                    v if i % 4 == 3 else round(v * SHADE)
                    for i, v in enumerate(data)))
            vehicle["write_png"](os.path.join(
                os.path.abspath(options["--out"]),
                f"gas_canopy{suffix}.png"), picture)
            print("picture", suffix, picture[:2])


main()
