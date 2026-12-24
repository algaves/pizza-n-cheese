"""Generates assets/ground/*.png, the textures the game composes the ground of.

    python3 -B art/render_ground.py SCAN_DIR [OUT_DIR]

Needs numpy and Pillow, not Blender. SCAN_DIR holds the 1k diffuse maps that
"render_tiles.py SCAN_DIR" downloads (Poly Haven, CC0 1.0): clean_asphalt,
concrete_floor_worn_001, leafy_grass and brown_mud_dry. Only their grain is
used; shapes and colours are made here.

64 texels are 40 world px. Every picture has north at the top and is lit from
the north-west, so none may be rotated or flipped.

    {dirt,gravel,grass,sand,mud,water,ice}.png
        256 * 256, seamless, even detail, for hex-tiling with random offsets
    asphalt_wang.png
        4 * 4 pieces of 64 * 64. Piece i, at column i % 4 and row i // 4, has
        edge colours north i & 1, east i >> 1 & 1, south i >> 2 & 1 and west
        i >> 3 & 1. Edges of one colour have identical border texels.
    paving.png
        four 64 * 64 variants of 2 * 2 slab paving with identical borders
    detail.png
        256 * 256 grey grain of mean 128, to multiply over everything
"""

import math
import os
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
SUPER = 4  # painted at 4 times the size, then area filtered


def rgb(r, g, b):
    return np.array([r, g, b], np.float32) / 255.0


class Field:
    """A square of `size` world px that wraps; v grows to the south."""

    def __init__(self, texels, size, scans):
        self.n = texels * SUPER
        self.size = size
        self.scale = self.n / size  # painting px per world px
        self.scans = scans
        axis = (np.arange(self.n, dtype=np.float32) + 0.5) / self.scale
        self.u, self.v = np.meshgrid(axis, axis)

    def noise(self, seed, per_40, beta=1.4):
        """Zero mean, unit deviation, lowest wave `per_40` per 40 world px."""
        rng = np.random.default_rng(seed)
        fy = np.fft.fftfreq(self.n)[:, None] * self.n
        fx = np.fft.rfftfreq(self.n)[None, :] * self.n
        f = np.sqrt(fx * fx + fy * fy)
        f[0, 0] = 1.0
        repeats = self.size / 40.0
        amp = (f ** -beta * np.exp(-(per_40 * repeats / f) ** 4) *
               np.exp(-(f / (60.0 * repeats)) ** 2))
        amp[0, 0] = 0.0
        out = np.fft.irfft2(amp * np.exp(2j * np.pi * rng.random(f.shape)),
                            s=(self.n, self.n))
        return ((out - out.mean()) / out.std()).astype(np.float32)

    def grain(self, asset):
        """A scan's fine detail, one repeat per 40 world px."""
        repeats = int(round(self.size / 40.0))
        side = self.n // repeats
        path = os.path.join(self.scans, asset + "_Diffuse.jpg")
        a = np.asarray(Image.open(path).convert("L").resize(
            (side, side), Image.BOX), np.float32)
        a = a - blur(a, side / 23.0)
        return np.tile(a / a.std(), (repeats, repeats))

    def jittered(self, seed, per_side, jitter=0.45):
        """Points spread evenly: one in each cell of a grid."""
        rng = np.random.default_rng(seed)
        step = self.size / per_side
        points = [((i + 0.5 + rng.uniform(-jitter, jitter)) * step,
                   (j + 0.5 + rng.uniform(-jitter, jitter)) * step)
                  for j in range(per_side) for i in range(per_side)]
        rng.shuffle(points)
        return points, rng

    def window(self, u, v, reach):
        """Indices and offsets of the wrapped square around a point."""
        r = int(reach * self.scale) + 2
        cx, cy = int(u * self.scale), int(v * self.scale)
        cols = np.arange(cx - r, cx + r + 1)
        rows = np.arange(cy - r, cy + r + 1)
        dx = (cols + 0.5) / self.scale - u
        dy = (rows + 0.5) / self.scale - v
        index = np.ix_(rows % self.n, cols % self.n)
        return index, dx[None, :], dy[:, None]


def blur(a, sigma):
    """Periodic Gaussian blur."""
    fy = np.fft.fftfreq(a.shape[0])[:, None]
    fx = np.fft.rfftfreq(a.shape[1])[None, :]
    g = np.exp(-2.0 * (np.pi * sigma) ** 2 * (fx * fx + fy * fy))
    return np.fft.irfft2(np.fft.rfft2(a) * g, s=a.shape)


def light(field, colour, height):
    """Shade and short cast shadows from a sun in the north-west."""
    s = field.scale
    du = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * s / 2.0
    dv = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * s / 2.0
    lz = math.cos(math.radians(40.0))
    lu = lv = -math.sin(math.radians(40.0)) / math.sqrt(2.0)
    facing = (lz - du * lu - dv * lv) / np.sqrt(du * du + dv * dv + 1.0)
    shade = 0.5 + 0.5 * np.clip(facing, 0.0, None) / lz
    hidden = np.zeros(height.shape, bool)
    rise = math.sqrt(2.0) / math.tan(math.radians(40.0))
    for step in range(2, int(2.5 * s), 2):
        above = np.roll(height, (step, step), (0, 1)) - rise * step / s
        hidden |= above > height + 0.15
    shade = np.where(hidden, shade * 0.62, shade)
    return np.clip(colour * shade[..., None], 0.0, 1.0)


def finish(colour):
    """Area filter, sharpen and grade, as render_tiles.py does."""
    n = colour.shape[0] // SUPER
    a = colour.reshape(n, SUPER, n, SUPER, 3).mean((1, 3))
    soft = sum(np.roll(a, (i, j), (0, 1)) * (2 - abs(i)) * (2 - abs(j))
               for i in (-1, 0, 1) for j in (-1, 0, 1)) / 16.0
    a = a + 0.7 * (a - soft)
    a = np.clip((a - 0.45) * 1.08 + 0.45, 0.0, 1.0)
    return np.rint(a * 255.0).astype(np.uint8)


def stones(f, colour, height, points, rng, size, tones, rise):
    for u, v in points:
        a = rng.uniform(*size)
        angle = rng.uniform(0.0, math.pi)
        tone = rgb(*tones[rng.integers(len(tones))])
        index, dx, dy = f.window(u, v, a * 1.4)
        c, s = math.cos(angle), math.sin(angle)
        d = np.hypot((c * dx + s * dy) / a, (c * dy - s * dx) / (a * 0.72))
        top = rise * a * np.sqrt(np.maximum(1.0 - d * d, 0.0))
        under = height[index]
        on = (d < 1.0) & (top > under)
        part = colour[index]
        foot = (d >= 1.0) & (d < 1.3) & (under <= 0.3)
        part[foot] *= 0.66
        part[on] = tone
        colour[index] = part
        height[index] = np.where(on, top, under)


# ------------------------------------------------------------- the grounds

def dirt(f):
    g = f.grain("brown_mud_dry")
    colour = rgb(128, 82, 40) * (1.0 + 0.20 * g + 0.07 *
                                 f.noise(7, 8))[..., None]
    speck = f.noise(8, 22, 0.4)
    colour = np.where((speck > 1.9)[..., None], rgb(182, 140, 88), colour)
    colour = np.where((speck < -2.0)[..., None], rgb(68, 42, 22), colour)
    height = 0.12 * f.noise(9, 6)
    points, rng = f.jittered(10, 11)
    stones(f, colour, height, points, rng, (0.5, 1.2),
           ((166, 132, 90), (132, 100, 66), (108, 76, 46)), 0.7)
    return colour, height


def gravel(f):
    g = f.grain("clean_asphalt")
    colour = rgb(92, 78, 62) * (1.0 + 0.3 * g)[..., None]
    height = np.zeros(colour.shape[:2], np.float32)
    points, rng = f.jittered(31, 50)
    stones(f, colour, height, points, rng, (1.3, 2.7),
           ((176, 170, 156), (138, 132, 122), (192, 180, 156), (116, 108, 100),
            (160, 136, 108)), 0.7)
    return colour * (1.0 + 0.09 * g)[..., None], height


GREENS = ((52, 108, 14), (86, 146, 20), (122, 176, 28), (170, 200, 40),
          (70, 128, 16))


def grass(f):
    colour = rgb(36, 66, 12) * (1.0 + 0.35 *
                                f.grain("leafy_grass"))[..., None]
    height = np.zeros(colour.shape[:2], np.float32)
    # Two layers, each evenly spread, so the ground shows nowhere much.
    for seed in (100, 101):
        points, rng = f.jittered(seed, 45)
        for u, v in points:
            length = rng.uniform(4.2, 6.2)
            angle = rng.uniform(0.0, 2.0 * math.pi)
            base = rng.uniform(0.2, 1.8)
            tilt = rng.uniform(-0.3, 0.3)
            tone = rgb(*GREENS[rng.choice(5, p=np.array(
                (3, 4, 3, 0.8, 3)) / 13.8)])
            index, dx, dy = f.window(u, v, length * 0.6)
            c, s = math.cos(angle), math.sin(angle)
            along = (c * dx + s * dy) / (length / 2.0)
            across = c * dy - s * dx
            width = 0.3 * length * np.maximum(1.0 - along * along, 0.0)
            top = base + tilt * along * length / 4.0 + 0.4 * np.abs(across)
            under = height[index]
            on = (np.abs(across) < width) & (top > under)
            part = colour[index]
            part[on & (across >= 0)] = tone
            part[on & (across < 0)] = tone * 0.8
            part[on & (np.abs(across) < 0.22)] = np.minimum(tone * 1.22, 1.0)
            colour[index] = part
            height[index] = np.where(on, top, under)
    return colour, height


def sand(f):
    wob = f.noise(3, 3, 1.8)
    wave = np.sin(2.0 * math.pi * (4 * f.u + 16 * f.v) / f.size + 1.1 * wob)
    ridge = np.clip(wave, 0.0, 1.0) ** 2
    colour = rgb(226, 178, 86) * (
        1.0 + 0.09 * f.grain("concrete_floor_worn_001") + 0.08 * ridge -
        0.06 * np.clip(-wave, 0.0, 1.0))[..., None]
    height = 0.55 * ridge
    points, rng = f.jittered(41, 9)
    stones(f, colour, height, points, rng, (0.5, 0.9),
           ((240, 226, 186), (176, 128, 72)), 0.8)
    return colour, height


def mud(f):
    g = f.grain("brown_mud_dry")
    wob = f.noise(9, 3, 1.8)
    colour = rgb(88, 52, 30) * (1.0 + 0.16 * g + 0.08 * wob)[..., None]
    height = 0.45 * f.noise(52, 5, 1.6) + 0.12 * g
    points, rng = f.jittered(51, 8)
    for u, v in points:
        r = rng.uniform(1.6, 3.0)
        index, dx, dy = f.window(u, v, r * 2.6)
        d = np.hypot(dx / 1.4, dy) + 0.7 * wob[index]
        part, under = colour[index], height[index]
        part[d < r + 0.8] *= 0.62
        pool = d < r
        part[pool] = rgb(62, 44, 34)
        shine = pool & (np.abs(d - 0.55 * r) < 0.45) & (dx < 0) & (dy < 0)
        part[shine] = rgb(156, 142, 130)
        colour[index] = part
        height[index] = np.where(pool, -0.4, under)
    return colour, height


def water(f):
    wob = f.noise(9, 3, 1.8)
    flow = 2.0 * math.pi / f.size
    swell = (np.sin(flow * (8 * f.u + 12 * f.v) + 1.4 * wob) +
             np.sin(flow * (-12 * f.u + 8 * f.v) + 1.1 * f.noise(4, 3, 1.8)))
    colour = rgb(24, 104, 176) * (
        1.0 + 0.11 * swell +
        0.05 * f.grain("concrete_floor_worn_001"))[..., None]
    speck = f.noise(3, 45, 0.3)
    colour[(swell > 1.25) & (speck > 0.2)] = rgb(96, 184, 226)
    points, rng = f.jittered(71, 11)
    for u, v in points:
        half = rng.uniform(1.0, 2.4)
        index, dx, dy = f.window(u, v, half + 1.0)
        streak = ((np.abs(dy - 0.6 * np.sin(dx * 0.9)) < 0.45) &
                  (np.abs(dx) < half))
        part = colour[index]
        part[streak] = rgb(176, 228, 248)
        colour[index] = part
    return colour, np.zeros(colour.shape[:2], np.float32)


def ice(f):
    wob = f.noise(9, 3, 1.8)
    sheen = np.sin(2.0 * math.pi * (8 * f.u - 8 * f.v) / f.size + 1.5 * wob)
    colour = rgb(166, 212, 236) * (
        1.0 + 0.05 * sheen +
        0.05 * f.grain("concrete_floor_worn_001"))[..., None]
    colour[sheen > 0.85] = rgb(204, 236, 248)
    points, rng = f.jittered(81, 7)
    for u, v in points:
        half = rng.uniform(2.5, 5.0)
        slope = rng.uniform(-0.8, 0.8)
        phase = rng.uniform(0.0, 6.0)
        index, dx, dy = f.window(u, v, half * 1.8)
        path = slope * dx + 0.7 * np.sin(dx * 1.1 + phase) + 0.4 * wob[index]
        span = np.abs(dx) < half
        part = colour[index]
        part[span & (np.abs(dy - path - 0.7) < 0.4)] = rgb(108, 162, 198)
        part[span & (np.abs(dy - path) < 0.35)] = rgb(236, 248, 255)
        colour[index] = part
    return colour, np.zeros(colour.shape[:2], np.float32)


GROUNDS = (dirt, gravel, grass, sand, mud, water, ice)


# ------------------------------------------------------- asphalt and paving

def asphalt(g, low, speck):
    colour = rgb(82, 82, 118) * (1.0 + 0.22 * g + 0.02 * low)[..., None]
    colour += np.where(speck > 1.7, 0.14, 0.0)[..., None]
    colour -= np.where(speck < -1.8, 0.10, 0.0)[..., None]
    return colour


def grains(f, piece):
    """The grain, soft noise and speckle of one asphalt piece. Piece -1 is
    what every border is made of."""
    rng = np.random.default_rng(500 + piece)
    g = f.grain("clean_asphalt")
    g = np.roll(g, tuple(rng.integers(f.n, size=2)), (0, 1))
    g = (0.35 * g + f.noise(600 + piece, 40, 0.3)) / math.hypot(0.35, 1.0)
    return (np.clip(g, -1.8, 2.2), f.noise(700 + piece, 6),
            f.noise(800 + piece, 45, 0.3))


def crack(colour, across, along):
    """A hairline over a vertical edge: `across` is the distance to it."""
    path = 1.1 * np.sin(across * 0.55) + 0.5 * np.sin(across * 1.7)
    wide = 0.55 * np.clip(1.0 - np.abs(across) / 8.0, 0.0, 1.0) + 0.1
    on = (np.abs(across) < 7.0) & (np.abs(along - path) < wide)
    return np.where(on[..., None], colour * 0.86, colour)


def patch(colour, across, along):
    """A faint, rounded repair over a horizontal edge."""
    d = np.hypot(across / 4.5, along / 6.0) + 0.12 * np.sin(along * 1.3)
    shade = 0.035 * np.clip((1.0 - d) * 4.0, 0.0, 1.0)
    return colour * (1.0 - shade)[..., None]


def wang(scans):
    f = Field(64, 40.0, scans)
    u, v = f.u, f.v
    shared = grains(f, -1)
    # 0 at a piece's border rising to 1 a few texels in.
    edge = np.minimum(np.minimum(u, 40.0 - u), np.minimum(v, 40.0 - v))
    w = np.clip((edge - 0.7) / 3.0, 0.0, 1.0)
    keep = np.hypot(w, 1.0 - w)  # so the blend keeps its contrast
    pieces = []
    for i in range(16):
        north, east = i & 1, i >> 1 & 1
        south, west = i >> 2 & 1, i >> 3 & 1
        colour = asphalt(*((own * w + base * (1.0 - w)) / keep
                           for base, own in zip(shared, grains(f, i))))
        if north:
            colour = patch(colour, v, u - 20.0)
        if south:
            colour = patch(colour, v - 40.0, u - 20.0)
        if west:
            colour = crack(colour, u, v - 20.0)
        if east:
            colour = crack(colour, u - 40.0, v - 20.0)
        pieces.append(finish(np.clip(colour, 0.0, 1.0)))
    # One border row for each horizontal colour and one column for each
    # vertical colour, so that equal colours match texel for texel.
    rows = [(pieces[0][0].astype(int) + pieces[0][-1]) // 2,
            (pieces[5][0].astype(int) + pieces[5][-1]) // 2]
    cols = [(pieces[0][:, 0].astype(int) + pieces[0][:, -1]) // 2,
            (pieces[10][:, 0].astype(int) + pieces[10][:, -1]) // 2]
    corner = rows[0][0].copy()
    for line in rows + cols:
        line[0] = line[-1] = corner
    sheet = np.zeros((256, 256, 3), np.uint8)
    for i, piece in enumerate(pieces):
        piece[0] = rows[i & 1]
        piece[-1] = rows[i >> 2 & 1]
        piece[:, -1] = cols[i >> 1 & 1]
        piece[:, 0] = cols[i >> 3 & 1]
        sheet[i // 4 * 64:i // 4 * 64 + 64, i % 4 * 64:i % 4 * 64 + 64] = piece
    return sheet


def paving(scans):
    """Slabs of 20 world px; the variants differ by marks inside them."""
    f = Field(64, 40.0, scans)
    u, v = f.u, f.v
    g = 1.0 + 0.05 * f.grain("concrete_floor_worn_001") + 0.02 * f.noise(
        6, 30, 0.6)
    tints = np.array(((0.98, 1.02), (1.01, 0.99)), np.float32)
    joint = np.minimum(np.abs((u + 10.0) % 20.0 - 10.0),
                       np.abs((v + 10.0) % 20.0 - 10.0))
    i, j = (u // 20).astype(int), (v // 20).astype(int)
    lx, ly = u % 20.0, v % 20.0
    lit = (lx >= 0.55) & (lx < 1.6) | (ly >= 0.55) & (ly < 1.6)
    dim = (lx > 18.4) & (lx <= 19.45) | (ly > 18.4) & (ly <= 19.45)
    strip = []
    for variant in range(4):
        colour = rgb(194, 182, 138) * (g * tints[j, i])[..., None]
        colour *= np.where(lit, 1.05, np.where(dim, 0.94, 1.0))[..., None]
        colour = np.where((joint < 0.55)[..., None], rgb(144, 128, 88),
                          colour)
        if variant == 1:  # a cracked slab
            path = 10.0 + 0.6 * (u - 30.0) + 0.6 * np.sin(u * 1.3)
            on = (np.abs(v - path) < 0.4) & (u > 24.0) & (u < 36.0)
            colour = np.where(on[..., None], colour * 0.82, colour)
        elif variant == 2:  # a stain
            d = np.hypot((u - 12.0) / 1.3, v - 29.0) + 0.6 * f.noise(12, 8)
            colour *= 1.0 - 0.09 * np.clip(4.5 - d, 0.0, 1.0)[..., None]
        elif variant == 3:  # litter
            for pu, pv in ((27.0, 28.0), (29.5, 30.0), (26.0, 32.0),
                           (13.0, 11.0)):
                on = np.hypot(u - pu, v - pv) < 0.6
                colour = np.where(on[..., None], rgb(140, 124, 84), colour)
        strip.append(finish(np.clip(colour, 0.0, 1.0)))
    # Sharpening wraps inside each piece; make the outer texels the same.
    for piece in strip[1:]:
        piece[:2], piece[-2:] = strip[0][:2], strip[0][-2:]
        piece[:, :2], piece[:, -2:] = strip[0][:, :2], strip[0][:, -2:]
    return np.concatenate(strip, 1)


def detail(scans):
    f = Field(256, 160.0, scans)
    a = 0.6 * f.noise(90, 40, 0.3) + 0.4 * f.grain("concrete_floor_worn_001")
    a = a.reshape(256, SUPER, 256, SUPER).mean((1, 3))
    a = (a - a.mean()) / a.std()
    return np.clip(np.rint(128.0 + 11.0 * a), 0, 255).astype(np.uint8)


def main(scans, out):
    os.makedirs(out, exist_ok=True)

    def save(name, array):
        Image.fromarray(array).save(os.path.join(out, name + ".png"))
        print(name, array.shape)

    for paint in GROUNDS:
        f = Field(256, 160.0, scans)
        colour, height = paint(f)
        save(paint.__name__, finish(light(f, colour, height)))
    save("asphalt_wang", wang(scans))
    save("paving", paving(scans))
    save("detail", detail(scans))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else
         os.path.join(os.path.dirname(HERE), "assets", "ground"))
