"""Generates art/textures_photo/*.png, art/sprites_photo/*.png and the shipped
assets/sprites/crate.png. The photographic set; the game's tiles and other
sprites come from render_tiles.py.

Source maps are Poly Haven assets (https://polyhaven.com), licence CC0 1.0.
They are downloaded at 1k into a cache outside the repository:

    python3 -I art/render_textures.py CACHE_DIR

Rendering needs Blender 5.x (Cycles) and only touches a scene of its own,
"pc_textures". It never saves the .blend. From a Blender Python console:

    g = {"__file__": "<repo>/art/render_textures.py", "CACHE": "CACHE_DIR"}
    exec(open(g["__file__"]).read(), g)
    g["terrain"]("asphalt")   # or "dirt", ... (see TERRAINS)
    g["sprite"]("cone")       # or "crate", "heavy_crate", "boulder"

or, headless: blender -b -P art/render_textures.py -- CACHE_DIR

Scale: 9 world px = 1 m. A terrain tile is 640 px and covers 320 world px
(8 * PC_TILE_SIZE, 35.6 m), so 2 texels per world px. A sprite's collider spans
15/16 of its canvas, centred: draw the canvas 16/15 as wide as the collider.
"""

import hashlib
import json
import math
import os
import subprocess
import sys

# Asset id: maps used. Files come from https://api.polyhaven.com/files/<id>,
# pages are https://polyhaven.com/a/<id>. All CC0 1.0.
TERRAIN_MAPS = ("Diffuse", "nor_gl", "Rough", "AO")
ASSETS = {
    "aerial_asphalt_01": TERRAIN_MAPS,  # asphalt, 30 m
    "dirt_aerial_03": TERRAIN_MAPS,     # dirt, 25 m
    "defense_wall": TERRAIN_MAPS,       # gravel, 20 m
    "rocky_terrain_02": TERRAIN_MAPS,   # grass, 90 m
    "aerial_sand": TERRAIN_MAPS,        # sand, 15 m
    "coast_sand_05": TERRAIN_MAPS,      # mud, 25 m
    "coast_sand_02": TERRAIN_MAPS,      # bed under the water, 15 m
    "snow_field_aerial": TERRAIN_MAPS,  # ice, 80 m
    "rough_wood": TERRAIN_MAPS,         # crate
    "blue_metal_plate": TERRAIN_MAPS,   # heavy crate
    "rock_boulder_dry": TERRAIN_MAPS,   # boulder
}

WORK = 1024      # texels of one composed period
TILE = 640       # pixels of a rendered terrain tile
PERIOD = 32.0    # Blender units of one period
SCENE = "pc_textures"


def download(cache):
    """Fetches every map listed in ASSETS and checks its md5."""
    def curl(url, path):
        subprocess.run(["curl", "-sSfL", "-A", "pizza-tools", "-o", path, url],
                       check=True)

    os.makedirs(cache, exist_ok=True)
    for asset, maps in ASSETS.items():
        listing = os.path.join(cache, asset + ".json")
        curl("https://api.polyhaven.com/files/" + asset, listing)
        with open(listing) as handle:
            files = json.load(handle)
        for name in maps:
            entry = files[name]["1k"]["jpg"]
            path = os.path.join(cache, "%s_%s.jpg" % (asset, name))
            if not os.path.exists(path):
                curl(entry["url"], path)
            with open(path, "rb") as handle:
                if hashlib.md5(handle.read()).hexdigest() != entry["md5"]:
                    raise RuntimeError("bad md5: " + path)
            print(path)


try:
    import bpy
    import bmesh
    import numpy as np
    from mathutils import Vector
    from mathutils import noise as mnoise
except ImportError:
    bpy = None

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CACHE = globals().get("CACHE", "/tmp/pc_textures_cache")


# ---------------------------------------------------------------- arrays

def load(asset, name, size=None):
    """A map as an (h, w, 3) array, bottom row first, values as stored."""
    img = bpy.data.images.load(
        os.path.join(CACHE, "%s_%s.jpg" % (asset, name)), check_existing=False)
    img.colorspace_settings.name = "Non-Color"
    if size:
        img.scale(size, size)
    w, h = img.size
    a = np.empty(w * h * 4, np.float32)
    img.pixels.foreach_get(a)
    bpy.data.images.remove(img)
    return a.reshape(h, w, 4)[..., :3].copy()


def periodic(asset, name, repeats):
    """The scan repeated `repeats` times across one WORK * WORK period."""
    a = load(asset, name, WORK // repeats)
    return np.tile(a, (repeats, repeats, 1))


def scan(asset, repeats):
    return [periodic(asset, m, repeats) for m in TERRAIN_MAPS]


def smooth(a, sigma):
    """Periodic Gaussian blur, sigma in texels."""
    fy = np.fft.fftfreq(a.shape[0])[:, None]
    fx = np.fft.rfftfreq(a.shape[1])[None, :]
    g = np.exp(-2.0 * (np.pi * sigma) ** 2 * (fx * fx + fy * fy))
    if a.ndim == 3:
        g = g[..., None]
    return np.fft.irfft2(np.fft.rfft2(a, axes=(0, 1)) * g, s=a.shape[:2],
                         axes=(0, 1)).astype(np.float32)


def noise(seed, cycles, beta=1.6):
    """Seamless noise in 0..1; `cycles` is the lowest frequency per period."""
    rng = np.random.default_rng(seed)
    fy = np.fft.fftfreq(WORK)[:, None] * WORK
    fx = np.fft.rfftfreq(WORK)[None, :] * WORK
    f = np.sqrt(fx * fx + fy * fy)
    f[0, 0] = 1.0
    amp = f ** -beta * np.exp(-(cycles / f) ** 4) * np.exp(-(f / 260.0) ** 2)
    amp[0, 0] = 0.0
    spec = amp * np.exp(2j * np.pi * rng.random(f.shape))
    n = np.fft.irfft2(spec, s=(WORK, WORK))
    n = (n - n.mean()) / n.std()
    return np.clip(0.5 + n / 5.0, 0.0, 1.0).astype(np.float32)


def step(edge0, edge1, x):
    t = np.clip((x - edge0) / (edge1 - edge0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def luma(rgb):
    return rgb @ np.array([0.2126, 0.7152, 0.0722], np.float32)


def flatten(rgb, strength, sigma=70.0):
    """Evens out large blotches, the landmarks that show a repetition."""
    low = smooth(luma(rgb), sigma)
    return rgb * ((low.mean() / np.maximum(low, 1e-3)) ** strength)[..., None]


def flip(maps):
    """Mirrors all maps left to right, with the normal's x."""
    out = [m[:, ::-1].copy() for m in maps]
    out[1][..., 0] = 1.0 - out[1][..., 0]
    return out


def unrepeat(maps, seed, shift=(0.37, 0.61), mirror=True):
    """Blends in a moved copy of the scan through a seamless mask."""
    other = flip(maps) if mirror else maps
    d = (int(shift[0] * WORK), int(shift[1] * WORK))
    other = [np.roll(m, d, (0, 1)) for m in other]
    mask = step(0.40, 0.60, noise(seed, 3, 2.2))[..., None]
    return [a + (b - a) * mask for a, b in zip(maps, other)]


def grade(rgb, mean=None, contrast=1.0, saturation=1.0):
    """Sets the average colour and spreads the values around it."""
    avg = rgb.reshape(-1, 3).mean(0)
    grey = luma(rgb)[..., None]
    out = grey + (rgb - grey) * saturation
    out_avg = out.reshape(-1, 3).mean(0)
    target = np.array(mean, np.float32) / 255.0 if mean else avg
    return np.clip(target + (out - out_avg) * contrast, 0.0, 1.0)


def normal_from_height(height, strength):
    dx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * strength
    dy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * strength
    n = np.dstack((-dx, -dy, np.ones_like(height)))
    n /= np.linalg.norm(n, axis=2)[..., None]
    return (n * 0.5 + 0.5).astype(np.float32)


# ---------------------------------------------------------------- terrains
# Each returns albedo (sRGB), normal (GL), roughness, AO and normal strength.

def asphalt():
    maps = unrepeat(scan("aerial_asphalt_01", 1), 11)
    col, nor, rou, ao = maps
    # Skid marks and cracks would show the repetition across the map's long
    # asphalt stretches: keep the grain, and only a hint of anything larger.
    low = smooth(col, 6.0)
    mean = col.reshape(-1, 3).mean(0)
    grain = col - low
    floor = -1.0 * grain.std()
    col = mean + 0.22 * (flatten(low, 0.8, 35.0) - mean) + np.maximum(grain,
                                                                     floor)
    patches = (noise(12, 5, 2.0) - 0.5)[..., None]
    col = grade(col * (1.0 + 0.05 * patches), (96, 95, 97), 1.2, 0.5)
    nor = nor - smooth(nor, 6.0) + [0.5, 0.5, 1.0]
    return col, nor, rou, np.ones_like(ao), 0.5


def dirt():
    col, nor, rou, ao = unrepeat(scan("dirt_aerial_03", 1), 21)
    col = grade(flatten(col, 0.5), (128, 97, 68), 1.4, 0.95)
    return col, nor, rou, ao, 1.4


def gravel():
    col, nor, rou, ao = unrepeat(scan("defense_wall", 2), 31, (0.23, 0.41))
    col = flatten(col, 0.9, 16.0)
    # The scan's pale patches would show the repetition: compress highlights.
    lum = luma(col)
    top = np.percentile(lum, 85)
    col = col * ((np.minimum(lum, top + 0.25 * np.maximum(lum - top, 0.0)) /
                  np.maximum(lum, 1e-3))[..., None])
    col = grade(col, (130, 123, 111), 1.2, 0.8)
    return col, nor, rou, ao, 1.2


def grass():
    col, nor, rou, ao = unrepeat(scan("rocky_terrain_02", 2), 41, (0.27, 0.43))
    col = flatten(col, 0.6)
    patches = (noise(42, 4, 2.0) - 0.5)[..., None]
    col = col * (1.0 + patches * np.array([0.30, 0.16, 0.0], np.float32))
    blades = (noise(43, 120, 0.6) - 0.5)[..., None]
    col = grade(col + 0.10 * blades, (80, 101, 40), 1.15, 1.0)
    return col, nor, rou, ao, 1.0


def sand():
    col, nor, rou, ao = unrepeat(scan("aerial_sand", 2), 51, (0.31, 0.17))
    col = grade(flatten(col, 0.8, 40.0), (190, 160, 112), 0.8, 0.95)
    # Wind ripples: an integer number of waves, so they wrap.
    axis = np.arange(WORK, dtype=np.float32) / WORK
    phase = 9.0 * axis[None, :] + 26.0 * axis[:, None]
    wave = np.sin(2.0 * np.pi * phase + 14.0 * noise(52, 4, 2.2))
    fade = step(0.35, 0.65, noise(53, 3, 2.0))
    ripples = normal_from_height(wave * fade, 1.6)
    nor = nor + (ripples - [0.5, 0.5, 1.0])
    col = col * (1.0 + 0.045 * (wave * fade)[..., None])
    return col, nor, rou, ao, 0.7


def mud():
    col, nor, rou, ao = unrepeat(scan("coast_sand_05", 1), 61)
    col = grade(flatten(col, 0.5), (84, 61, 41), 1.4, 1.0)
    # Churned ground with standing water in its low parts.
    height = noise(62, 3, 1.9) + 0.12 * (noise(64, 20, 1.3) - 0.5)
    wet = step(0.54, 0.34, height)[..., None]
    puddle = step(0.33, 0.29, height)[..., None]
    col = col * (1.0 - 0.34 * wet)
    water = np.array([52, 41, 30], np.float32) / 255.0
    sky = np.array([112, 112, 110], np.float32) / 255.0
    mirror = water + (sky - water) * step(0.45, 0.75,
                                          noise(65, 5, 2.2))[..., None]
    col = col + (mirror - col) * (0.8 * puddle)
    lumps = normal_from_height(height + 0.25 * noise(63, 24, 1.4), 14.0)
    nor = nor + (lumps - [0.5, 0.5, 1.0])
    nor = nor + (np.array([0.5, 0.5, 1.0], np.float32) - nor) * puddle
    rou = rou + (0.08 - rou) * puddle
    return col, nor, rou, ao, 1.3


def water():
    bed = grade(unrepeat(scan("coast_sand_02", 2), 71)[0], (96, 112, 86), 0.8)
    deep = np.array([30, 80, 90], np.float32) / 255.0
    depth = step(0.25, 0.80, noise(72, 3, 2.3))[..., None]
    col = bed + (deep - bed) * (0.55 + 0.30 * depth)
    height = noise(73, 10, 2.4) + 0.18 * noise(74, 36, 2.0)
    nor = normal_from_height(height, 5.0)
    # Light focused on the bed: thin bright lines along warped cell edges.
    caustic = smooth(cracks(75, 150, 1.5, 60.0), 1.2)
    col = col + (0.13 * caustic[..., None] * (1.0 - 0.6 * depth) *
                 np.array([0.75, 1.0, 0.9], np.float32))
    slope = (nor[..., 0] - 0.5) * -0.6 + (nor[..., 1] - 0.5) * 0.8
    col = col * (1.0 + 0.45 * slope[..., None])
    glint = step(0.10, 0.22, slope) * step(0.5, 0.75, noise(76, 30, 1.0))
    col = col + 0.22 * glint[..., None]
    flat = np.ones((WORK, WORK, 3), np.float32)
    return np.clip(col, 0.0, 1.0), nor, flat * 0.6, flat, 0.25


def cracks(seed, count, width, warp, soften=0.0):
    """Seamless Voronoi edges, 1 on a crack and 0 away from it."""
    rng = np.random.default_rng(seed)
    points = rng.random((count, 2)).astype(np.float32) * WORK
    axis = np.arange(WORK, dtype=np.float32)
    x = axis[None, :] + (smooth(noise(seed + 1, 10, 1.8), soften) - 0.5) * warp
    y = axis[:, None] + (smooth(noise(seed + 2, 10, 1.8), soften) - 0.5) * warp
    # The two nearest seeds of each texel; the edge is their bisector.
    d1 = np.full((WORK, WORK), 1e12, np.float32)
    d2 = d1.copy()
    n1x, n1y, n2x, n2y = (np.zeros_like(d1) for _ in range(4))
    for px, py in points:
        dx = (px - x + WORK / 2) % WORK - WORK / 2
        dy = (py - y + WORK / 2) % WORK - WORK / 2
        d = dx * dx + dy * dy
        near = d < d1
        second = ~near & (d < d2)
        d2 = np.where(near, d1, np.where(second, d, d2))
        n2x = np.where(near, n1x, np.where(second, dx, n2x))
        n2y = np.where(near, n1y, np.where(second, dy, n2y))
        d1 = np.where(near, d, d1)
        n1x = np.where(near, dx, n1x)
        n1y = np.where(near, dy, n1y)
    apart = np.maximum(np.hypot(n2x - n1x, n2y - n1y), 1.0)
    return np.exp(-((d2 - d1) / (2.0 * apart * width)) ** 2)


def ice():
    col, nor, rou, ao = unrepeat(scan("snow_field_aerial", 1), 81)
    frost = luma(flatten(col, 0.7, 60.0))
    frost = (frost - frost.mean()) / frost.std()
    base = np.array([158, 194, 212], np.float32) / 255.0
    col = base + 0.050 * frost[..., None]
    clear = step(0.35, 0.80, noise(82, 3, 2.6))[..., None]
    dark = np.array([100, 146, 172], np.float32) / 255.0
    col = col + (dark - col) * (0.6 * clear)
    big = cracks(83, 12, 1.1, 30.0, 6.0) * step(0.25, 0.50, noise(86, 4, 2.0))
    small = cracks(90, 60, 0.8, 18.0, 5.0) * step(0.52, 0.66, noise(87, 6, 2.0))
    line = np.maximum(big, 0.55 * small)
    # The crack's depth: a soft dark side under the glass, then its edge.
    shade = smooth(np.roll(line, (-5, 5), (0, 1)), 2.5)
    col = col * (1.0 - 0.22 * shade[..., None])
    col = col + (0.92 - col) * (0.75 * line[..., None])
    scratch = np.exp(-((smooth(noise(88, 30, 1.2), 1.0) - 0.5) / 0.012) ** 2)
    col = col + 0.07 * (scratch * step(0.5, 0.7, noise(89, 5, 2.0)))[..., None]
    nor = nor + (np.array([0.5, 0.5, 1.0], np.float32) - nor) * 0.7
    flat = np.ones((WORK, WORK, 3), np.float32)
    return np.clip(col, 0.0, 1.0), nor, flat * 0.35, flat, 1.0


TERRAINS = {f.__name__: f for f in
            (asphalt, dirt, gravel, grass, sand, mud, water, ice)}


# ---------------------------------------------------------------- Blender

def fresh_scene(width, samples):
    """Empties and configures our own scene. Nothing else is touched."""
    scene = bpy.data.scenes.get(SCENE) or bpy.data.scenes.new(SCENE)
    for ob in list(scene.collection.objects):
        bpy.data.objects.remove(ob, do_unlink=True)
    for blocks in (bpy.data.meshes, bpy.data.materials, bpy.data.images,
                   bpy.data.cameras, bpy.data.lights, bpy.data.worlds):
        for block in list(blocks):
            if block.name.startswith("pc_") and not block.users:
                blocks.remove(block)
    scene.render.engine = "CYCLES"
    scene.cycles.samples = samples
    scene.cycles.use_adaptive_sampling = False
    scene.cycles.filter_width = 1.5
    scene.render.resolution_x = scene.render.resolution_y = width
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_depth = "8"
    scene.render.dither_intensity = 0.0
    scene.view_settings.view_transform = "Standard"
    scene.view_settings.look = "None"
    scene.view_settings.exposure = 0.0
    scene.view_settings.gamma = 1.0
    return scene


def add(scene, name, data):
    ob = bpy.data.objects.new("pc_" + name, data)
    scene.collection.objects.link(ob)
    return ob


def camera_and_light(scene, extent, zenith, sun_angle, sky):
    """Top camera framing `extent` units; sun + sky give white -> 1.0."""
    cam = bpy.data.cameras.new("pc_camera")
    cam.type = "ORTHO"
    cam.ortho_scale = extent
    ob = add(scene, "camera", cam)
    ob.location = (0.0, 0.0, 100.0)
    scene.camera = ob
    sun = bpy.data.lights.new("pc_sun", "SUN")
    sun.energy = (1.0 - sky) * math.pi / math.cos(math.radians(zenith))
    sun.angle = math.radians(sun_angle)
    # From the north-west, the light direction of the scans' viewers.
    add(scene, "sun", sun).rotation_euler = (
        math.radians(zenith), 0.0, math.radians(225.0))
    world = bpy.data.worlds.new("pc_world")
    world.use_nodes = True
    back = next(n for n in world.node_tree.nodes if n.type == "BACKGROUND")
    back.inputs["Color"].default_value = (1.0, 1.0, 1.0, 1.0)
    back.inputs["Strength"].default_value = sky
    scene.world = world


def image_from(name, array, srgb):
    h, w = array.shape[:2]
    img = bpy.data.images.new("pc_" + name, w, h, alpha=True)
    img.colorspace_settings.name = "sRGB" if srgb else "Non-Color"
    rgba = np.ones((h, w, 4), np.float32)
    rgba[..., :3] = np.clip(array, 0.0, 1.0)
    img.pixels.foreach_set(rgba.ravel())
    img.pack()
    return img


def material(name, color=(0.5, 0.5, 0.5), roughness=0.6, metallic=0.0,
             specular=0.5):
    mat = bpy.data.materials.new("pc_" + name)
    mat.use_nodes = True
    bsdf = next(n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    bsdf.inputs["Base Color"].default_value = (*color, 1.0)
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["Metallic"].default_value = metallic
    bsdf.inputs["Specular IOR Level"].default_value = specular
    return mat, bsdf


def terrain(name, output=None):
    col, nor, rou, ao, strength = TERRAINS[name]()
    scene = fresh_scene(TILE, 48)
    camera_and_light(scene, PERIOD, 40.0, 8.0, 0.45)
    mat, bsdf = material(name, specular=0.25)
    nodes, links = mat.node_tree.nodes, mat.node_tree.links

    def tex(key, array, srgb=False):
        node = nodes.new("ShaderNodeTexImage")
        node.image = image_from(name + "_" + key, array, srgb)
        return node

    shade = 1.0 - 0.35 * (1.0 - ao[..., :1])
    shade /= shade.mean()  # cavities only: keep the graded average colour
    links.new(tex("col", col * shade, True).outputs["Color"],
              bsdf.inputs["Base Color"])
    links.new(tex("rough", rou).outputs["Color"], bsdf.inputs["Roughness"])
    bump = nodes.new("ShaderNodeNormalMap")
    bump.inputs["Strength"].default_value = strength
    links.new(tex("nor", nor).outputs["Color"], bump.inputs["Color"])
    links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])

    # 3 * 3 periods of one plane, UVs running 0..3.
    mesh = bpy.data.meshes.new("pc_ground")
    e = PERIOD * 1.5
    mesh.from_pydata([(-e, -e, 0), (e, -e, 0), (e, e, 0), (-e, e, 0)], [],
                     [(0, 1, 2, 3)])
    uv = mesh.uv_layers.new(name="UVMap")
    for loop, value in zip(uv.data, [(0, 0), (3, 0), (3, 3), (0, 3)]):
        loop.uv = value
    mesh.materials.append(mat)
    add(scene, "ground", mesh)
    scene.render.film_transparent = False
    scene.render.image_settings.color_mode = "RGB"
    scene.render.filepath = output or os.path.join(ROOT, "art",
                                                   "textures_photo",
                                                   name + ".png")
    bpy.ops.render.render(scene=SCENE, write_still=True)
    print("wrote", scene.render.filepath)


# ---------------------------------------------------------------- sprites
# Units: the canvas is 16 wide, the collider 15, both centred.

def scanned(name, asset, scale, tint=(1.0, 1.0, 1.0), rough=None,
            metallic=0.0, bump=1.0, turn=False, saturation=1.0):
    """A scan box-projected in object space, `scale` repeats per unit."""
    mat, bsdf = material(name, metallic=metallic)
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    coords = nodes.new("ShaderNodeTexCoord")
    info = nodes.new("ShaderNodeObjectInfo")
    jitter = nodes.new("ShaderNodeVectorMath")
    jitter.operation = "MULTIPLY_ADD"
    jitter.inputs[1].default_value = (23.0, 23.0, 23.0)
    links.new(info.outputs["Random"], jitter.inputs[0])
    links.new(coords.outputs["Object"], jitter.inputs[2])
    mapping = nodes.new("ShaderNodeMapping")
    mapping.inputs["Scale"].default_value = (scale, scale, scale)
    if turn:  # the grain runs along x unless turned a quarter
        mapping.inputs["Rotation"].default_value = (0, 0, math.radians(90))
    links.new(jitter.outputs[0], mapping.inputs["Vector"])

    def tex(key, srgb=False):
        node = nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(
            os.path.join(CACHE, "%s_%s.jpg" % (asset, key)),
            check_existing=False)
        node.image.name = "pc_%s_%s" % (name, key)
        node.image.colorspace_settings.name = "sRGB" if srgb else "Non-Color"
        node.projection = "BOX"
        node.projection_blend = 0.3
        links.new(mapping.outputs["Vector"], node.inputs["Vector"])
        return node.outputs["Color"]

    mix = nodes.new("ShaderNodeMix")
    mix.data_type = "RGBA"
    mix.blend_type = "MULTIPLY"
    mix.inputs[0].default_value = 1.0
    hsv = nodes.new("ShaderNodeHueSaturation")
    hsv.inputs["Saturation"].default_value = saturation
    links.new(tex("Diffuse", True), hsv.inputs["Color"])
    links.new(hsv.outputs["Color"], mix.inputs[6])
    mix.inputs[7].default_value = (*tint, 1.0)
    links.new(mix.outputs[2], bsdf.inputs["Base Color"])
    if rough is None:
        links.new(tex("Rough"), bsdf.inputs["Roughness"])
    else:
        bsdf.inputs["Roughness"].default_value = rough
    nmap = nodes.new("ShaderNodeBump")
    nmap.inputs["Strength"].default_value = bump
    nmap.inputs["Distance"].default_value = 0.25
    links.new(tex("Diffuse"), nmap.inputs["Height"])
    links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def grimy(name, color, dirt, amount, roughness, scale=0.6):
    """A plain colour with procedural dirt and scuffs."""
    mat, bsdf = material(name, color, roughness)
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    coords = nodes.new("ShaderNodeTexCoord")
    tex = nodes.new("ShaderNodeTexNoise")
    tex.inputs["Scale"].default_value = scale
    tex.inputs["Detail"].default_value = 12.0
    tex.inputs["Roughness"].default_value = 0.75
    links.new(coords.outputs["Object"], tex.inputs["Vector"])
    ramp = nodes.new("ShaderNodeMapRange")
    ramp.inputs["From Min"].default_value = 0.45
    ramp.inputs["From Max"].default_value = 0.70
    ramp.inputs["To Max"].default_value = amount
    links.new(tex.outputs["Fac"], ramp.inputs["Value"])
    mix = nodes.new("ShaderNodeMix")
    mix.data_type = "RGBA"
    links.new(ramp.outputs["Result"], mix.inputs[0])
    mix.inputs[6].default_value = (*color, 1.0)
    mix.inputs[7].default_value = (*dirt, 1.0)
    links.new(mix.outputs[2], bsdf.inputs["Base Color"])
    return mat


def solid(scene, name, verts, faces, mat, bevel=0.0, smooth_faces=False):
    mesh = bpy.data.meshes.new("pc_" + name)
    mesh.from_pydata(verts, [], faces)
    mesh.materials.append(mat)
    if smooth_faces:
        mesh.shade_smooth()
    ob = add(scene, name, mesh)
    if bevel:
        mod = ob.modifiers.new("bevel", "BEVEL")
        mod.width = bevel
        mod.segments = 3
    return ob


def prism(scene, name, outline, z0, z1, mat, bevel=0.0):
    n = len(outline)
    verts = [(x, y, z0) for x, y in outline] + [(x, y, z1) for x, y in outline]
    faces = [tuple(range(n))[::-1], tuple(range(n, 2 * n))]
    faces += [(i, (i + 1) % n, (i + 1) % n + n, i + n) for i in range(n)]
    return solid(scene, name, verts, faces, mat, bevel)


def box(scene, name, cx, cy, w, h, z0, z1, mat, bevel=0.1, angle=0.0):
    ob = prism(scene, name, [(-w / 2, -h / 2), (w / 2, -h / 2),
                             (w / 2, h / 2), (-w / 2, h / 2)],
               z0, z1, mat, bevel)
    ob.location = (cx, cy, 0.0)
    ob.rotation_euler = (0.0, 0.0, angle)
    return ob


def dome(scene, name, x, y, z, radius, mat, height=0.6):
    """A rivet or nail head."""
    n = 20
    rings = [(1.0, 0.0), (0.85, 0.6), (0.5, 0.92), (0.12, 1.0)]
    verts, faces = [], []
    for scale, up in rings:
        verts += [(x + radius * scale * math.cos(2 * math.pi * i / n),
                   y + radius * scale * math.sin(2 * math.pi * i / n),
                   z + radius * height * up) for i in range(n)]
    for r in range(len(rings) - 1):
        faces += [(r * n + i, r * n + (i + 1) % n, (r + 1) * n + (i + 1) % n,
                   (r + 1) * n + i) for i in range(n)]
    faces.append(tuple(range((len(rings) - 1) * n, len(rings) * n)))
    return solid(scene, name, verts, faces, mat, smooth_faces=True)


def lathe(scene, name, profile, mats, n=64):
    """Rings of (radius, z, material of the band above) around z."""
    verts, faces, index = [], [], []
    for radius, z, _ in profile:
        verts += [(radius * math.cos(2 * math.pi * i / n),
                   radius * math.sin(2 * math.pi * i / n), z)
                  for i in range(n)]
    for r in range(len(profile) - 1):
        for i in range(n):
            faces.append((r * n + i, r * n + (i + 1) % n,
                          (r + 1) * n + (i + 1) % n, (r + 1) * n + i))
            index.append(profile[r][2])
    mesh = bpy.data.meshes.new("pc_" + name)
    mesh.from_pydata(verts, [], faces)
    for mat in mats:
        mesh.materials.append(mat)
    mesh.polygons.foreach_set("material_index", index)
    return add(scene, name, mesh)


def occlude(scene, distance, strength):
    """Darkens creases. It turns with the body, unlike a cast shadow."""
    for mat in {m for ob in scene.collection.objects if ob.type == "MESH"
                for m in ob.data.materials}:
        nodes, links = mat.node_tree.nodes, mat.node_tree.links
        base = next(n for n in nodes
                    if n.type == "BSDF_PRINCIPLED").inputs["Base Color"]
        ao = nodes.new("ShaderNodeAmbientOcclusion")
        ao.inputs["Distance"].default_value = distance
        ao.samples = 16
        mix = nodes.new("ShaderNodeMix")
        mix.data_type = "RGBA"
        mix.blend_type = "MULTIPLY"
        if base.is_linked:
            links.new(base.links[0].from_socket, mix.inputs[6])
        else:
            mix.inputs[6].default_value = base.default_value
        fade = nodes.new("ShaderNodeMapRange")
        fade.inputs["To Min"].default_value = 1.0 - strength
        links.new(ao.outputs["AO"], fade.inputs["Value"])
        mix.inputs[0].default_value = 1.0
        links.new(fade.outputs["Result"], mix.inputs[7])
        links.new(mix.outputs[2], base)


def cone(scene):
    grime = (0.09, 0.05, 0.025)
    orange = grimy("orange", (1.0, 0.17, 0.001), grime, 0.35, 0.42)
    white = grimy("white", (0.78, 0.78, 0.76), grime, 0.60, 0.28)
    base = grimy("base", (0.55, 0.06, 0.001), grime, 0.45, 0.6)
    hole, _ = material("hole", (0.01, 0.006, 0.004), 0.9)
    r, c = 7.5, 1.6
    plate = [(-r + c, -r), (r - c, -r), (r, -r + c), (r, r - c),
             (r - c, r), (-r + c, r), (-r, r - c), (-r, -r + c)]
    prism(scene, "plate", plate, 0.0, 1.0, base, bevel=0.45)
    for x in (-5.9, 5.9):
        for y in (-5.9, 5.9):
            dome(scene, "foot", x, y, 1.0, 0.55, base, 0.4)
    # The flare at the foot, then the cone with two reflective collars.
    lathe(scene, "cone", [
        (6.4, 1.0, 0), (6.2, 1.5, 0), (5.6, 1.7, 0), (5.45, 2.2, 0),
        (4.75, 3.9, 1), (3.55, 6.9, 0), (3.0, 8.2, 0), (2.45, 9.6, 1),
        (1.75, 11.3, 0), (1.35, 12.3, 0), (1.15, 12.5, 0), (0.85, 12.3, 2),
        (0.75, 10.0, 2), (0.02, 10.0, 2)], [orange, white, hole])


def crate(scene):
    wood = scanned("wood", "rough_wood", 0.13, (2.3, 1.55, 0.85), bump=0.5,
                   turn=True)
    frame = scanned("frame", "rough_wood", 0.13, (1.45, 0.88, 0.45),
                    bump=0.5, turn=True)
    frame_x = scanned("frame_x", "rough_wood", 0.13, (1.45, 0.88, 0.45),
                      bump=0.5)
    brace = scanned("brace", "rough_wood", 0.13, (2.0, 1.3, 0.7),
                    bump=0.5)
    iron, _ = material("iron", (0.11, 0.095, 0.085), 0.45, 0.8)
    void, _ = material("void", (0.012, 0.007, 0.003), 1.0)
    box(scene, "bottom", 0, 0, 14.6, 14.6, -1.0, 0.0, void, 0.1)
    inner = 10.6
    for i in range(5):
        x = -inner / 2 + (i + 0.5) * inner / 5
        box(scene, "plank", x, 0, inner / 5 - 0.14, inner + 0.2, 0.0,
            0.8 + 0.05 * (i % 2), wood, 0.12)
    box(scene, "brace", 0, 0, 13.6, 2.0, 0.85, 1.55, brace, 0.18,
        math.radians(45))
    for x in (-6.4, 6.4):
        box(scene, "side", x, 0, 2.2, 15.0, 0.0, 2.2, frame, 0.22)
    for y in (-6.4, 6.4):
        box(scene, "rail", 0, y, 10.56, 2.2, 0.0, 2.15, frame_x, 0.22)
    for x in (-6.4, 6.4):
        for y in (-6.4, 6.4):
            for d in (-0.55, 0.55):
                dome(scene, "nail", x + d, y, 2.2, 0.3, iron, 0.4)
    for d in (-4.0, 0.0, 4.0):
        dome(scene, "nail", d, d, 1.55, 0.3, iron, 0.4)


def heavy_crate(scene):
    panel = scanned("panel", "blue_metal_plate", 0.055, (0.15, 0.28, 0.95),
                    metallic=0.25, bump=0.3)
    frame = scanned("steel", "blue_metal_plate", 0.085, (0.12, 0.21, 0.62),
                    metallic=0.35, bump=0.3)
    plate = grimy("plate", (0.16, 0.17, 0.19), (0.18, 0.075, 0.02), 0.8,
                  0.42, 0.9)
    bolt = grimy("bolt", (0.38, 0.39, 0.42), (0.20, 0.085, 0.025), 0.7,
                 0.35, 1.4)
    for mat in (plate, bolt):
        next(n for n in mat.node_tree.nodes
             if n.type == "BSDF_PRINCIPLED").inputs["Metallic"
                                                    ].default_value = 0.85
    box(scene, "body", 0, 0, 14.6, 14.6, -1.0, 0.6, panel, 0.3)
    for x in (-6.7, 6.7):
        box(scene, "side", x, 0, 1.6, 15.0, 0.0, 2.0, frame, 0.28)
    for y in (-6.7, 6.7):
        box(scene, "rail", 0, y, 11.76, 1.6, 0.0, 1.95, frame, 0.28)
    for a in (45.0, -45.0):
        box(scene, "rib", 0, 0, 15.6, 1.25, 0.5, 1.3 + a / 900.0, frame,
            0.35, math.radians(a))
    box(scene, "hub", 0, 0, 3.6, 3.6, 0.6, 1.7, plate, 0.25,
        math.radians(45))
    for x in (-1, 1):
        for y in (-1, 1):
            prism(scene, "corner", [(x * 7.5, y * 7.5), (x * 4.3, y * 7.5),
                                    (x * 7.5, y * 4.3)][::x * y],
                  1.9, 2.4, plate, 0.12)
            dome(scene, "bolt", x * 6.75, y * 6.75, 2.4, 0.42, bolt)
            dome(scene, "bolt", x * 5.2, y * 6.95, 2.4, 0.3, bolt)
            dome(scene, "bolt", x * 6.95, y * 5.2, 2.4, 0.3, bolt)
            dome(scene, "bolt", x * 0.95, y * 0.95, 1.7, 0.3, bolt)
    for d in (-2.6, 2.6):
        dome(scene, "bolt", d, 6.7, 1.95, 0.34, bolt)
        dome(scene, "bolt", d, -6.7, 1.95, 0.34, bolt)
        dome(scene, "bolt", 6.7, d, 2.0, 0.34, bolt)
        dome(scene, "bolt", -6.7, d, 2.0, 0.34, bolt)


def boulder(scene):
    """The collider's octagon (world_init.c), domed and roughened."""
    points = [(10, 0), (24, 0), (34, 10), (34, 24), (24, 34), (10, 34),
              (0, 24), (0, 10)]
    outline = [((x - 17) * 15 / 34, (y - 17) * 15 / 34) for x, y in points]
    bm = bmesh.new()
    for i in range(8):
        a, b = outline[i], outline[(i + 1) % 8]
        bm.faces.new([bm.verts.new((0, 0, 0)), bm.verts.new((*a, 0)),
                      bm.verts.new((*b, 0))])
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.001)
    bmesh.ops.subdivide_edges(bm, edges=bm.edges, cuts=90,
                              use_grid_fill=True)
    edges = [(Vector(outline[i]), Vector(outline[(i + 1) % 8]))
             for i in range(8)]

    def inside(p):
        """Distance to the nearest side of the octagon."""
        best = 1e9
        for a, b in edges:
            d = b - a
            n = Vector((-d.y, d.x)).normalized()
            best = min(best, (p - a).dot(n))
        return max(best, 0.0)

    for v in bm.verts:
        p = v.co.xy.copy()
        t = inside(p)
        rise = min(t / 4.5, 1.0)
        z = 5.0 * math.sqrt(max(0.0, 1.0 - (1.0 - rise) ** 2))
        q = Vector((p.x * 0.23, p.y * 0.23, 0.4))
        # Broken faces (tilted per Voronoi cell), a few seams and grain.
        warp = mnoise.noise_vector(q * 1.7) * 0.35
        near_far, centres = mnoise.voronoi(q * 0.8 + warp)
        tilt = mnoise.noise_vector(centres[0] * 7.3)
        face = (q * 0.8 + warp - centres[0]).dot(tilt)
        seam = max(0.0, 1.0 - (near_far[1] - near_far[0]) / 0.22)
        rough = mnoise.fractal(q * 1.6, 0.7, 2.1, 7)
        z += min(t / 1.2, 1.0) * (2.6 * face + 1.1 * rough - 0.35 * seam)
        z += min(t / 2.0, 1.0) * 1.8 * mnoise.noise(q * 0.55)
        # Ragged outline, a quarter of a world px at most.
        wobble = 1.0 + 0.016 * mnoise.noise(q * 4.0) * (1.0 - rise)
        v.co = (p.x * wobble, p.y * wobble, max(z, 0.0))
    mesh = bpy.data.meshes.new("pc_boulder")
    bm.to_mesh(mesh)
    bm.free()
    mesh.materials.append(scanned("rock", "rock_boulder_dry", 0.075,
                                  (0.28, 0.285, 0.30), rough=0.55, bump=0.8,
                                  saturation=0.25))
    add(scene, "boulder", mesh)
    # No sheen on the rim's grazing faces, which would draw a pale outline.
    next(n for n in mesh.materials[0].node_tree.nodes
         if n.type == "BSDF_PRINCIPLED"
         ).inputs["Specular IOR Level"].default_value = 0.1
    # Darker towards the steep rim; radial, so it turns with the body.
    mat = mesh.materials[0]
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    base = next(n for n in nodes
                if n.type == "BSDF_PRINCIPLED").inputs["Base Color"]
    axis = nodes.new("ShaderNodeSeparateXYZ")
    links.new(nodes.new("ShaderNodeNewGeometry").outputs["True Normal"],
              axis.inputs[0])
    ramp = nodes.new("ShaderNodeMapRange")
    ramp.inputs["From Min"].default_value = 0.2
    ramp.inputs["From Max"].default_value = 0.85
    ramp.inputs["To Min"].default_value = 0.35
    links.new(axis.outputs["Z"], ramp.inputs["Value"])
    mix = nodes.new("ShaderNodeMix")
    mix.data_type = "RGBA"
    mix.blend_type = "MULTIPLY"
    mix.inputs[0].default_value = 1.0
    links.new(base.links[0].from_socket, mix.inputs[6])
    links.new(ramp.outputs["Result"], mix.inputs[7])
    links.new(mix.outputs[2], base)


SPRITES = {"cone": (cone, 64), "crate": (crate, 256),
           "heavy_crate": (heavy_crate, 256), "boulder": (boulder, 256)}


def bleed(path):
    """Gives transparent pixels the colour of their visible neighbours."""
    img = bpy.data.images.load(path, check_existing=False)
    img.colorspace_settings.name = "Non-Color"
    img.alpha_mode = "STRAIGHT"
    w, h = img.size
    a = np.empty(w * h * 4, np.float32)
    img.pixels.foreach_get(a)
    a = a.reshape(h, w, 4)
    alpha = a[..., 3]
    alpha[alpha < 3.0 / 255.0] = 0.0
    known = (alpha > 0.5).astype(np.float32)
    rgb = a[..., :3] * known[..., None]
    for _ in range(8):
        total = np.zeros_like(rgb)
        count = np.zeros_like(known)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            total += np.roll(rgb, (dy, dx), (0, 1))
            count += np.roll(known, (dy, dx), (0, 1))
        new = (known == 0) & (count > 0)
        rgb[new] = total[new] / count[new][:, None]
        known[new] = 1.0
    out = alpha == 0.0
    a[..., :3][out] = rgb[out]
    img.pixels.foreach_set(a.ravel())
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)


def sprite(name, output=None):
    build, size = SPRITES[name]
    scene = fresh_scene(size, 128)
    # The sun straight overhead: the light turns with the body unnoticed.
    camera_and_light(scene, 16.0, 0.0, 50.0, 0.45)
    build(scene)
    occlude(scene, *((2.5, 0.85) if name != "boulder" else (2.0, 0.7)))
    scene.cycles.use_denoising = True
    scene.render.film_transparent = True
    scene.render.image_settings.color_mode = "RGBA"
    folder = ("assets", "sprites") if name == "crate" else \
        ("art", "sprites_photo")
    path = output or os.path.join(ROOT, *folder, name + ".png")
    scene.render.filepath = path
    bpy.ops.render.render(scene=SCENE, write_still=True)
    bleed(path)
    scene.cycles.use_denoising = False
    print("wrote", path)


def main(argv):
    global CACHE
    if bpy is None:
        download(argv[1])
    elif "--" in argv:
        CACHE = argv[argv.index("--") + 1]
        for name in TERRAINS:
            terrain(name)
        for name in SPRITES:
            sprite(name)


if __name__ == "__main__":
    main(sys.argv)
