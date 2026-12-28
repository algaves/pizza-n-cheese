"""Paints a vehicle's atlas in a colour, as a game would when it loads it.

    blender -b --factory-startup -P art/tint_vehicle.py -- <name> <state>
        OUT.png [half] [R G B]

Reads art/atlas/<name>_<state>.png and its _paint.png. R G B are linear light;
without them the vehicle's own colour is used. With "half" the picture is half
the size, as the damaged looks are in assets/sprites/.
"""

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RENDERER = os.path.join(HERE, "render_vehicle.py")

# The renderer's own functions, without running it.
shared = {"__file__": RENDERER}
with open(RENDERER) as source:
    exec(source.read().rsplit("\nmain()", 1)[0], shared)


def halve(image):
    """Every four texels as one, the colours weighted by alpha."""
    width, height, data = image
    out = bytearray()
    for y in range(0, height, 2):
        for x in range(0, width, 2):
            four = [4 * ((y + j) * width + x + i)
                    for j in (0, 1) for i in (0, 1)]
            total = sum(data[k + 3] for k in four)
            for c in range(3):
                out.append((sum(data[k + c] * data[k + 3] for k in four) +
                            total // 2) // total if total else 0)
            out.append((total + 2) // 4)
    return width // 2, height // 2, bytes(out)


name, state, out, *colour = sys.argv[sys.argv.index("--") + 1:]
half = colour[:1] == ["half"]
stem = os.path.join(HERE, "atlas", "%s_%s" % (name, state))
picture = shared["tint"](
    shared["read_image"](stem + ".png"),
    shared["read_image"](stem + "_paint.png"),
    [float(v) for v in colour[half:]] or shared["FLEET"][name]["paint"])
shared["write_png"](os.path.abspath(out),
                    halve(picture) if half else picture)
