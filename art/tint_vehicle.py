"""Paints a vehicle's atlas in a colour, as a game would when it loads it.

    blender -b --factory-startup -P art/tint_vehicle.py -- <name> <state>
        OUT.png [R G B]

Reads art/atlas/<name>_<state>.png and its _paint.png. R G B are linear light;
without them the vehicle's own colour is used.
"""

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RENDERER = os.path.join(HERE, "render_vehicle.py")

# The renderer's own functions, without running it.
shared = {"__file__": RENDERER}
with open(RENDERER) as source:
    exec(source.read().rsplit("\nmain()", 1)[0], shared)

name, state, out, *colour = sys.argv[sys.argv.index("--") + 1:]
stem = os.path.join(HERE, "atlas", "%s_%s" % (name, state))
shared["write_png"](os.path.abspath(out), shared["tint"](
    shared["read_image"](stem + ".png"),
    shared["read_image"](stem + "_paint.png"),
    [float(v) for v in colour] or shared["FLEET"][name]["paint"]))
