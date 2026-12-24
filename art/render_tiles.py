"""Generates the game's tile atlas and sprites in a 1990s style.

Writes art/tiles/*.png, packs them into assets/tiles.png, and paints
assets/sprites/{cone,boulder,heavy_crate}.png.

One tile is one map cell, 40 world px (PC_TILE_SIZE), saved as 64 * 64 px.
The designs are original. Grain comes from Poly Haven scans, licence CC0 1.0
(https://polyhaven.com/a/<id>), downloaded at 1k outside the repository:

    python3 -I art/render_tiles.py CACHE_DIR

Rendering needs Blender 5.x (Cycles) and only touches a scene of its own,
"pc_tiles". It never saves the .blend. From Blender's Python:

    g = {"__file__": "<repo>/art/render_tiles.py", "CACHE": "CACHE_DIR"}
    exec(open(g["__file__"]).read(), g)
    g["tile"]("curb_n")          # or g["render"](g["NAMES"])
    g["atlas"]()
    g["sprite"]("cone")          # or "boulder", "heavy_crate"

The atlas has 8 columns of 68 * 68 cells, row by row in the order of NAMES:
the 64 * 64 tile at (2, 2), its border pixels repeated 2 px outwards. Unused
cells are transparent.

Names. "North" is the top of the PNG. A suffix names the side or corner where
the road is (road_edge: where the line is; grass_dirt: where the dirt is).

    asphalt_0..3, road_edge_{n,e,s,w}, road_lane_{h,v}
    sidewalk
    curb_{n,e,s,w}               straight
    curb_outer_{ne,nw,se,sw}     the sidewalk turns around its own corner
    curb_inner_{ne,nw,se,sw}     the road's corner reaches into the sidewalk
    grass_0..3, grass_dirt_{n,e,s,w}
    {dirt,gravel,sand,mud,water,ice}_{0,1}

The variants of a ground share their borders and join in any order.
The light comes from the north-west in every tile, so never rotate a PNG.
From the sidewalk side a curb tile has: slabs 0-20, curb 20-24, gutter 24-26,
asphalt 26-40, in world px.
"""

import importlib.util
import math
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)

_spec = importlib.util.spec_from_file_location(
    "pc_render_textures", os.path.join(HERE, "render_textures.py"))
rt = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(rt)

CACHE = globals().get("CACHE", "/tmp/pc_tiles_cache")
OUT = globals().get("OUT", os.path.join(HERE, "tiles"))
ATLAS = globals().get("ATLAS", os.path.join(ROOT, "assets", "tiles.png"))
SPRITE_OUT = globals().get("SPRITE_OUT",
                           os.path.join(ROOT, "assets", "sprites"))
rt.CACHE = CACHE
rt.SCENE = "pc_tiles"

ASSETS = {
    "clean_asphalt": ("Diffuse",),
    "concrete_floor_worn_001": ("Diffuse",),
    "leafy_grass": ("Diffuse",),
    "brown_mud_dry": ("Diffuse",),
}

try:
    import bpy
    import numpy as np
except ImportError:
    bpy = None

SIDE = 40.0         # world px of a tile
FINE = 8            # grid points per world px
GRID = 320          # grid points per tile
MARGIN = 8.0        # world px of neighbours built around the tile
VIEW = 50.0         # world px the camera frames; the middle 40 are kept

LETTERS = {"n": (0, 1), "s": (0, -1), "e": (1, 0), "w": (-1, 0)}
NAMES = (["asphalt_%d" % i for i in range(4)] +
         ["road_edge_" + d for d in "nesw"] + ["road_lane_h", "road_lane_v",
                                               "sidewalk"] +
         ["curb_" + d for d in "nesw"] +
         ["curb_outer_" + d for d in ("ne", "nw", "se", "sw")] +
         ["curb_inner_" + d for d in ("ne", "nw", "se", "sw")] +
         ["grass_%d" % i for i in range(4)] +
         ["grass_dirt_" + d for d in "nesw"] +
         ["%s_%d" % (kind, i) for kind in
          ("dirt", "gravel", "sand", "mud", "water", "ice")
          for i in range(2)])


def rgb(r, g, b):
    return np.array([r, g, b], np.float32) / 255.0


# ---------------------------------------------------- periodic materials

def noise(seed, cycles, beta=1.4):
    """Noise of zero mean and unit deviation that repeats once per tile."""
    rng = np.random.default_rng(seed)
    fy = np.fft.fftfreq(GRID)[:, None] * GRID
    fx = np.fft.rfftfreq(GRID)[None, :] * GRID
    f = np.sqrt(fx * fx + fy * fy)
    f[0, 0] = 1.0
    amp = f ** -beta * np.exp(-(cycles / f) ** 4) * np.exp(-(f / 60.0) ** 2)
    amp[0, 0] = 0.0
    n = np.fft.irfft2(amp * np.exp(2j * np.pi * rng.random(f.shape)),
                      s=(GRID, GRID))
    return ((n - n.mean()) / n.std()).astype(np.float32)


def grain(asset):
    """A scan's fine detail: zero mean, unit deviation, one tile wide."""
    a = rt.luma(rt.load(asset, "Diffuse", GRID))
    a = a - rt.smooth(a, 14.0)
    return (a / a.std()).astype(np.float32)


_materials = {}


def materials():
    """Each material's colour over one tile, on the GRID * GRID lattice."""
    if _materials:
        return _materials
    g = np.clip(grain("clean_asphalt"), -1.8, 2.2)
    speck = noise(3, 45, 0.3)
    road = rgb(82, 82, 118) * (1.0 + 0.22 * g + 0.05 * noise(1, 6))[..., None]
    road += np.where(speck > 1.7, 0.16, 0.0)[..., None]
    road -= np.where(speck < -1.8, 0.11, 0.0)[..., None]
    g = grain("concrete_floor_worn_001")
    slab = 1.0 + 0.09 * g + 0.05 * noise(5, 8) + 0.04 * noise(6, 30, 0.6)
    g = grain("brown_mud_dry")
    dirt = rgb(128, 82, 40) * (1.0 + 0.20 * g + 0.10 * noise(7, 10))[..., None]
    pebble = noise(8, 22, 0.4)
    dirt = np.where((pebble > 1.9)[..., None], rgb(182, 140, 88), dirt)
    dirt = np.where((pebble < -2.0)[..., None], rgb(68, 42, 22), dirt)
    g = grain("leafy_grass")
    soil = rgb(36, 66, 12) * (1.0 + 0.35 * g)[..., None]
    _materials.update(road=road, slab=slab.astype(np.float32), dirt=dirt,
                      soil=soil.astype(np.float32),
                      wobble=noise(9, 3, 1.8), speck=speck)
    return _materials


# ------------------------------------------- other grounds, two variants

def interior(x, y):
    """1 well inside the tile, 0 within 5 px of a border."""
    d = np.minimum(np.minimum(x, SIDE - x), np.minimum(y, SIDE - y))
    return np.clip((d - 5.0) / 3.0, 0.0, 1.0)


def scatter(seed, count, low=0.0, high=SIDE):
    rnd = random.Random(seed)
    return [(rnd.uniform(low, high), rnd.uniform(low, high), rnd.random(),
             rnd.uniform(0, math.pi), rnd.random()) for _ in range(count)]


def stones(x, y, colour, height, items, size, tones, rise):
    """Rounded stones, wrapped around the tile; each with a dark foot."""
    for px, py, r, angle, tone in items:
        a = size[0] + (size[1] - size[0]) * r
        dx = (x - px + SIDE / 2) % SIDE - SIDE / 2
        dy = (y - py + SIDE / 2) % SIDE - SIDE / 2
        c, s = math.cos(angle), math.sin(angle)
        d = np.hypot((c * dx + s * dy) / a, (c * dy - s * dx) / (a * 0.72))
        foot = (d < 1.3) & (height <= 0.01)
        colour[foot] *= 0.62
        top = rise * a * np.sqrt(np.maximum(1.0 - d * d, 0.0))
        on = (d < 1.0) & (top > height)
        colour[on] = rgb(*tones[int(tone * len(tones))])
        height[on] = top[on]


def terrain(name, x, y, col, row):
    """Gravel, sand, mud, water, ice and the second dirt."""
    m = materials()
    kind, variant = name.rsplit("_", 1)
    variant = int(variant)
    g = m["speck"][row, col]
    wob = m["wobble"][row, col]
    fine = m["road"][row, col].mean(-1) / m["road"].mean() - 1.0
    height = np.zeros_like(x)
    inside_ = interior(x, y)
    if kind == "dirt":
        colour = m["dirt"][row, col].copy()
        if variant:
            stones(x, y, colour, height, scatter(61, 9, 9.0, 31.0),
                   (1.0, 2.3), ((166, 132, 90), (120, 92, 62)), 0.6)
    elif kind == "gravel":
        colour = rgb(92, 78, 62) * (1.0 + 0.6 * fine)[..., None]
        tones = ((176, 170, 156), (138, 132, 122), (198, 186, 160),
                 (112, 104, 98), (160, 136, 108))
        ring = [s for s in scatter(31, 330) if near_border(s[0], s[1])]
        middle = scatter(32 + variant, 85, 8.0, 32.0)
        stones(x, y, colour, height, ring + middle, (1.3, 2.7), tones, 0.7)
        colour *= (1.0 + 0.35 * fine)[..., None]
    elif kind == "sand":
        wave = np.sin(2 * math.pi * (x + 4 * y) / SIDE + 0.9 * wob)
        ridge = np.clip(wave, 0.0, 1.0) ** 2
        colour = rgb(226, 178, 86) * (1.0 + 0.55 * fine + 0.13 * ridge -
                                      0.07 * np.clip(-wave, 0, 1))[..., None]
        height = 0.9 * ridge
        items = scatter(41, 5, 10, 30) if variant == 0 else \
            scatter(42, 3, 12, 28)
        stones(x, y, colour, height, items, (0.9, 1.8),
               ((240, 228, 190), (164, 116, 62)), 0.8)
    elif kind == "mud":
        colour = rgb(88, 52, 30) * (1.0 + 0.8 * fine + 0.12 * wob)[..., None]
        height = 0.45 * wob + 0.5 * fine
        rnd = random.Random(51 + variant)
        for _ in range(3 if variant else 1):
            px, py = rnd.uniform(11, 29), rnd.uniform(11, 29)
            d = np.hypot((x - px) / 1.5, y - py) + 1.3 * wob
            r = rnd.uniform(3.0, 5.0) if variant else 2.6
            rim = (d < r + 1.0) & (inside_ > 0)
            colour[rim] = colour[rim] * 0.55
            pool = (d < r) & (inside_ > 0)
            colour[pool] = rgb(62, 44, 34)
            height[pool] = -0.5
            shine = pool & (np.abs(d - 0.55 * r) < 0.55) & (y > py) & (x < px)
            colour[shine] = rgb(178, 164, 150)
    elif kind == "water":
        flow = 2 * math.pi / SIDE
        swell = np.sin(flow * (2 * x + 3 * y) + 1.4 * wob) + \
            np.sin(flow * (-3 * x + 2 * y) + 1.1 * wob)
        colour = rgb(24, 104, 176) * (1.0 + 0.13 * swell +
                                      0.3 * fine)[..., None]
        crest = (swell > 1.25) & (g > 0.2)
        colour[crest] = rgb(108, 196, 232)
        for px, py, r, _, _ in scatter(71 + variant, 6, 8, 32):
            streak = (np.abs(y - py - 0.7 * np.sin((x - px) * 0.8)) < 0.55) & \
                (np.abs(x - px) < 1.8 + 2.0 * r)
            colour[streak] = rgb(190, 236, 250)
    else:  # ice
        sheen = np.sin(2 * math.pi * (x - y) * 2 / SIDE + 1.2 * wob)
        colour = rgb(166, 212, 236) * (1.0 + 0.07 * sheen +
                                       0.28 * fine)[..., None]
        colour[sheen > 0.82] = rgb(212, 242, 250)
        rnd = random.Random(81 + variant)
        for _ in range(2):
            px, py = rnd.uniform(10, 18), rnd.uniform(12, 28)
            slope = rnd.uniform(-0.6, 0.6)
            path = py + slope * (x - px) + 1.4 * np.sin(x * 0.55) + 0.8 * wob
            span = (x > px) & (x < px + rnd.uniform(10, 17)) & (inside_ > 0)
            colour[span & (np.abs(y - path + 0.9) < 0.6)] = rgb(96, 152, 190)
            colour[span & (np.abs(y - path) < 0.55)] = rgb(246, 252, 255)
    return np.clip(colour, 0, 1).astype(np.float32), height.astype(np.float32)


# ---------------------------------------------------------- ground field

def inside(v, sign):
    """Distance of v from the tile's side opposite to `sign` (1 or -1)."""
    return v if sign > 0 else SIDE - v


def curb_distance(name, x, y):
    """World px past the sidewalk edge of the curb; negative on the slabs."""
    parts = name.split("_")
    if name.startswith("curb_outer"):
        sy, sx = LETTERS[parts[2][0]][1], LETTERS[parts[2][1]][0]
        return np.hypot(np.maximum(inside(x, sx), 0.0),
                        np.maximum(inside(y, sy), 0.0)) - 20.0
    if name.startswith("curb_inner"):
        sy, sx = LETTERS[parts[2][0]][1], LETTERS[parts[2][1]][0]
        return 20.0 - np.hypot(np.maximum(inside(x, -sx), 0.0),
                               np.maximum(inside(y, -sy), 0.0))
    dx, dy = LETTERS[parts[1]]
    return (inside(x, dx) if dx else inside(y, dy)) - 20.0


def ramp(d, width):
    """0 at d <= 0 rising to 1 at d >= width, with a rounded shoulder."""
    t = np.clip(d / width, 0.0, 1.0)
    return 1.0 - (1.0 - t) ** 2


def slabs(x, y, col, row):
    """The paving: 10 px slabs, joints on the world grid."""
    m = materials()
    jx = np.abs((x + 5.0) % 10.0 - 5.0)
    jy = np.abs((y + 5.0) % 10.0 - 5.0)
    joint = np.minimum(jx, jy)
    i = ((x % SIDE) // 10).astype(int)
    j = ((y % SIDE) // 10).astype(int)
    rnd = random.Random(21)
    tint = np.array([[rnd.choice((0.90, 0.95, 1.0, 1.0, 1.05))
                      for _ in range(4)] for _ in range(4)], np.float32)
    colour = rgb(212, 198, 142) * (m["slab"][row, col] * tint[j, i])[..., None]
    # Lit bevel on the north and west, shaded on the south and east.
    local_x, local_y = x % 10.0, y % 10.0
    lit = ((local_x < 1.5) & (local_x >= 0.6)) | ((local_y > 8.5) &
                                                  (local_y <= 9.4))
    dim = ((local_x > 8.5) & (local_x <= 9.4)) | ((local_y < 1.5) &
                                                  (local_y >= 0.6))
    colour = colour * np.where(lit, 1.13, np.where(dim, 0.85, 1.0))[..., None]
    dark = joint < 0.6
    colour = np.where(dark[..., None], rgb(96, 82, 48), colour)
    height = 1.0 + 0.45 * ramp(joint - 0.45, 0.8)
    return colour.astype(np.float32), height.astype(np.float32)


def line(colour, mask, paint, row, col):
    """Worn paint: the asphalt shows through where the speckle is high."""
    worn = mask & (materials()["speck"][row, col] < 1.25)
    return np.where(worn[..., None], paint, colour)


def stain(name, x, y, colour):
    """One motif inside each asphalt variant, clear of the borders."""
    wobble = materials()["wobble"]
    row = np.rint((y % SIDE) * FINE).astype(int) % GRID
    col = np.rint((x % SIDE) * FINE).astype(int) % GRID
    if name == "asphalt_1":  # oil
        d = np.hypot((x - 17) / 1.3, y - 22) + 1.2 * wobble[row, col]
        colour *= 1.0 - 0.22 * np.clip((7.0 - d) / 2.0, 0.0, 1.0)[..., None]
    elif name == "asphalt_2":  # crack
        path = 9.0 + 0.55 * x + 1.0 * wobble[row, col] + 0.9 * np.sin(x * 0.7)
        on = (np.abs(y - path) < 0.8) & (x > 8) & (x < 31)
        colour = np.where(on[..., None], colour * 0.5, colour)
        edge = (np.abs(y - path + 1.0) < 0.45) & (x > 8) & (x < 31)
        colour = np.where(edge[..., None], colour * 1.18, colour)
    elif name == "asphalt_3":  # repair patch
        box = np.maximum(np.abs(x - 23) - 8.0, np.abs(y - 17) - 6.0)
        colour = np.where((box < 0)[..., None], colour * 0.89, colour)
        colour = np.where(((box >= 0) & (box < 0.8))[..., None],
                          colour * 0.72, colour)
    return colour


def ground(name, x, y):
    """Colour and height of every ground point of the tile."""
    m = materials()
    col = np.rint((x % SIDE) * FINE).astype(int) % GRID
    row = np.rint((y % SIDE) * FINE).astype(int) % GRID
    road = m["road"][row, col].copy()
    height = np.zeros_like(x)

    if name.split("_")[0] in ("dirt", "gravel", "sand", "mud", "water",
                              "ice"):
        return terrain(name, x, y, col, row)
    if name.startswith("asphalt"):
        return stain(name, x, y, road), height
    if name.startswith("road_edge"):
        dx, dy = LETTERS[name[-1]]
        d = inside(x, -dx) if dx else inside(y, -dy)  # from the named side
        return line(road, (d >= 4.0) & (d < 6.8), rgb(246, 190, 40), row,
                    col), height
    if name.startswith("road_lane"):
        along, across = (x, y) if name.endswith("h") else (y, x)
        mask = (np.abs(across - 20.0) < 1.4) & (np.abs(along % SIDE - 20.0) <
                                                10.0)
        return line(road, mask, rgb(228, 230, 238), row, col), height
    if name.startswith("grass"):
        height = 0.25 * m["wobble"][row, col] * 0.3
        colour = m["soil"][row, col].copy()
        if name.startswith("grass_dirt"):
            colour = np.where(dirt_mask(name, x, y)[..., None],
                              m["dirt"][row, col], colour)
        return colour, height

    paving, top = slabs(x, y, col, row)
    if name == "sidewalk":
        return paving, top
    s = curb_distance(name, x, y)
    # Curb stones, jointed every 10 px along the curb.
    parts = name.split("_")
    if len(parts) == 3:
        sy, sx = LETTERS[parts[2][0]][1], LETTERS[parts[2][1]][0]
        flip = 1 if parts[1] == "outer" else -1
        angle = np.arctan2(inside(y, sy * flip), inside(x, sx * flip))
        along = np.clip(angle / (math.pi / 2.0), 0.0, 1.0) * 3.0
        joint = np.abs((along + 0.5) % 1.0 - 0.5) * 11.0
    else:
        along = x if LETTERS[parts[1]][1] else y
        joint = np.abs((along + 5.0) % 10.0 - 5.0)
    stone = rgb(232, 226, 204) * m["slab"][row, col][..., None]
    stone = np.where((joint < 0.55)[..., None], rgb(112, 102, 78), stone)
    stone_top = 1.45 + 0.9 * np.minimum(ramp(s, 0.9), ramp(4.0 - s, 1.2))
    stone_top -= np.where(joint < 0.55, 0.3, 0.0)

    colour = np.where((s >= 0.0)[..., None], stone, paving)
    colour = np.where(((s >= -0.6) & (s < 0.0))[..., None],
                      rgb(96, 82, 48), colour)
    colour = np.where((s >= 4.0)[..., None], road * 0.45, colour)
    colour = np.where((s >= 6.0)[..., None], road, colour)
    height = np.where(s < 0.0, top, np.where(s < 4.0, stone_top, 0.0))
    height = np.where((s >= 4.0) & (s < 6.0), -0.25, height)
    return colour.astype(np.float32), height.astype(np.float32)


def dirt_mask(name, x, y):
    """A ragged strip of dirt along the named side."""
    dx, dy = LETTERS[name[-1]]
    d = inside(x, -dx) if dx else inside(y, -dy)
    along = y if dx else x
    a = along * 2.0 * math.pi / SIDE
    edge = (15.0 + 2.2 * np.sin(2 * a + 1.0) + 1.3 * np.sin(5 * a) +
            0.9 * np.sin(11 * a + 2.0))
    return d < edge


# -------------------------------------------------------------- leaves

GREENS = ((52, 108, 14), (86, 146, 20), (122, 176, 28), (170, 200, 40),
          (70, 128, 16))


def leaf_set(seed, count, keep):
    """Random leaves whose centres pass `keep`."""
    rnd = random.Random(seed)
    out = []
    while len(out) < count:
        x, y = rnd.uniform(0, SIDE), rnd.uniform(0, SIDE)
        if keep(x, y):
            out.append((x, y, rnd.uniform(0, 2 * math.pi),
                        rnd.uniform(4.2, 6.2), rnd.uniform(0.3, 2.2),
                        rnd.uniform(-0.45, 0.45),
                        rnd.choices(range(len(GREENS)), (3, 4, 3, 1, 3))[0]))
    return out


def near_border(x, y):
    return min(x, y, SIDE - x, SIDE - y) < 6.5


def leaves(name):
    """The border ring is the same in every grass tile; the middle is not."""
    variant = int(name[-1]) if name.startswith("grass_") and \
        name[-1].isdigit() else 0
    ring = leaf_set(100, 215, near_border)
    middle = leaf_set(200 + variant, 215, lambda x, y: min(
        x, y, SIDE - x, SIDE - y) >= 7.0)
    every = [(x + i * SIDE, y + j * SIDE) + tuple(rest)
             for x, y, *rest in ring + middle
             for i in (-1, 0, 1) for j in (-1, 0, 1)]
    if name.startswith("grass_dirt"):
        xs = np.array([leaf[0] for leaf in every])
        ys = np.array([leaf[1] for leaf in every])
        # A leaf stays if it is on the grass side of the ragged line.
        dirt = dirt_mask(name, xs, ys)
        every = [leaf for leaf, gone in zip(every, dirt) if not gone]
    return [leaf for leaf in every
            if -MARGIN < leaf[0] < SIDE + MARGIN and
            -MARGIN < leaf[1] < SIDE + MARGIN]


def leaf_mesh(name):
    """Folded, pointed leaves: two halves that catch the light differently."""
    shape = [(-0.5, 0.0), (-0.22, 0.29), (0.14, 0.27), (0.5, 0.0),
             (0.14, -0.27), (-0.22, -0.29)]
    verts, faces, colours = [], [], []
    for x, y, angle, length, z, tilt, green in leaves(name):
        c, s = math.cos(angle), math.sin(angle)
        base = len(verts)
        for u, v in shape:
            u, v = u * length, v * length
            verts.append((x + c * u - s * v, y + s * u + c * v,
                          z + tilt * u * 0.5 + abs(v) * 0.45))
        verts.append((x, y, z + 0.05))  # midrib
        for a, b in ((0, 1), (1, 2), (2, 3), (3, 4), (4, 5), (5, 0)):
            faces.append((base + 6, base + b, base + a))
        tone = rgb(*GREENS[green])
        colours += [tone * (1.0 if v >= 0 else 0.78) for _, v in shape]
        colours.append(tone * 1.25)
    return verts, faces, np.array(colours, np.float32)


# ------------------------------------------------------------- sprites
# Painted, not rendered: flat bold shapes, chunky grain and a dark outline.
# The light is symmetric about the centre (the cone has a touch from the
# north-west), since these bodies turn. The collider spans 15/16 of the canvas.

def canvas_axes(n):
    """Coordinates of an n * n painting; the collider is -1..1. y is up."""
    a = ((np.arange(n) + 0.5) / n * 2.0 - 1.0) * 16.0 / 15.0
    return np.meshgrid(a, a)


def put(colour, mask, tone):
    colour[mask] = rgb(*tone)


def paint_cone(x, y):
    colour = np.zeros(x.shape + (3,), np.float32)
    square = np.maximum(np.abs(x), np.abs(y))
    alpha = (square <= 1.0) & (np.abs(x) + np.abs(y) <= 1.72)
    put(colour, alpha, (58, 46, 52))  # rubber base
    put(colour, alpha & (square < 0.86), (92, 74, 78))
    r = np.hypot(x, y)
    put(colour, r < 0.90, (96, 26, 8))
    # A drop shadow to the south-east and rings that climb to the north-west:
    # the eccentric circles make the height readable.
    shadow = (np.hypot(x - 0.14, y + 0.14) < 0.84) & alpha & (r >= 0.82)
    colour[shadow] *= 0.45
    apex = 0.24
    top = r < 0.82
    for radius, tone in ((0.82, (232, 76, 8)), (0.60, (252, 250, 242)),
                         (0.40, (250, 104, 8)), (0.15, (255, 170, 40))):
        rise = apex * (0.82 - radius) / 0.82
        top = np.hypot(x + rise, y - rise) < radius
        put(colour, top, tone)
        # The slope facing the light, north-west, is brighter.
        lit = np.cos(np.arctan2(y - rise, x + rise) - 0.75 * math.pi)
        colour[top] *= (0.88 + 0.30 * lit[top])[..., None]
    colour[np.hypot(x + apex * 0.9, y - apex * 0.9) < 0.07] = rgb(84, 28, 8)
    return np.clip(colour, 0.0, 1.0), alpha


def paint_heavy_crate(x, y):
    colour = np.zeros(x.shape + (3,), np.float32)
    square = np.maximum(np.abs(x), np.abs(y))
    alpha = square <= 1.0
    put(colour, alpha, (112, 140, 206))     # frame
    put(colour, square < 0.94, (86, 108, 178))
    put(colour, square < 0.76, (24, 28, 62))  # the frame's inner shadow
    put(colour, square < 0.71, (48, 56, 128))  # panel
    a, b = np.abs(x - y) / math.sqrt(2), np.abs(x + y) / math.sqrt(2)
    brace = np.minimum(a, b)
    inner = square < 0.76
    put(colour, inner & (brace < 0.17), (22, 26, 58))
    put(colour, inner & (brace < 0.13), (92, 116, 190))
    put(colour, inner & (brace < 0.04), (128, 156, 220))
    diamond = np.abs(x) + np.abs(y)
    put(colour, diamond < 0.40, (22, 26, 58))
    put(colour, diamond < 0.34, (240, 184, 40))
    put(colour, diamond < 0.16, (188, 128, 20))
    corner = (np.abs(x) + np.abs(y) > 1.52) & alpha
    put(colour, (np.abs(x) + np.abs(y) > 1.46) & alpha, (22, 26, 58))
    put(colour, corner, (240, 184, 40))
    spots = [(i * 0.85, j * 0.85) for i in (-1, 1) for j in (-1, 1)]
    spots += [(i * 0.85, j * 0.32) for i in (-1, 1) for j in (-1, 1)]
    spots += [(i * 0.32, j * 0.85) for i in (-1, 1) for j in (-1, 1)]
    for px, py in spots:
        d = np.hypot(x - px, y - py)
        put(colour, d < 0.085, (24, 28, 62))
        put(colour, d < 0.06, (206, 220, 250))
    return colour, alpha


def paint_boulder(x, y):
    points = [(10, 0), (24, 0), (34, 10), (34, 24), (24, 34), (10, 34),
              (0, 24), (0, 10)]
    outline = [((px - 17) / 17.0, (py - 17) / 17.0) for px, py in points]
    edge = np.full(x.shape, 9.0)
    for i in range(8):
        ax, ay = outline[i]
        bx, by = outline[(i + 1) % 8]
        length = math.hypot(bx - ax, by - ay)
        edge = np.minimum(edge, ((bx - ax) * (y - ay) - (by - ay) * (x - ax)) /
                          length)
    alpha = edge >= 0.0
    # Broken faces: each Voronoi cell a tilted plane, seams between them.
    seeds = [(0.0, 0.05)] + [
        (0.66 * math.cos(a), 0.66 * math.sin(a))
        for a in (0.35, 1.45, 2.4, 3.5, 4.5, 5.55)]
    warp = 0.05 * np.sin(9 * y + 2 * x), 0.05 * np.sin(8 * x - 3 * y)
    d = np.stack([np.hypot(x + warp[0] - sx, y + warp[1] - sy)
                  for sx, sy in seeds])
    order = np.argsort(d, axis=0)
    first = order[0]
    gap = np.take_along_axis(d, order[1:2], 0)[0] - d.min(0)
    base = [(168, 160, 156), (146, 140, 142), (182, 172, 164),
            (132, 128, 134), (158, 150, 148), (176, 166, 158),
            (140, 134, 136)]
    colour = np.array([rgb(*t) for t in base], np.float32)[first]
    for i, (sx, sy) in enumerate(seeds[1:], 1):
        # Faces turned to the outside fall off towards the rim.
        out = ((x - sx) * sx + (y - sy) * sy) / math.hypot(sx, sy)
        colour[first == i] *= (1.0 - 0.45 * np.clip(out[first == i], -0.2,
                                                    0.5))[..., None]
    colour[gap < 0.075] *= 0.55
    colour[(gap >= 0.075) & (gap < 0.14)] *= 1.18
    # Domed: bright on top, falling off to the rim, lit a little from NW.
    r = np.hypot(x, y)
    dome = 1.28 - 0.62 * np.clip(r, 0.0, 1.05) ** 2 + 0.16 * (y - x)
    colour *= dome[..., None]
    colour[edge < 0.11] *= 0.78
    return colour, alpha


SPRITES = {"cone": (paint_cone, 64, 64), "boulder": (paint_boulder, 128, 256),
           "heavy_crate": (paint_heavy_crate, 128, 256)}


def sprite(name):
    """Paints at 4x, filters down, adds grain and outline, then enlarges."""
    draw, size, canvas = SPRITES[name]
    n = size * 4
    x, y = canvas_axes(n)
    colour, alpha = draw(x, y)
    a = alpha.astype(np.float32)
    colour = colour * a[..., None]
    a = a.reshape(size, 4, size, 4).mean((1, 3))
    colour = colour.reshape(size, 4, size, 4, 3).mean((1, 3))
    colour /= np.maximum(a, 1e-3)[..., None]
    rnd = np.random.default_rng(7)
    grain_ = rnd.standard_normal((size, size)).astype(np.float32)
    colour *= (1.0 + (0.035 if name == "cone" else 0.085) * grain_)[..., None]
    # A dark outline inside the silhouette, about one world px.
    solid = a > 0.5
    core = solid.copy()
    for _ in range({"cone": 4, "boulder": 3, "heavy_crate": 2}[name]):
        core &= (np.roll(core, 1, 0) & np.roll(core, -1, 0) &
                 np.roll(core, 1, 1) & np.roll(core, -1, 1))
    colour[~core] *= 0.42
    colour = np.clip(colour, 0.0, 1.0)
    k = canvas // size
    out = np.dstack((colour, a)).repeat(k, 0).repeat(k, 1)
    path = os.path.join(SPRITE_OUT, name + ".png")
    save(path, out)
    rt.bleed(path)  # no dark fringe under the transparent pixels


# -------------------------------------------------------------- atlas

CELL, PAD, COLUMNS = 68, 2, 8


def atlas():
    """Packs OUT/*.png into ATLAS in the order of NAMES, row by row."""
    rows = (len(NAMES) + COLUMNS - 1) // COLUMNS
    # Blender's rows run bottom up, so the first row of tiles goes last.
    sheet = np.zeros((rows * CELL, COLUMNS * CELL, 4), np.float32)
    for index, name in enumerate(NAMES):
        img = bpy.data.images.load(os.path.join(OUT, name + ".png"),
                                   check_existing=False)
        pixels = np.empty(64 * 64 * 4, np.float32)
        img.pixels.foreach_get(pixels)
        bpy.data.images.remove(img)
        cell = np.pad(pixels.reshape(64, 64, 4), ((PAD, PAD), (PAD, PAD),
                                                  (0, 0)), mode="edge")
        row, column = divmod(index, COLUMNS)
        top = (rows - 1 - row) * CELL
        sheet[top:top + CELL, column * CELL:(column + 1) * CELL] = cell
    save(ATLAS, sheet)


# -------------------------------------------------------------- Blender

def paint(scene, name, verts, faces, colours, mat):
    mesh = bpy.data.meshes.new("pc_" + name)
    mesh.from_pydata(verts, [], faces)
    srgb = np.clip(colours, 0.0, 1.0)
    linear = np.where(srgb <= 0.04045, srgb / 12.92,
                      ((srgb + 0.055) / 1.055) ** 2.4)
    rgba = np.ones((len(verts), 4), np.float32)
    rgba[:, :3] = linear
    attribute = mesh.color_attributes.new("Col", "FLOAT_COLOR", "POINT")
    attribute.data.foreach_set("color", rgba.ravel().astype(np.float32))
    mesh.materials.append(mat)
    rt.add(scene, name, mesh)


def build(scene, name):
    mat, bsdf = rt.material("tile", roughness=0.9, specular=0.1)
    attribute = mat.node_tree.nodes.new("ShaderNodeAttribute")
    attribute.attribute_name = "Col"
    mat.node_tree.links.new(attribute.outputs["Color"],
                            bsdf.inputs["Base Color"])
    n = int((SIDE + 2 * MARGIN) * FINE) + 1
    axis = np.arange(n, dtype=np.float32) / FINE - MARGIN
    x, y = np.meshgrid(axis, axis)
    colour, height = ground(name, x, y)
    verts = np.dstack((x, y, height)).reshape(-1, 3).tolist()
    index = np.arange(n * n).reshape(n, n)
    faces = np.dstack((index[:-1, :-1], index[:-1, 1:], index[1:, 1:],
                       index[1:, :-1])).reshape(-1, 4).tolist()
    paint(scene, "ground", verts, faces, colour.reshape(-1, 3), mat)
    if name.startswith("grass"):
        verts, faces, colours = leaf_mesh(name)
        paint(scene, "leaves", verts, faces, colours, mat)


def save(path, image):
    """Saves a bottom-row-first (Blender order) RGB or RGBA array as a PNG."""
    h, w, channels = image.shape
    out = bpy.data.images.new("pc_out", w, h, alpha=channels == 4)
    rgba = np.ones((h, w, 4), np.float32)
    rgba[..., :channels] = image
    out.pixels.foreach_set(rgba.ravel())
    out.filepath_raw = path
    out.file_format = "PNG"
    out.save()
    bpy.data.images.remove(out)


def tile(name):
    scene = rt.fresh_scene(320, 24)
    scene.cycles.seed = 0
    scene.cycles.use_denoising = False
    scene.cycles.filter_width = 1.0
    rt.camera_and_light(scene, VIEW, 40.0, 4.0, 0.5)
    for ob in scene.collection.objects:
        if ob.type == "CAMERA":
            ob.location = (SIDE / 2, SIDE / 2, 100.0)
    build(scene, name)
    scene.render.film_transparent = False
    scene.render.image_settings.color_mode = "RGB"
    raw = os.path.join(CACHE, "render_tmp.png")
    scene.render.filepath = raw
    bpy.ops.render.render(scene=rt.SCENE, write_still=True)
    img = bpy.data.images.load(raw, check_existing=False)
    pixels = np.empty(320 * 320 * 4, np.float32)
    img.pixels.foreach_get(pixels)
    bpy.data.images.remove(img)
    a = pixels.reshape(320, 320, 4)[..., :3]
    # Area filter to 80 px, then sharpen and grade, then drop the margin so
    # that no filter ever sees a tile's edge.
    a = a.reshape(80, 4, 80, 4, 3).mean((1, 3))
    blur = sum(np.roll(a, (i, j), (0, 1)) * (2 - abs(i)) * (2 - abs(j))
               for i in (-1, 0, 1) for j in (-1, 0, 1)) / 16.0
    a = a + 0.7 * (a - blur)
    a = np.clip((a - 0.45) * 1.08 + 0.45, 0.0, 1.0)
    os.makedirs(OUT, exist_ok=True)
    save(os.path.join(OUT, name + ".png"), a[8:72, 8:72])


def render(names):
    for name in names:
        tile(name)
        print(name)


def cleanup():
    """Removes our scene and datablocks from the .blend in memory."""
    scene = bpy.data.scenes.get(rt.SCENE)
    if scene:
        for ob in list(scene.collection.objects):
            bpy.data.objects.remove(ob, do_unlink=True)
        bpy.data.scenes.remove(scene)
    for blocks in (bpy.data.meshes, bpy.data.materials, bpy.data.images,
                   bpy.data.cameras, bpy.data.lights, bpy.data.worlds):
        for block in list(blocks):
            if block.name.startswith("pc_") and not block.users:
                blocks.remove(block)


if __name__ == "__main__":
    if bpy is None:
        rt.ASSETS = ASSETS
        rt.download(sys.argv[1])
    elif "--" in sys.argv:
        CACHE = rt.CACHE = sys.argv[sys.argv.index("--") + 1]
        render(NAMES)
        atlas()
        for name in SPRITES:
            sprite(name)
