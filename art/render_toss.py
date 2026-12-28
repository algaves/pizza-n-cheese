"""Renders assets/effects/pizza_flight.png: the closed box that flies from the
van to a customer's hands (DESIGN.md "The box in flight"), spinning and
swaying. A row is the flight's heading in the world, a column how much of the
way it has gone; the sun stays with the world.

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_toss.py -- [--out DIR] [--samples N]

The pizza on the lid is that of render_pizza_icons.py's stack.
"""

import math
import os
import sys
import tempfile

from mathutils import Matrix

HERE = os.path.dirname(os.path.abspath(__file__))


def functions_of(script):
    """A sibling script's definitions, without running it."""
    path = os.path.join(HERE, script)
    scope = {"__file__": path}
    with open(path) as source:
        exec(source.read().rsplit("\nmain()", 1)[0], scope)
    return scope


pizza = functions_of("render_pizza_icons.py")
moves = functions_of("render_people_moves.py")      # for its indexed PNG
parts, rounded, move = pizza["parts"], pizza["rounded"], pizza["move"]
in_metres, METRE = pizza["in_metres"], pizza["METRE"]
SIDE, THICK = pizza["SIDE"], 4.6

HEADINGS, FRAMES = 8, 16            # rows, and columns
CELL, TEXELS = 1.5 * SIDE, 96       # what a cell covers, and its texels
AWAY = 7.0 * SIDE                   # the eye, near, so that it looks deep
SPIN = 360.0                        # degrees on the way: the same print again
TILT, LEAD = 46.0, 200.0            # degrees at most, and where it leans first

# The lid and its print are more matt than the stack's: tilted, they would turn
# white in the sun.
parts["MATERIALS"].update({
    "lid": ((1.0, 0.93, 0.79), 0.0, 0.7, 0.0, 0.0),
    "ink": ((0.62, 0.012, 0.008), 0.0, 0.65, 0.0, 0.0),
    "kraft": ((0.56, 0.33, 0.14), 0.0, 0.6, 0.1, 0.0),
    "crease": ((0.20, 0.095, 0.035), 0.0, 0.8, 0.0, 0.0)})
parts["CLEAN"] = tuple(parts["MATERIALS"])


def box(b):
    """Its middle at the origin: a kraft tray, and an ivory lid with its flaps
    down over it, a tab in front, red round the edge and on the sides."""
    low = -THICK / 2
    place = move(0, 0, low)
    tray, lid = SIDE - 0.9, SIDE
    b.prism("item", "kraft", rounded(tray, tray, 0.8), 0, 2.0, place, 0.3)
    b.prism("item", "crease", rounded(tray - 0.5, tray - 0.5, 0.8), 1.0, 2.3,
            place)
    b.prism("item", "lid", rounded(lid, lid, 1.0), 1.75, THICK, place, 0.5)
    b.frame("item", "ink", rounded(lid + 0.16, lid + 0.16, 1.05),
            rounded(lid - 0.6, lid - 0.6, 0.8), low + 2.35, low + 3.35)
    top = low + THICK
    b.frame("item", "ink", rounded(lid - 1.1, lid - 1.1, 0.9),
            rounded(lid - 3.1, lid - 3.1, 0.6), top - 0.2, top + 0.12)
    for turn in range(0, 360, 90):      # the tabs that keep it closed
        b.prism("item", "kraft", rounded(4.4, 0.7, 0.3), 0.9, 2.5,
                move(0, 0, low, turn) @ move(0, -lid / 2, 0), 0.2)
    # Under it, the pizzeria's round stamp.
    b.frame("item", "ink", pizza["circle"](6.4), pizza["circle"](5.4),
            low - 0.08, low + 0.2)
    b.prism("item", "ink", pizza["circle"](3.4), -0.08, 0.2, place)
    pizza["pizza"](b, top)


def flying(heading, frame):
    """Level at both ends and square to its way, so that it leaves the van and
    comes to the hands as they hold it, and can go round again."""
    t = frame / FRAMES
    lean = TILT * math.sin(math.pi * t) ** 0.6
    way = LEAD - 360.0 * t
    turn = Matrix.Rotation(math.radians(-heading * 360.0 / HEADINGS), 4, "Z")
    about = Matrix.Rotation(math.radians(way), 4, "Z")
    return (turn @ about @ Matrix.Rotation(math.radians(lean), 4, "Y") @
            about.inverted() @
            Matrix.Rotation(math.radians(-SPIN * t), 4, "Z"))


def save(path, image):
    """In 255 colours, a quarter of the file."""
    people = moves["people"]
    moves["write_indexed"](path, people["few_colours"](people["bleed"](image)))


def main():
    given = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    options = dict(zip(given[::2], given[1::2]))
    folder = os.path.abspath(options.get(
        "--out", os.path.join(HERE, "..", "assets", "effects")))
    os.makedirs(folder, exist_ok=True)
    studio = pizza["studio_of"]("toss", box)
    pizza["look_from"](studio, 0.0)
    camera = studio.scene.camera
    camera.data.type = "PERSP"
    camera.data.angle = 2.0 * math.atan(CELL / 2.0 / AWAY)
    camera.location = (0.0, 0.0, AWAY / METRE)
    home = {ob: ob.matrix_world.copy() for ob in studio.parts.values()}
    cells = []
    with tempfile.TemporaryDirectory() as temp:
        for heading in range(HEADINGS):
            for frame in range(FRAMES):
                for ob, place in home.items():
                    ob.matrix_world = in_metres(flying(heading, frame)) @ place
                cells.append(studio.frame(
                    (CELL,) * 2, TEXELS, int(options.get("--samples", 128)),
                    os.path.join(temp, "cell.png")))
    save(os.path.join(folder, "pizza_flight.png"),
         pizza["sheet"](cells, FRAMES))


main()
