"""Renders assets/effects/pizza_toss.png: the closed box that flies from the
van (DESIGN.md "Delivery markers"), seen from straight above; the engine spins
and scales it.

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_toss.py -- [--out DIR] [--samples N]

One box of render_pizza_icons.py's stack.
"""

import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.path.join(HERE, "render_pizza_icons.py")
pizza = {"__file__": SCRIPT}
with open(SCRIPT) as source:
    exec(source.read().rsplit("\nmain()", 1)[0], pizza)

parts, rounded, move = pizza["parts"], pizza["rounded"], pizza["move"]
SIDE, THICK = pizza["SIDE"], pizza["THICK"]
SIZE = 96                           # texels


def box(b):
    b.prism("item", "flap", rounded(SIDE - 1.0, SIDE - 1.0, 0.8), 0,
            THICK - 1.2, move(0, 0, 0), 0.3)
    b.prism("item", "lid", rounded(SIDE, SIDE, 1.1), THICK - 1.9, THICK,
            move(0, 0, 0), 0.5)
    b.frame("item", "ink", rounded(SIDE - 1.2, SIDE - 1.2, 0.9),
            rounded(SIDE - 3.0, SIDE - 3.0, 0.6), THICK - 0.2, THICK + 0.12)
    pizza["pizza"](b, THICK)


def main():
    given = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    options = dict(zip(given[::2], given[1::2]))
    folder = os.path.abspath(options.get(
        "--out", os.path.join(HERE, "..", "assets", "effects")))
    os.makedirs(folder, exist_ok=True)
    studio = pizza["studio_of"]("toss", box)
    pizza["look_from"](studio, 0.0)
    with tempfile.TemporaryDirectory() as temp:
        image = studio.frame((SIDE / 0.94,) * 2, SIZE,
                             int(options.get("--samples", 512)),
                             os.path.join(temp, "cell.png"))
    pizza["vehicle"]["write_png"](os.path.join(folder, "pizza_toss.png"),
                                  image)


main()
