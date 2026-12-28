"""Draws an order's mark as a faint halo (DESIGN.md "Delivery markers"): in
assets/icons/, mark_base.png, mark_door.png, mark_beach.png and mark_park.png, the thin ring
on the ground, and halo_base.png, halo_door.png, halo_beach.png and halo_park.png, the faint
wall that stands on it, unrolled.

    python3 art/make_halo.py [DIR]

DIR is assets/icons by default. Needs Pillow.
"""

import math
import os
import sys

from PIL import Image

KINDS = {"base": (0xD4, 0x24, 0x1C), "door": (0xFF, 0xB9, 0x30), "beach": (0x2A, 0xB4, 0xC0),
         "park": (0x62, 0xC0, 0x46)}
RING = 0.75                     # the ring's diameter in its cell


def ground(colour, side=256):
    """A thin ring with soft edges, half seen through, and nothing else."""
    image = Image.new("RGBA", (side, side))
    radius = RING * side / 2
    for y in range(side):
        for x in range(side):
            far = math.hypot(x + 0.5 - side / 2, y + 0.5 - side / 2)
            inside = min(1.0, max(0.0, 0.045 * radius - abs(far - radius) + 0.5))
            image.putpixel((x, y), colour + (round(255 * 0.6 * inside),))
    return image


def wall(colour, wide=256, tall=64):
    """A faint band at the foot, gone at the top: the same all round."""
    image = Image.new("RGBA", (wide, tall))
    for y in range(tall):
        up = 1 - (y + 0.5) / tall          # 0 at the foot, 1 at the top
        for x in range(wide):
            image.putpixel((x, y), colour + (round(255 * 0.3 * (1 - up) ** 1.5),))
    return image


def main():
    folder = sys.argv[1] if len(sys.argv) > 1 else os.path.join(
        os.path.dirname(os.path.abspath(__file__)), "..", "assets", "icons")
    for kind, colour in KINDS.items():
        ground(colour).save(os.path.join(folder, f"mark_{kind}.png"))
        wall(colour).save(os.path.join(folder, f"halo_{kind}.png"))


main()
