"""Renders the pickup that lets a van sail (DESIGN.md "Icons"): assets/icons/
item_helm.png and item_helm_shadow.png.

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_helm_icon.py -- [--out DIR] [--samples N]

It adds an item to render_icons.py, whose own pictures stay as they are: a
ship's wheel of varnished wood, with a brass ring, hub and caps.
"""

import math
import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.path.join(HERE, "render_icons.py")
icons = {"__file__": SCRIPT}
with open(SCRIPT) as source:
    exec(source.read().rsplit("\nmain()", 1)[0], icons)

HOVER, move = icons["HOVER"], icons["move"]
MATERIALS = icons["parts"]["MATERIALS"]
MATERIALS["wood"] = ((0.24, 0.055, 0.011), 0.0, 0.2, 1.0, 0.0)
MATERIALS["brass"] = ((0.90, 0.55, 0.12), 0.55, 0.2, 0.8, 0.0)
SPOKES, TURN = 8, 22.5          # so that no spoke lies along the rim's light
# Half a spoke's outline, px from the hub along it and across: turned wood.
SPOKE = ((1.5, 1.0), (3.4, 1.0), (4.6, 1.5), (5.8, 1.0), (9.6, 1.0),
         (10.2, 1.15), (11.0, 1.7), (12.4, 1.75), (13.4, 1.35), (13.9, 0.7))


def circle(radius, sides=72):
    return [(radius * math.cos(2 * math.pi * i / sides),
             radius * math.sin(2 * math.pi * i / sides))
            for i in range(sides)]


def helm(b):
    middle = HOVER + 2.6
    for k in range(SPOKES):
        place = (move(0, 0, middle, TURN + 360.0 * k / SPOKES)
                 @ icons["Matrix"].Rotation(math.radians(90.0), 4, "Y"))
        b.lathe("item", "wood", [(wide, along) for along, wide in SPOKE],
                place, sides=20)
        b.lathe("item", "brass", [(1.2, 13.5), (1.2, 14.0), (0.7, 14.5)],
                place, sides=20)
    b.frame("item", "wood", circle(10.0), circle(6.7), middle - 1.5,
            middle + 1.5, 0.8)
    b.frame("item", "brass", circle(8.95), circle(7.75), middle + 1.2,
            middle + 1.95, 0.25)
    b.prism("item", "wood", circle(3.7, 40), middle - 1.9, middle + 1.9,
            bevel=0.6)
    b.prism("item", "brass", circle(2.5, 40), middle + 1.6, middle + 2.6,
            bevel=0.5)
    b.ball("item", "brass", move(0, 0, middle + 2.3), 1.2)


def main():
    given = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    options = dict(zip(given[::2], given[1::2]))
    folder = os.path.abspath(options.get(
        "--out", os.path.join(HERE, "..", "assets", "icons")))
    with tempfile.TemporaryDirectory() as temp:
        icons["render_item"]("helm", helm, folder,
                             int(options.get("--samples", 512)),
                             os.path.join(temp, "cell.png"))


main()
