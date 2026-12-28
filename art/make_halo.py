"""Draws an order's mark as a halo of light (DESIGN.md "Delivery markers"): in
assets/icons/, mark_door.png, mark_beach.png and mark_park.png, the glowing ring
on the ground, and halo_door.png, halo_beach.png and halo_park.png, the wall of
light that stands on it, unrolled.

    python3 art/make_halo.py [DIR]

DIR is assets/icons by default. Needs Pillow.
"""

import math
import os
import sys

from PIL import Image

KINDS = {"door": (0xFF, 0xB9, 0x30), "beach": (0x20, 0xC8, 0xD8),
         "park": (0x6C, 0xE0, 0x48)}
RING = 0.75                     # the ring's diameter in its cell


def lighter(colour, by):
    return tuple(round(c + (255 - c) * by) for c in colour)


def ground(colour, side=256):
    """A bright ring, a soft glow about it and a faint pool inside."""
    image = Image.new("RGBA", (side, side))
    radius = RING * side / 2
    for y in range(side):
        for x in range(side):
            far = math.hypot(x + 0.5 - side / 2, y + 0.5 - side / 2) / radius
            core = math.exp(-((far - 1) / 0.05) ** 2)
            glow = 0.6 * math.exp(-((far - 1) / 0.17) ** 2)
            pool = 0.30 * min(far, 1.0) ** 3 if far < 1 else 0.0
            alpha = min(1.0, core + glow + pool)
            if far * radius > side / 2 - 1:
                alpha = 0.0
            image.putpixel((x, y), lighter(colour, 0.75 * core)
                           + (round(255 * alpha),))
    return image


def wall(colour, wide=256, tall=64):
    """Bright at the foot, gone at the top, with rays; it joins its own end."""
    image = Image.new("RGBA", (wide, tall))
    for x in range(wide):
        a = 2 * math.pi * x / wide
        ray = (0.72 + 0.18 * math.sin(7 * a) + 0.10 * math.sin(17 * a + 2.0))
        reach = 0.75 + 0.25 * math.sin(11 * a + 1.0) ** 2
        for y in range(tall):
            up = 1 - (y + 0.5) / tall          # 0 at the foot, 1 at the top
            alpha = 0.78 * ray * max(0.0, 1 - up / reach) ** 1.5
            image.putpixel((x, y), lighter(colour, 0.6 * (1 - up) ** 4)
                           + (round(255 * alpha),))
    return image


def main():
    folder = sys.argv[1] if len(sys.argv) > 1 else os.path.join(
        os.path.dirname(os.path.abspath(__file__)), "..", "assets", "icons")
    for kind, colour in KINDS.items():
        ground(colour).save(os.path.join(folder, f"mark_{kind}.png"))
        wall(colour).save(os.path.join(folder, f"halo_{kind}.png"))


main()
