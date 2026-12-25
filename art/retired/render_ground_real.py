"""Retired: art/render_ground_clean.py makes the ground now.

Renders the realistic set of ground textures, drop-ins for assets/ground/.

    blender -b --factory-startup -P art/retired/render_ground_real.py -- OUT_DIR [NAME...]

Blender 4.3, Cycles, no numpy. Every picture is real geometry and materials seen
from straight above, under one sun from the north west, 40 degrees from the
vertical. NAME is any of the file names without ".png"; all by default.

Sizes, layouts and seam rules are those of render_ground.py: 64 texels are 40
world px, nothing may be rotated or flipped, and every picture repeats. Scattered
things are copied across the edges and the noise lives on a torus, so a picture
wraps without blending. The sources hold no large features: bake_weather.c adds
those.
"""

import math
import os
import random
import struct
import sys
import tempfile
import zlib

import bmesh
import bpy
from mathutils import Vector

MARGIN = 8.0  # world px of geometry beyond a picture, for shadows and filter
SAMPLES = 64
PIECE = 40.0

# Mean sRGB colour of each picture. Asphalt, paving and grass follow the
# approved mockup.
MEANS = {
    "asphalt_wang": (97, 96, 95),
    "paving": (162, 157, 148),
    "dirt": (118, 100, 80),
    "gravel": (124, 119, 110),
    "grass": (77, 84, 50),
    "sand": (178, 160, 126),
    "mud": (80, 66, 52),
    "water": (64, 88, 96),
    "ice": (172, 190, 199),
}


def linear(code):
    c = [int(code[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return tuple(v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4
                 for v in c) + (1,)


# ---------------------------------------------------------------- materials

class Material:
    """A node material whose noise repeats every `side` world px."""

    def __init__(self, side, rough=.9):
        self.side = side
        self.m = bpy.data.materials.new("m")
        self.m.use_nodes = True
        self.nodes = self.m.node_tree.nodes
        self.links = self.m.node_tree.links
        self.bsdf = next(n for n in self.nodes if n.type == "BSDF_PRINCIPLED")
        self.bsdf.inputs["Roughness"].default_value = rough
        position = self.node("ShaderNodeNewGeometry").outputs["Position"]
        split = self.node("ShaderNodeSeparateXYZ")
        self.set(split.inputs[0], position)
        self.x, self.y = split.outputs[0], split.outputs[1]

    def node(self, kind, **settings):
        node = self.nodes.new(kind)
        for key, value in settings.items():
            setattr(node, key, value)
        return node

    def set(self, socket, value):
        if isinstance(value, bpy.types.NodeSocket):
            self.links.new(value, socket)
        else:
            socket.default_value = value

    def math(self, operation, a, b=0.0):
        node = self.node("ShaderNodeMath", operation=operation)
        self.set(node.inputs[0], a)
        self.set(node.inputs[1], b)
        return node.outputs[0]

    def noise(self, feature, detail=2.0, offset=0.0, rough=.55):
        """Periodic noise: the plane is a torus in four dimensions."""
        radius = self.side / (2 * math.pi)
        turn = 2 * math.pi / self.side
        a = self.math("MULTIPLY", self.x, turn)
        b = self.math("MULTIPLY", self.y, turn)
        join = self.node("ShaderNodeCombineXYZ")
        for socket, value in zip(join.inputs, (
                self.math("COSINE", a), self.math("SINE", a),
                self.math("COSINE", b))):
            self.set(socket, self.math("ADD", self.math(
                "MULTIPLY", value, radius), offset))
        node = self.node("ShaderNodeTexNoise", noise_dimensions="4D")
        self.set(node.inputs["Vector"], join.outputs[0])
        self.set(node.inputs["W"], self.math("ADD", self.math(
            "MULTIPLY", self.math("SINE", b), radius), offset * .7))
        node.inputs["Scale"].default_value = 1 / feature
        node.inputs["Detail"].default_value = detail
        node.inputs["Roughness"].default_value = rough
        return node.outputs["Fac"]

    def ramp(self, value, low, high, start=0.0, end=1.0):
        node = self.node("ShaderNodeMapRange", clamp=True,
                         interpolation_type="SMOOTHSTEP")
        self.set(node.inputs[0], value)
        for i, v in enumerate((low, high, start, end), 1):
            node.inputs[i].default_value = v
        return node.outputs[0]

    def mix(self, factor, a, b):
        node = self.node("ShaderNodeMix", data_type="RGBA")
        self.set(node.inputs[0], factor)
        self.set(node.inputs[6], a)
        self.set(node.inputs[7], b)
        return node.outputs[2]

    def done(self, colour, height=None, distance=1.0):
        self.set(self.bsdf.inputs["Base Color"], colour)
        if height is not None:
            bump = self.node("ShaderNodeBump")
            bump.inputs["Distance"].default_value = distance
            self.set(bump.inputs["Height"], height)
            self.set(self.bsdf.inputs["Normal"], bump.outputs[0])
        return self.m


def plain(side, code, rough=.9, grain=.0, feature=1.5):
    """One colour, mottled by `grain` towards a darker shade."""
    m = Material(side, rough)
    colour = linear(code)
    if grain:
        dark = tuple(v * .5 for v in colour[:3]) + (1,)
        colour = m.mix(m.ramp(m.noise(feature, 2, len(code) + 3), .45, .65, 0,
                              grain), colour, dark)
    return m.done(colour)


# ----------------------------------------------------------------- geometry

def icosphere():
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=1, radius=1)
    bm.verts.ensure_lookup_table()
    shape = ([tuple(v.co) for v in bm.verts],
             [[v.index for v in f.verts] for f in bm.faces])
    bm.free()
    return shape


class Scene:
    """A square of `side` world px, `texels` wide, gathered then rendered."""

    def __init__(self, side, texels):
        self.side, self.texels = side, texels
        bpy.ops.wm.read_factory_settings(use_empty=True)
        self.batches = {}
        self.ball = icosphere()

    def add(self, material, verts, faces):
        batch = self.batches.setdefault(material.name, (material, [], []))
        base = len(batch[1])
        batch[1].extend(verts)
        batch[2].extend([base + i for i in face] for face in faces)

    def wrapped(self, x, y, reach):
        """The copies of a point that can show in the picture."""
        s = self.side
        for dx in (-s, 0, s):
            for dy in (-s, 0, s):
                if (-MARGIN - reach <= x + dx <= s + MARGIN + reach and
                        -MARGIN - reach <= y + dy <= s + MARGIN + reach):
                    yield x + dx, y + dy

    def pebble(self, material, rng, x, y, z, radius, flat=.55, rough=.3):
        verts, faces = self.ball
        angle = rng.uniform(0, math.pi)
        c, s = math.cos(angle), math.sin(angle)
        stretch = rng.uniform(.75, 1.3)
        shape = []
        for u, v, w in verts:
            k = radius * (1 + rng.uniform(-rough, rough))
            u, v, w = u * k * stretch, v * k / stretch, w * k * flat
            shape.append((c * u - s * v, s * u + c * v, w))
        for px, py in self.wrapped(x, y, radius * 1.4):
            self.add(material, [(px + u, py + v, z + w) for u, v, w in shape],
                     faces)

    def ribbon(self, material, points, width, z, wrap=True):
        """A thin line that tapers to its ends."""
        sides = []
        for i, (x, y) in enumerate(points):
            ax, ay = points[max(i - 1, 0)]
            bx, by = points[min(i + 1, len(points) - 1)]
            length = math.hypot(bx - ax, by - ay) or 1.0
            half = width / 2 * (.35 + .65 * math.sin(
                math.pi * (i + .5) / len(points)))
            nx, ny = -(by - ay) / length * half, (bx - ax) / length * half
            sides.append(((x + nx, y + ny), (x - nx, y - ny)))
        faces = [[2 * i + 1, 2 * i + 3, 2 * i + 2, 2 * i]
                 for i in range(len(points) - 1)]
        mx, my = points[len(points) // 2]
        reach = max(math.hypot(x - mx, y - my) for x, y in points) + width
        shifts = ([(px - mx, py - my) for px, py in
                   self.wrapped(mx, my, reach)] if wrap else [(0, 0)])
        for dx, dy in shifts:
            self.add(material, [(x + dx, y + dy, z) for pair in sides
                                for x, y in pair], faces)

    def plane(self, material, z=0.0):
        a, b = -MARGIN * 2, self.side + MARGIN * 2
        self.add(material, [(a, a, z), (b, a, z), (b, b, z), (a, b, z)],
                 [[0, 1, 2, 3]])

    def render(self):
        """Rows of [r, g, b] from north to south, 0 to 255."""
        scene = bpy.context.scene
        for material, verts, faces in self.batches.values():
            mesh = bpy.data.meshes.new("g")
            mesh.from_pydata(verts, [], faces)
            mesh.materials.append(material)
            scene.collection.objects.link(bpy.data.objects.new("g", mesh))
        camera = bpy.data.cameras.new("c")
        camera.type, camera.ortho_scale = "ORTHO", self.side
        holder = bpy.data.objects.new("c", camera)
        holder.location = (self.side / 2, self.side / 2, 500)
        scene.collection.objects.link(holder)
        scene.camera = holder
        sun = bpy.data.lights.new("s", "SUN")
        sun.energy, sun.color = 4.3, (1, .94, .84)
        sun.angle = math.radians(1)
        lamp = bpy.data.objects.new("s", sun)
        scene.collection.objects.link(lamp)
        tilt = math.radians(40)
        side = math.sin(tilt) / 2 ** .5
        lamp.rotation_euler = Vector(
            (-side, side, math.cos(tilt))).to_track_quat("Z", "Y").to_euler()
        world = bpy.data.worlds.new("w")
        world.use_nodes = True
        sky = next(n for n in world.node_tree.nodes if n.type == "BACKGROUND")
        sky.inputs[0].default_value = (.45, .58, .85, 1)
        sky.inputs[1].default_value = .65
        scene.world = world
        scene.render.engine = "CYCLES"
        scene.cycles.samples = SAMPLES
        scene.cycles.use_denoising = False
        scene.cycles.filter_width = 1.2
        scene.render.dither_intensity = 0.0
        scene.render.resolution_x = scene.render.resolution_y = self.texels
        scene.view_settings.view_transform = "Standard"
        scene.render.image_settings.file_format = "PNG"
        scene.render.image_settings.color_mode = "RGB"
        with tempfile.TemporaryDirectory() as folder:
            scene.render.filepath = os.path.join(folder, "r.png")
            bpy.ops.render.render(write_still=True)
            image = bpy.data.images.load(scene.render.filepath)
            flat = list(image.pixels)
        n = self.texels
        return [[[flat[((n - 1 - y) * n + x) * 4 + c] * 255 for c in range(3)]
                 for x in range(n)] for y in range(n)]


def jittered(side, spacing, seed, jitter=.45):
    """One point in each cell of a grid, each with its own random stream."""
    n = int(round(side / spacing))
    step = side / n
    for j in range(n):
        for i in range(n):
            rng = random.Random(f"{seed} {i} {j}")
            yield ((i + .5 + rng.uniform(-jitter, jitter)) * step,
                   (j + .5 + rng.uniform(-jitter, jitter)) * step, rng)


def scatter(scene, spacing, seed, tones, radius, z=0.0, flat=.55,
            weights=None):
    for x, y, rng in jittered(scene.side, spacing, seed):
        scene.pebble(rng.choices(tones, weights)[0], rng, x, y, z,
                     rng.uniform(*radius), flat)


def wiggle(rng, start, heading, length, step=.8, bend=.6):
    points = [start]
    for _ in range(int(length / step)):
        x, y = points[-1]
        a = heading + rng.uniform(-bend, bend)
        points.append((x + math.cos(a) * step, y + math.sin(a) * step))
    return points


# ------------------------------------------------------------- the grounds

def dirt(s):
    m = Material(s.side)
    colour = m.mix(m.ramp(m.noise(7, 4), .35, .65), linear("6e5940"),
                   linear("5f4a34"))
    s.plane(m.done(colour, m.noise(2.5, 4, 5), 1.2))
    clods = [plain(s.side, c, grain=.4) for c in ("6b553c", "7a6448", "57432e")]
    scatter(s, 2.6, "clod", clods, (.4, 1.1), flat=.45)
    stones = [plain(s.side, c, grain=.5) for c in ("83735d", "8b7c66", "6a5a46")]
    for x, y, rng in jittered(s.side, 6.0, "stone", .5):
        if rng.random() < .5:
            s.pebble(rng.choice(stones), rng, x, y, .2,
                     .4 + 1.3 * rng.random() ** 2, .6)


def gravel(s):
    s.plane(plain(s.side, "544e44", grain=.7), -.6)
    tones = [plain(s.side, c, grain=.4, feature=1.2) for c in
             ("969188", "7e786e", "a69d8c", "66615a", "8a7765")]
    scatter(s, 2.0, "under", tones, (.7, 1.3), -.3, .6)
    scatter(s, 3.1, "over", tones, (1.0, 1.9), .25, .6)


def grass(s):
    m = Material(s.side)
    colour = m.mix(m.ramp(m.noise(4, 3), .35, .65), linear("4a3a26"),
                   linear("33361c"))
    s.plane(m.done(colour, m.noise(1.5, 3, 9), 1.0))
    tones = [plain(s.side, c, .75, .35, 3) for c in
             ("4f6629", "5f7533", "42571f", "7c7a42")]
    for layer in ("low", "high"):
        for x, y, rng in jittered(s.side, 2.0, layer, .5):
            tone = rng.choices(tones, (4, 3, 3, .8))[0]
            for _ in range(2):
                a = rng.uniform(0, 2 * math.pi)
                length, half = rng.uniform(2.0, 3.8), rng.uniform(.3, .48)
                dx, dy = math.cos(a), math.sin(a)
                top = rng.uniform(.7, 2.2)
                for px, py in s.wrapped(x, y, length):
                    mid = (px + dx * length * .45, py + dy * length * .45)
                    s.add(tone, [
                        (px, py, 0),
                        (mid[0] + dy * half, mid[1] - dx * half, top * .75),
                        (px + dx * length, py + dy * length, top),
                        (mid[0] - dy * half, mid[1] + dx * half, top * .6)],
                        [[0, 1, 2], [0, 2, 3]])


def sand(s):
    m = Material(s.side)
    # Ripples: whole numbers of waves across the picture, bent by noise.
    phase = m.math("MULTIPLY", m.math("ADD", m.math("MULTIPLY", m.x, 4.0),
                                      m.math("MULTIPLY", m.y, 15.0)),
                   2 * math.pi / s.side)
    phase = m.math("ADD", phase, m.math("MULTIPLY", m.noise(17, 2), 9.0))
    height = m.math("ADD", m.math("MULTIPLY", m.math("SINE", phase), .28),
                    m.math("MULTIPLY", m.noise(2, 3, 4), .5))
    colour = m.mix(m.ramp(m.noise(5, 3, 8), .35, .65), linear("b7a17b"),
                   linear("a8916c"))
    s.plane(m.done(colour, height, 1.0))
    grains = [plain(s.side, c) for c in ("c8b794", "8d7755", "a99470")]
    scatter(s, 1.7, "grain", grains, (.25, .55), 0, .5)
    stones = [plain(s.side, c, grain=.4) for c in ("cfc3a8", "8a7a62")]
    scatter(s, 11.0, "shell", stones, (.6, 1.1), .1, .5)


def mud(s):
    m = Material(s.side, .65)
    colour = m.mix(m.ramp(m.noise(8, 4), .35, .65), linear("4c3c2c"),
                   linear("3c2f23"))
    s.plane(m.done(colour, m.noise(4, 4, 3), 2.2))
    clods = [plain(s.side, c, .6, .4) for c in ("503f2e", "3f3124", "5c4a36")]
    scatter(s, 3.2, "clod", clods, (.5, 1.3), flat=.4)
    wet = plain(s.side, "44372a", .12)
    rim = plain(s.side, "55432f", .45, .3)
    for x, y, rng in jittered(s.side, 20.0, "pool", .5):
        if rng.random() < .6:
            r = 1.0 + 3.2 * rng.random() ** 1.5
            phase, turn = rng.uniform(0, 6.3), rng.uniform(0, 3.1)
            c, d = math.cos(turn), math.sin(turn)
            edge = []
            for i in range(18):
                a = i * math.pi / 9
                k = r * (1 + .25 * math.sin(2 * a + phase) +
                         .15 * math.sin(3 * a) + rng.uniform(-.1, .1))
                u, v = 1.25 * k * math.cos(a), .8 * k * math.sin(a)
                edge.append((c * u - d * v, d * u + c * v))
            z = .55 + rng.uniform(0, .05)  # overlaps must not be coplanar
            for px, py in s.wrapped(x, y, r * 2.5):
                for material, grow, lift in ((rim, 1.3, z - .1), (wet, 1, z)):
                    s.add(material, [(px + grow * u, py + grow * v, lift)
                                     for u, v in edge], [list(range(18))])


def water(s):
    m = Material(s.side, .6)
    swell = m.math("ADD", m.noise(10, 2), m.math(
        "MULTIPLY", m.noise(4, 2, 17), .5))
    colour = m.mix(m.ramp(swell, .55, .95), linear("2f4a52"),
                   linear("48666e"))
    crest = m.ramp(m.noise(5.5, 3, 41), .55, .72, 0, .55)
    colour = m.mix(crest, colour, linear("71898e"))
    s.plane(m.done(colour, swell, 1.3))


def ice(s):
    m = Material(s.side, .35)
    colour = m.mix(m.ramp(m.noise(9, 4), .35, .65), linear("9fb4bf"),
                   linear("bccbd2"))
    colour = m.mix(m.ramp(m.noise(2, 4, 23, .7), .5, .7, 0, .7), colour,
                   linear("d9e2e5"))
    s.plane(m.done(colour, m.noise(6, 3, 5), .5))
    frost = plain(s.side, "f2f7f8", .6)
    deep = plain(s.side, "7d96a3", .3)
    for x, y, rng in jittered(s.side, 9.0, "scratch"):
        s.ribbon(frost, wiggle(rng, (x, y), .5 + rng.uniform(-.5, .5),
                               rng.uniform(3, 8), bend=.12), .5, .02)
    for x, y, rng in jittered(s.side, 27.0, "crack"):
        a = rng.uniform(0, 6.3)
        line = wiggle(rng, (x, y), a, rng.uniform(5, 9))
        s.ribbon(deep, line, .55, .03)
        s.ribbon(deep, wiggle(rng, line[len(line) // 2], a + 1.2, 3), .4, .03)


NATURAL = (dirt, gravel, grass, sand, mud, water, ice)


# ------------------------------------------------------- asphalt and paving

BAND = 3.0  # world px along a piece's border that all pieces share


def asphalt_piece(i):
    s = Scene(PIECE, 64)
    north, east = i & 1, i >> 1 & 1
    south, west = i >> 2 & 1, i >> 3 & 1
    m = Material(PIECE)
    # 0 along the border, 1 inside: which of the two matrix noises shows.
    u = m.math("FLOORED_MODULO", m.x, PIECE)
    v = m.math("FLOORED_MODULO", m.y, PIECE)
    edge = m.math("MINIMUM",
                  m.math("MINIMUM", u, m.math("SUBTRACT", PIECE, u)),
                  m.math("MINIMUM", v, m.math("SUBTRACT", PIECE, v)))
    inner = m.ramp(edge, BAND, BAND + 5)
    tones = []
    for offset in (0.0, 13.0 * (i + 1)):
        tones.append(m.mix(m.ramp(m.noise(6, 4, offset), .35, .65),
                           linear("494745"), linear("58554e")))
    bumps = [m.noise(2, 3), m.noise(2, 3, 13.0 * (i + 1))]
    bump = m.math("ADD", bumps[0], m.math(
        "MULTIPLY", m.math("SUBTRACT", bumps[1], bumps[0]), inner))
    s.plane(m.done(m.mix(inner, *tones), bump, .8))
    grains = [plain(PIECE, c) for c in
              ("8f8c84", "69665f", "4f4c49", "302d2b")]
    for spacing, radius, z, name in ((1.25, (.38, .7), 0.0, "fine"),
                                     (3.2, (.7, 1.05), .1, "coarse")):
        # The band's grains come from the shared seed, the rest from
        # the piece's own.
        points = [(x, y, rng) for seed, shared in
                  ((name, True), (f"{name} {i}", False))
                  for x, y, rng in jittered(PIECE, spacing, seed)
                  if (min(x, PIECE - x, y, PIECE - y) < BAND) == shared]
        for x, y, rng in points:
            tone = rng.choices(grains, (1.5, 4, 2.5, 1.5))[0]
            s.pebble(tone, rng, x, y, z, rng.uniform(*radius), .42)
    # A short hairline over each edge of colour 1. Both pieces that share the
    # edge draw the same one and each shows its own half.
    crack = plain(PIECE, "38383b")
    mid = PIECE / 2
    across = wiggle(random.Random("h"), (mid - 2, -4), 1.25, 8)
    along = wiggle(random.Random("v"), (-3.5, mid - 1.5), .4, 7)
    for on, lift in ((south, 0), (north, PIECE)):
        if on:
            s.ribbon(crack, [(x, y + lift) for x, y in across], .45, .5, False)
    for on, shift in ((west, 0), (east, PIECE)):
        if on:
            s.ribbon(crack, [(x + shift, y) for x, y in along], .4, .5, False)
    return s.render()


def asphalt_wang():
    pieces = [asphalt_piece(i) for i in range(16)]
    # One border row for each horizontal colour and one column for each
    # vertical colour, so that equal colours match texel for texel.
    rows = [list(pieces[0][0]), list(pieces[5][0])]
    cols = [[r[0] for r in pieces[0]], [r[0] for r in pieces[10]]]
    corner = rows[0][0]
    for line in rows + cols:
        line[0] = line[-1] = corner
    for i, piece in enumerate(pieces):
        piece[0] = list(rows[i & 1])
        piece[-1] = list(rows[i >> 2 & 1])
        for y, row in enumerate(piece):
            row[-1] = cols[i >> 1 & 1][y]
            row[0] = cols[i >> 3 & 1][y]
    return [sum((pieces[4 * j + i][y] for i in range(4)), [])
            for j in range(4) for y in range(64)]


def slab(s, material, left, bottom, size, top, chamfer):
    verts = []
    for inset, z in ((0, -.5), (0, top - chamfer), (chamfer, top)):
        a, b = left + inset, bottom + inset
        c, d = left + size - inset, bottom + size - inset
        verts += [(a, b, z), (c, b, z), (c, d, z), (a, d, z)]
    faces = [[k + i, k + (i + 1) % 4, k + 4 + (i + 1) % 4, k + 4 + i]
             for k in (0, 4) for i in range(4)]
    s.add(material, verts, faces + [[8, 9, 10, 11]])


def paving_piece(variant):
    """Slabs of 20 world px; the variants differ by marks inside them."""
    s = Scene(PIECE, 64)
    s.plane(plain(PIECE, "4a453b", grain=.6, feature=2), 0)
    slabs = []
    for n, (a, b) in enumerate((("a6a095", "99958b"), ("9e998f", "908c83"),
                                ("9b978e", "a19c90"), ("a8a296", "959087"))):
        m = Material(PIECE, .85)
        shift = 23 * variant
        shade = random.Random(f"slab {variant} {n}").uniform(.93, 1.07)
        colour = m.mix(m.ramp(m.noise(7, 4, n * 5 + shift), .35, .65), *(
            tuple(v * shade for v in linear(c)[:3]) + (1,) for c in (a, b)))
        colour = m.mix(m.ramp(m.noise(1.4, 2, 31 + shift), .5, .68, 0, .6), colour,
                       linear("5f5b54"))
        colour = m.mix(m.ramp(m.noise(1.2, 1, 57 + shift), .55, .7, 0, .55), colour,
                       linear("d3cdc0"))
        slabs.append(m.done(colour, m.noise(2, 3, 71 + shift), .5))
    for j in (-1, 0, 1, 2):
        for i in (-1, 0, 1, 2):
            slab(s, slabs[(i % 2) + 2 * (j % 2)], i * 20 + .5, j * 20 + .5,
                 19.0, 1.1, .45)
    rng = random.Random(f"paving {variant}")
    dark = plain(PIECE, "57534a")
    for _ in range(5):  # gum and grit
        s.pebble(dark, rng, rng.uniform(5, 35), rng.uniform(5, 35), 1.1,
                 rng.uniform(.3, .65), .2)
    if variant == 1:  # a cracked corner
        s.ribbon(dark, wiggle(rng, (23, 27), -.5, 9), .5, 1.13)
    elif variant == 2:  # a short crack
        s.ribbon(dark, wiggle(rng, (6, 8), .9, 6), .4, 1.13)
    elif variant == 3:  # dry leaves
        leaf = plain(PIECE, "77633c")
        for _ in range(4):
            s.pebble(leaf, rng, rng.uniform(24, 34), rng.uniform(6, 16), 1.25,
                     rng.uniform(.6, .95), .25)
    return s.render()


def paving():
    strip = [paving_piece(v) for v in range(4)]
    ring = (0, 1, 62, 63)
    for piece in strip[1:]:
        for y in range(64):
            for x in range(64):
                if x in ring or y in ring:
                    piece[y][x] = strip[0][y][x]
    return [sum((piece[y] for piece in strip), []) for y in range(64)]


def detail():
    """Grey grain of mean 128, without a light direction."""
    n = 256
    rng = random.Random("detail")
    total = [0.0] * (n * n)
    for cell, weight in ((1, .75), (2, .55), (4, .35)):
        m = n // cell
        grid = [rng.gauss(0, 1) for _ in range(m * m)]
        for y in range(n):
            fy, y0 = y % cell / cell, y // cell
            for x in range(n):
                fx, x0 = x % cell / cell, x // cell
                x1, y1 = (x0 + 1) % m, (y0 + 1) % m
                top = grid[y0 * m + x0] * (1 - fx) + grid[y0 * m + x1] * fx
                low = grid[y1 * m + x0] * (1 - fx) + grid[y1 * m + x1] * fx
                total[y * n + x] += weight * (top * (1 - fy) + low * fy)
    mean = sum(total) / len(total)
    spread = (sum((v - mean) ** 2 for v in total) / len(total)) ** .5
    return [[min(max(round(128 + 8.0 * (total[y * n + x] - mean) / spread), 0),
                 255) for x in range(n)] for y in range(n)]


# ----------------------------------------------------------------- output

def grade(rows, target):
    """Scales each channel so the picture's mean is the target."""
    count = len(rows) * len(rows[0])
    gains = [target[c] / (sum(p[c] for row in rows for p in row) / count)
             for c in range(3)]
    return [[[min(round(p[c] * gains[c]), 255) for c in range(3)] for p in row]
            for row in rows]


def write_png(path, rows):
    """8 bits, RGB or grey, as the pictures it replaces."""
    grey = isinstance(rows[0][0], int)
    data = b"".join(b"\0" + bytes(row if grey else [v for p in row for v in p])
                    for row in rows)

    def chunk(kind, body):
        return (struct.pack(">I", len(body)) + kind + body +
                struct.pack(">I", zlib.crc32(kind + body)))

    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(
            ">IIBBBBB", len(rows[0]), len(rows), 8, 0 if grey else 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(data, 9)) + chunk(b"IEND", b""))


def natural(paint):
    s = Scene(160.0, 256)
    paint(s)
    return s.render()


def main(out, names):
    os.makedirs(out, exist_ok=True)
    makers = {f.__name__: (lambda f=f: natural(f)) for f in NATURAL}
    makers.update(asphalt_wang=asphalt_wang, paving=paving, detail=detail)
    for name in names or makers:
        rows = makers[name]()
        if name in MEANS:
            rows = grade(rows, MEANS[name])
        write_png(os.path.join(out, name + ".png"), rows)
        print("wrote", name, len(rows[0]), len(rows))


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if not args:
        sys.exit(__doc__)
    main(os.path.abspath(args[0]), args[1:])
