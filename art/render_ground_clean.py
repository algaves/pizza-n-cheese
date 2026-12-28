"""Renders the ground pictures of assets/ground/, all of them original.

    blender -b --factory-startup -P art/render_ground_clean.py -- OUT_DIR [NAME...]

Blender 4.3, Cycles, no numpy. Every picture is real geometry and materials seen
from straight above, under one soft sun from the north west, 40 degrees from the
vertical. NAME is any of the file names without ".png"; all by default.

The style is that of the buildings and the vehicles: clean surfaces, fat rounded
shapes, few tones, no grain. 64 texels are 40 world px, and lengths below are in
world px. Nothing may be rotated or flipped, and every picture repeats:
scattered things are copied across the edges and the noise lives on a torus, so
a picture wraps without blending. The pictures that are sampled in a road's own
coordinates (planks, joint, railing) are lit from overhead, since they turn.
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

PIECE = 40.0
TAU = 2 * math.pi
REACH = 8.0  # geometry beyond the picture, for shadows
SAMPLES = 256

# Mean sRGB colour of each picture. Told apart by hue and value, not by grain.
MEANS = {
    "asphalt_wang": (92, 96, 104), "paving": (182, 170, 149),
    "concrete": (158, 156, 150), "quay": (143, 148, 150),
    "grass": (106, 134, 70), "meadow": (136, 148, 80),
    "fairway": (98, 139, 78), "green": (134, 172, 92),
    "dirt": (152, 117, 84), "mud": (98, 73, 56), "gravel": (138, 134, 130),
    "sand": (222, 194, 142), "sand_wet": (183, 151, 107),
    "bunker": (236, 220, 186), "water": (72, 140, 158),
    "sea": (36, 92, 122), "shallows": (96, 178, 176),
    "ice": (194, 219, 231), "wheat": (201, 168, 102), "crop": (84, 124, 62),
    "planks": (166, 124, 86),
    "paving_promenade": (205, 195, 174), "paving_brick": (178, 149, 129),
    "paving_stone": (166, 169, 170),
}
# Contrast kept about the mean, for grounds made of many small things.
CALM = {"wheat": .55, "gravel": .72, "crop": .72, "meadow": .7, "grass": .85}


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


# ----------------------------------------------------------------- geometry

def ball():
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=2, radius=1)
    bm.verts.ensure_lookup_table()
    shape = ([tuple(v.co) for v in bm.verts],
             [[v.index for v in f.verts] for f in bm.faces])
    bm.free()
    return shape


class Scene:
    """A square of `side` px, `texels` wide, gathered then rendered."""

    def __init__(self, side=160.0, texels=256, overhead=False):
        self.side, self.texels, self.overhead = side, texels, overhead
        bpy.ops.wm.read_factory_settings(use_empty=True)
        self.batches = {}
        self.ball = ball()

    def add(self, material, verts, faces):
        batch = self.batches.setdefault(material.name, (material, [], []))
        base = len(batch[1])
        batch[1].extend(verts)
        batch[2].extend([base + i for i in face] for face in faces)

    def wrapped(self, x, y, reach):
        s = self.side
        for dx in (-s, 0, s):
            for dy in (-s, 0, s):
                if (-REACH - reach <= x + dx <= s + REACH + reach and
                        -REACH - reach <= y + dy <= s + REACH + reach):
                    yield x + dx, y + dy

    def blob(self, material, x, y, z, size, turn=0.0, dent=0.0, rng=None,
             wrap=True):
        """A smooth ellipsoid of half sizes `size`, a little uneven."""
        verts, faces = self.ball
        c, s = math.cos(turn), math.sin(turn)
        push = [(rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(0, TAU))
                for _ in range(3)] if dent else []
        shape = []
        for u, v, w in verts:
            k = 1 + sum(dent * math.sin(2 * (a * u + b * v) + p)
                        for a, b, p in push)
            u, v, w = u * k * size[0], v * k * size[1], w * size[2]
            shape.append((c * u - s * v, s * u + c * v, w))
        places = (self.wrapped(x, y, max(size)) if wrap else [(x, y)])
        for px, py in places:
            self.add(material, [(px + u, py + v, z + w) for u, v, w in shape],
                     faces)

    def rounded(self, material, left, low, wide, high, top, radius, bevel,
                foot=-1.0):
        """A slab with round corners and a soft edge."""
        def ring(inset, z):
            r = max(radius - inset, .05)
            points = []
            for cx, cy, start in ((left + wide - inset - r, low + high - inset - r, 0),
                                  (left + inset + r, low + high - inset - r, 1),
                                  (left + inset + r, low + inset + r, 2),
                                  (left + wide - inset - r, low + inset + r, 3)):
                for i in range(7):
                    a = (start + i / 6) * math.pi / 2
                    points.append((cx + r * math.cos(a), cy + r * math.sin(a), z))
            return points
        verts = ring(0, foot)
        steps = 5
        for i in range(steps + 1):  # a quarter of a circle
            a = i / steps * math.pi / 2
            verts += ring(bevel * (1 - math.cos(a)), top - bevel * (1 - math.sin(a)))
        verts += ring(bevel + .3, top)
        n, rows = 28, steps + 3
        faces = [[j * n + i, j * n + (i + 1) % n, (j + 1) * n + (i + 1) % n,
                  (j + 1) * n + i] for j in range(rows - 1) for i in range(n)]
        self.add(material, verts, faces + [[(rows - 1) * n + i for i in range(n)]])

    def ribbon(self, material, points, width, z, wrap=True):
        """A line with round ends that tapers a little."""
        sides, n = [], len(points)
        for i, (x, y) in enumerate(points):
            ax, ay = points[max(i - 1, 0)]
            bx, by = points[min(i + 1, n - 1)]
            length = math.hypot(bx - ax, by - ay) or 1.0
            half = width / 2 * math.sqrt(max(1 - (2 * i / (n - 1) - 1) ** 4, 0))
            nx, ny = -(by - ay) / length * half, (bx - ax) / length * half
            sides += [(x + nx, y + ny), (x - nx, y - ny)]
        faces = [[2 * i + 1, 2 * i + 3, 2 * i + 2, 2 * i] for i in range(n - 1)]
        mx, my = points[n // 2]
        reach = max(math.hypot(x - mx, y - my) for x, y in points) + width
        for px, py in (self.wrapped(mx, my, reach) if wrap else [(mx, my)]):
            self.add(material, [(x + px - mx, y + py - my, z) for x, y in sides],
                     faces)

    def plane(self, material, z=0.0):
        a, b = -REACH * 3, self.side + REACH * 3
        self.add(material, [(a, a, z), (b, a, z), (b, b, z), (a, b, z)],
                 [[0, 1, 2, 3]])

    def render(self):
        """Rows of [r, g, b] from north to south, 0 to 255."""
        scene = bpy.context.scene
        for material, verts, faces in self.batches.values():
            mesh = bpy.data.meshes.new("g")
            mesh.from_pydata(verts, [], faces)
            mesh.materials.append(material)
            mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
            scene.collection.objects.link(bpy.data.objects.new("g", mesh))
        camera = bpy.data.cameras.new("c")
        camera.type, camera.ortho_scale = "ORTHO", self.side
        holder = bpy.data.objects.new("c", camera)
        holder.location = (self.side / 2, self.side / 2, 500)
        scene.collection.objects.link(holder)
        scene.camera = holder
        sun = bpy.data.lights.new("s", "SUN")
        sun.energy, sun.color = 1.9 if self.overhead else 2.7, (1, .95, .86)
        sun.angle = math.radians(14)
        lamp = bpy.data.objects.new("s", sun)
        scene.collection.objects.link(lamp)
        tilt = math.radians(40)
        side = math.sin(tilt) / 2 ** .5
        way = (0, 0, 1) if self.overhead else (-side, side, math.cos(tilt))
        lamp.rotation_euler = Vector(way).to_track_quat("Z", "Y").to_euler()
        world = bpy.data.worlds.new("w")
        world.use_nodes = True
        sky = next(n for n in world.node_tree.nodes if n.type == "BACKGROUND")
        sky.inputs[0].default_value = (.62, .72, .92, 1)
        sky.inputs[1].default_value = .7
        scene.world = world
        scene.render.engine = "CYCLES"
        scene.render.threads_mode, scene.render.threads = "FIXED", 4
        scene.cycles.samples = SAMPLES
        scene.cycles.use_denoising = False
        scene.cycles.filter_width = 1.6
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


def flat(side, code, rough=.6):
    m = Material(side, rough)
    return m.done(linear(code))


def soft(side, a, b, feature, rough=.8, offset=0.0, low=.36, high=.64,
         height=None, distance=1.0):
    """Two close tones in wide clouds with soft borders."""
    m = Material(side, rough)
    colour = m.mix(m.ramp(m.noise(feature, 1, offset), low, high), linear(a),
                   linear(b))
    return m.done(colour, height(m) if height else None, distance)


def waves(m, east, south, bend, seed, size):
    phase = m.math("ADD", m.math("MULTIPLY", m.x, east * TAU / m.side),
                   m.math("MULTIPLY", m.y, south * TAU / m.side))
    phase = m.math("ADD", phase, m.math("MULTIPLY", m.noise(size, 1, seed), bend))
    return m.math("SINE", phase)


def arc(rng, x, y, heading, length, bend, n=12):
    """A smooth curve from (x, y)."""
    points, turn = [(x, y)], rng.uniform(-bend, bend)
    for _ in range(n):
        heading += turn / n
        x += math.cos(heading) * length / n
        y += math.sin(heading) * length / n
        points.append((x, y))
    return points


def tuft(s, tones, rng, x, y, blades, length, half, lift):
    """Fat blades that fan out from one root, the middle ones longer."""
    turn = rng.uniform(0, TAU)
    for i in range(blades):
        out = 2 * i / (blades - 1) - 1
        a = turn + out * 1.25 + rng.uniform(-.12, .12)
        size = length * (1.2 - .45 * abs(out)) * rng.uniform(.85, 1.1)
        s.blob(rng.choice(tones), x + math.cos(a) * size * .5,
               y + math.sin(a) * size * .5, lift * rng.uniform(.6, 1),
               (size * .55, half, half * .7), a)


# --------------------------------------------------------------- the grounds

def grass(s):
    s.plane(soft(s.side, "69853f", "728f46", 17, height=lambda m: m.noise(9, 1, 4),
                 distance=1.6))
    tones = [flat(s.side, c, .55) for c in ("7a9a4a", "82a251", "6c8c42")]
    for x, y, rng in jittered(s.side, 8.0, "tuft", .42):
        if rng.random() < .72:
            tuft(s, tones, rng, x, y, rng.randint(3, 5), rng.uniform(2.2, 3.4),
                 .66, .3)


def meadow(s):
    s.plane(soft(s.side, "87904a", "959b52", 15, height=lambda m: m.noise(8, 1, 4),
                 distance=1.8))
    tones = [flat(s.side, c, .55) for c in ("9da85a", "a8ae60", "8a9a50", "b0a862")]
    for x, y, rng in jittered(s.side, 7.0, "tuft", .45):
        if rng.random() < .8:
            tuft(s, tones, rng, x, y, rng.randint(3, 5), rng.uniform(2.6, 3.9),
                 .66, .5)
    petals = [flat(s.side, c, .5) for c in ("efe6d0", "e6bd58", "d98a72")]
    heart = flat(s.side, "d9a23a")
    for x, y, rng in jittered(s.side, 22.9, "flower", .45):
        if rng.random() < .34:
            tone = rng.choices(petals, (4, 3, 1))[0]
            for _ in range(rng.choice((1, 1, 2))):
                px, py = x + rng.uniform(-3.5, 3.5), y + rng.uniform(-3.5, 3.5)
                for i in range(5):
                    a = i * TAU / 5
                    s.blob(tone, px + .75 * math.cos(a), py + .75 * math.sin(a),
                           2.0, (.62, .62, .35))
                s.blob(heart, px, py, 2.3, (.5, .5, .3))


def fairway(s):
    s.plane(soft(s.side, "5e9148", "659a4e", 14, height=lambda m: m.noise(7, 1, 4),
                 distance=.9))
    tones = [flat(s.side, c, .6) for c in ("6ca355", "71a75a")]
    for x, y, rng in jittered(s.side, 6.0, "tuft", .45):
        if rng.random() < .55:
            tuft(s, tones, rng, x, y, 3, 1.5, .5, .15)


def green(s):
    s.plane(soft(s.side, "88b05c", "8fb763", 13, height=lambda m: m.noise(6, 1, 4),
                 distance=.5))


def dirt(s):
    s.plane(soft(s.side, "96704d", "a57d57", 13, height=lambda m: m.noise(9, 2, 5),
                 distance=3.2))
    lumps = [flat(s.side, c, .85) for c in ("a67e58", "b08860", "966e4a")]
    for x, y, rng in jittered(s.side, 9.0, "lump", .45):
        r = rng.uniform(1.0, 2.6)
        s.blob(rng.choice(lumps), x, y, -.15, (r * 1.25, r, r * .4),
               rng.uniform(0, 3), .06, rng)
    stones = [flat(s.side, c, .55) for c in ("c0a282", "ad9478")]
    for x, y, rng in jittered(s.side, 18.0, "stone", .45):
        if rng.random() < .6:
            r = rng.uniform(.9, 1.6)
            s.blob(rng.choice(stones), x, y, .3, (r * 1.2, r, r * .6),
                   rng.uniform(0, 3), .06, rng)


def gravel(s):
    s.plane(flat(s.side, "7d7873", .9), -.9)
    tones = [flat(s.side, c, .5) for c in ("a5a099", "98948e", "aea798", "8d8b89",
                                           "a4968a")]
    for spacing, z, size, seed in ((3.0, -.6, (1.4, 1.9), "under"),
                                   (4.0, .15, (1.7, 2.4), "over")):
        for x, y, rng in jittered(s.side, spacing, seed, .36):
            r = rng.uniform(*size)
            s.blob(rng.choices(tones, (4, 4, 2, 2, 1))[0], x, y, z,
                   (r * 1.18, r * .92, r * .6), rng.uniform(0, 3), .05, rng)


def sand(s):
    def ripples(m):
        away = m.ramp(m.noise(24, 1, 60), .38, .62)
        return m.math("ADD", m.math("MULTIPLY", m.math(
            "MULTIPLY", waves(m, 5, 17, 12, 5, 30), away), .42),
            m.math("MULTIPLY", m.noise(14, 1, 4), 1.2))
    s.plane(soft(s.side, "d9bb83", "e2c791", 16, .85, 8, height=ripples))
    shells = [flat(s.side, c, .45) for c in ("f0e2c4", "caa46e")]
    for x, y, rng in jittered(s.side, 27.0, "shell", .45):
        if rng.random() < .7:
            r = rng.uniform(.7, 1.1)
            s.blob(rng.choice(shells), x, y, .1, (r * 1.2, r, r * .5),
                   rng.uniform(0, 3))


def sand_wet(s):
    def ripples(m):
        return m.math("ADD", m.math("MULTIPLY", waves(m, 3, 13, 9, 5, 26), .20),
                      m.math("MULTIPLY", m.noise(14, 1, 4), .9))
    s.plane(soft(s.side, "ad8b5e", "b8976a", 16, .42, 8, height=ripples))


def bunker(s):
    def rake(m):
        return m.math("ADD", m.math("MULTIPLY", waves(m, 8, 26, 14, 5, 30), .22),
                      m.math("MULTIPLY", m.noise(14, 1, 4), 1.2))
    s.plane(soft(s.side, "eadab6", "f0e3c4", 16, .85, 8, height=rake))


def mud(s):
    s.plane(soft(s.side, "5f4634", "6c513d", 13, .5, height=lambda m: m.noise(9, 2, 3),
                 distance=4.0))
    lumps = [flat(s.side, c, .5) for c in ("6f5440", "775b45")]
    for x, y, rng in jittered(s.side, 10.0, "lump", .45):
        r = rng.uniform(1.4, 3.0)
        s.blob(rng.choice(lumps), x, y, -.2, (r * 1.3, r, r * .38),
               rng.uniform(0, 3), .06, rng)
    # Pools: a few flat drops that run together, with the sky in them.
    pool, rim = flat(s.side, "6f6660", .12), flat(s.side, "7a5e48", .4)
    for x, y, rng in jittered(s.side, 32.0, "pool", .4):
        if rng.random() < .62:
            turn = rng.uniform(0, TAU)
            for i in range(rng.randint(2, 4)):
                r = rng.uniform(2.0, 4.0) * (1 - .15 * i)
                px, py = x + 3.6 * i * math.cos(turn), y + 3.2 * i * math.sin(turn)
                turn += rng.uniform(-.5, .5)
                for tone, grow, z in ((rim, .55, .80), (pool, 0, .92)):
                    s.blob(tone, px, py, z + .003 * i,
                           (r * 1.3 + grow, r + grow, .06), turn)


def net(m, size, seed, wide):
    """Soft bright lines round wide cells, as light on a shallow bottom."""
    radius, turn = m.side / TAU, TAU / m.side
    a, b = m.math("MULTIPLY", m.x, turn), m.math("MULTIPLY", m.y, turn)
    bend = [m.math("MULTIPLY", m.noise(size * .9, 1, seed + 5 + 9 * i), size * .9)
            for i in range(2)]
    a = m.math("ADD", a, m.math("MULTIPLY", bend[0], turn))
    b = m.math("ADD", b, m.math("MULTIPLY", bend[1], turn))
    join_ = m.node("ShaderNodeCombineXYZ")
    for socket, value in zip(join_.inputs, (
            m.math("COSINE", a), m.math("SINE", a), m.math("COSINE", b))):
        m.set(socket, m.math("MULTIPLY", value, radius))
    node = m.node("ShaderNodeTexVoronoi", voronoi_dimensions="4D",
                  feature="DISTANCE_TO_EDGE")
    m.set(node.inputs["Vector"], join_.outputs[0])
    m.set(node.inputs["W"], m.math("ADD", m.math(
        "MULTIPLY", m.math("SINE", b), radius), seed * 3.7))
    node.inputs["Scale"].default_value = 1 / size
    return m.ramp(node.outputs["Distance"], 0, wide, 1, 0)


def wet(s, tones, light, amount, size, wide, seed, tall):
    m = Material(s.side, .5)
    colour = m.mix(m.ramp(m.noise(size * 1.4, 1, seed), .34, .66),
                   linear(tones[0]), linear(tones[1]))
    lines = m.math("MULTIPLY", net(m, size, seed + 11, wide),
                   m.ramp(m.noise(size * 1.6, 1, seed + 29), .34, .66,
                          amount * .25, amount))
    colour = m.mix(lines, colour, linear(light))
    s.plane(m.done(colour, m.noise(size * .7, 1, seed + 3), tall))


def water(s):
    wet(s, ("478a9e", "5298ab"), "9fd0d6", .60, 15, .085, 20, 2.2)


def shallows(s):
    wet(s, ("5fb3b2", "70c0ba"), "c8ece0", .60, 13, .095, 50, 1.6)


def sea(s):
    """512 texels, 320 px: open water repeats it plainly."""
    m = Material(s.side, .5)
    swell = m.math("ADD", m.math("MULTIPLY", waves(m, 9, 13, 11, 3, 46), .5),
                   m.math("MULTIPLY", m.noise(16, 1, 17), 1.6))
    colour = m.mix(m.ramp(swell, .35, 1.3), linear("22587a"), linear("2c6a8b"))
    # Short round glints on the highest backs of the swell.
    crest = m.math("MULTIPLY", m.ramp(waves(m, 9, 13, 11, 3, 46), .86, .99),
                   m.ramp(m.noise(15, 1, 77), .54, .68, 0, .42))
    s.plane(m.done(m.mix(crest, colour, linear("7fb6c8")), swell, 2.0))


def ice(s):
    s.plane(soft(s.side, "b6d3e2", "cbe2ec", 18, .22,
                 height=lambda m: m.noise(16, 1, 5), distance=1.6))
    frost, deep = flat(s.side, "dceef5", .4), flat(s.side, "a6c8da", .3)
    for x, y, rng in jittered(s.side, 20.0, "scratch"):
        if rng.random() < .8:
            s.ribbon(frost, arc(rng, x, y, .6 + rng.uniform(-.5, .5),
                                rng.uniform(7, 14), .5), .85, .02)
    for x, y, rng in jittered(s.side, 53.4, "crack"):
        a = rng.uniform(0, TAU)
        line = arc(rng, x, y, a, rng.uniform(16, 24), 1.0)
        s.ribbon(deep, line, 1.0, .03)
        s.ribbon(deep, arc(rng, *line[6], a + .8, 8, .4), .8, .03)


def wheat(s):
    s.plane(flat(s.side, "b98f45", .9), -.4)
    straw = [flat(s.side, c, .6) for c in ("e0b965", "e8c474", "d6ac56")]
    for layer in range(2):
        for x, y, rng in jittered(s.side, 3.2, f"ear {layer}", .4):
            size = rng.uniform(1.7, 2.3)
            s.blob(rng.choice(straw), x, y, layer * .8, (size, .8, .7),
                   rng.gauss(.35, .3))


def crop(s):
    s.plane(flat(s.side, "4a6a34", .9), -.8)
    leaves = [flat(s.side, c, .42) for c in ("5a9343", "68a24d", "4f8539")]
    for x, y, rng in jittered(s.side, 6.4, "tuft", .3):
        turn = rng.uniform(0, TAU)
        for i in range(7):  # basil: broad cupped leaves, the small ones on top
            a, big = turn + i * 2.4, 1.75 - .12 * i
            far = 2.2 - .28 * i
            s.blob(leaves[(i + int(turn * 3)) % 3], x + far * math.cos(a),
                   y + far * math.sin(a), .3 * i, (big, big * .68, .5), a)


def concrete(s):
    s.plane(soft(s.side, "98958e", "a29f97", 18, .8, height=lambda m: m.noise(16, 1, 7),
                 distance=.8))
    pit = flat(s.side, "8b8881", .9)
    for x, y, rng in jittered(s.side, 13.0, "pit", .45):
        if rng.random() < .5:
            r = rng.uniform(.6, 1.0)
            s.blob(pit, x, y, -.05, (r * 1.2, r, .15), rng.uniform(0, 3))


NATURAL = (dirt, gravel, grass, sand, mud, water, ice, shallows, sand_wet, bunker,
           meadow, fairway, green, wheat, crop, concrete)


# ------------------------------------------------------- asphalt and paving

BAND = 4.0  # px along a piece's border whose stones two pieces share


def asphalt_piece(i):
    """Smooth, with few round stones showing. An edge's colour tells which
    stones lie over it, so nothing marks the grid."""
    s = Scene(PIECE, 64)
    s.plane(flat(PIECE, "5c5f69", .75))
    tones = [flat(PIECE, c, .6) for c in ("6a6d77", "646771", "545761")]
    def stone(rng, x, y):
        r = rng.uniform(.7, 1.25)
        s.blob(rng.choices(tones, (3, 4, 3))[0], x, y, -.12, (r * 1.2, r, .3),
               rng.uniform(0, 3), .05, rng, wrap=False)
    for x, y, rng in jittered(PIECE, 4.0, f"in {i}", .45):
        if min(x, PIECE - x, y, PIECE - y) > BAND and rng.random() < .6:
            stone(rng, x, y)
    for colour, name, place in (
            (i & 1, "h", lambda a, b: (a, PIECE + b)),
            (i >> 2 & 1, "h", lambda a, b: (a, b)),
            (i >> 1 & 1, "v", lambda a, b: (PIECE + b, a)),
            (i >> 3 & 1, "v", lambda a, b: (b, a))):
        rng = random.Random(f"{name} {colour}")
        for k in range(8):
            stone(rng, *place(6 + k * 4 + rng.uniform(-1.4, 1.4),
                              rng.uniform(-2.2, 2.2)))
    return s.render()


def asphalt_wang():
    pieces = [asphalt_piece(i) for i in range(16)]
    return [sum((pieces[4 * j + i][y] for i in range(4)), [])
            for j in range(4) for y in range(64)]


def paving_piece(variant):
    """Four slabs of 20 px. Variants 1 to 3 are rare: see the bake."""
    s = Scene(PIECE, 64)
    s.plane(flat(PIECE, "94866f", .95), 0)
    codes = (("bfb39c", "b8ac95"), ("b9ad97", "b2a690"),
             ("bcb09a", "b5a993"), ("c1b59f", "baae98"))
    tops = [soft(PIECE, *c, 9, .7, n * 5 + 23 * variant) for n, c in enumerate(codes)]
    for j in (-1, 0, 1, 2):
        for i in (-1, 0, 1, 2):
            s.rounded(tops[i % 2 + 2 * (j % 2)], i * 20 + .6, j * 20 + .6, 18.8,
                      18.8, 1.0, 2.2, .75)
    rng = random.Random(f"paving {variant}")
    if variant == 1:  # a worn corner, filled with sand
        s.blob(flat(PIECE, "a3957c", .9), 22.6, 22.8, .95, (3.6, 2.9, .12), .7,
               .05, rng, wrap=False)
    elif variant == 2:  # a healed crack
        s.ribbon(flat(PIECE, "998b74", .9), arc(rng, 3, 5, .75, 13, .5), .95, 1.02,
                 False)
    elif variant == 3:  # grass in the joint
        tones = [flat(PIECE, c, .55) for c in ("7f9c50", "8cab5a", "708d46")]
        for x, y, size in ((20, 21, 2.6), (22.6, 19.6, 1.7), (18.2, 18.6, 1.6)):
            tuft(s, tones, rng, x, y, 6, size, .62, 1.3)
    return s.render()


def quay_piece(variant):
    """One cast slab of 40 px with a lifting eye at each corner."""
    s = Scene(PIECE, 64)
    s.plane(flat(PIECE, "737778", .95), 0)
    top = soft(PIECE, "9a9fa0", "92979a", 13, .7, 31 * variant)
    for j in (-1, 0, 1):
        for i in (-1, 0, 1):
            s.rounded(top, i * 40 + .7, j * 40 + .7, 38.6, 38.6, 1.0, 3.2, .8)
    rim, iron = flat(PIECE, "7e8385", .8), flat(PIECE, "8d6a55", .45)
    for x in (6.0, 34.0):
        for y in (6.0, 34.0):
            s.blob(rim, x, y, .98, (1.7, 1.7, .1), wrap=False)
            s.blob(iron, x, y, 1.05, (.95, .95, .35), wrap=False)
    rng = random.Random(f"quay {variant}")
    if variant == 1:  # oil, long dry
        s.blob(flat(PIECE, "868b8d", .5), 22, 18, 1.0, (6.5, 4.5, .06), .5, .07,
               rng, wrap=False)
        s.blob(flat(PIECE, "868b8d", .5), 29, 23, 1.0, (1.8, 1.5, .06), wrap=False)
    elif variant == 2:
        s.ribbon(flat(PIECE, "7f8487", .9), arc(rng, 25, 9, .9, 13, .6), 1.0, 1.02,
                 False)
    elif variant == 3:  # a patch
        s.rounded(flat(PIECE, "a4a7a4", .7), 12, 13, 15, 11, 1.12, 2, .12)
    return s.render()


def join(strip):
    """All pieces take the first one's outer texels: joint, never slab."""
    for piece in strip[1:]:
        for y in range(64):
            for x in range(64):
                if x in (0, 63) or y in (0, 63):
                    piece[y][x] = strip[0][y][x]
    return beside(strip)


def beside(strip):
    return [sum((piece[y] for piece in strip), []) for y in range(64)]


def paving():
    return join([paving_piece(v) for v in range(4)])


def quay():
    return join([quay_piece(v) for v in range(4)])


# The other sidewalks have no marked pieces, only other clouds: there is nothing
# in them to know again. The bake gives each 20 px cell a shade of its own (each
# 40 px one for the stone), so there is always a joint between two cells.

def promenade_piece(variant):
    """Pale slabs of 20 px with a small round stone where four meet."""
    s = Scene(PIECE, 64)
    s.plane(flat(PIECE, "b3a68c", .9), 0)
    top = soft(PIECE, "d2c8b3", "cec3ad", 11, .5, 17 * variant)
    rim, inset = flat(PIECE, "b3a68c", .9), flat(PIECE, "bcc0b0", .5)
    for j in (-1, 0, 1, 2):
        for i in (-1, 0, 1, 2):
            s.rounded(top, i * 20 + .6, j * 20 + .6, 18.8, 18.8, 1.0, 2.6, .8)
            s.rounded(rim, i * 20 - 3.6, j * 20 - 3.6, 7.2, 7.2, 1.02, 3.6, .1)
            s.rounded(inset, i * 20 - 2.6, j * 20 - 2.6, 5.2, 5.2, 1.3, 2.6, .7)
    return s.render()


def brick_piece(variant):
    """Bricks of 10 * 5 px in pairs, each pair across the next."""
    s = Scene(PIECE, 64)
    s.plane(flat(PIECE, "a1836f", .95), 0)
    tones = [soft(PIECE, *c, 9, .55, 7 * n + 19 * variant) for n, c in enumerate(
        (("b89582", "b5917e"), ("b4907d", "b18c79"), ("bc9a87", "b99683")))]
    rng = random.Random(f"brick {variant}")
    kinds = [rng.randrange(3) for _ in range(32)]
    for j in range(-1, 5):
        for i in range(-1, 5):
            for k in range(2):
                tone = tones[kinds[(j % 4 * 4 + i % 4) * 2 + k]]
                x, y, wide, high = ((i * 10, j * 10 + 5 * k, 10, 5) if (i + j) % 2
                                    else (i * 10 + 5 * k, j * 10, 5, 10))
                s.rounded(tone, x + .45, y + .45, wide - .9, high - .9, 1.0, 1.1,
                          .6)
    return s.render()


def stone_piece(variant):
    """One large slab of 40 px with a broad soft edge."""
    s = Scene(PIECE, 64)
    s.plane(flat(PIECE, "7d8081", .95), 0)
    top = soft(PIECE, "b0b3b4", "acafb0", 15, .5, 29 * variant)
    for j in (-1, 0, 1):
        for i in (-1, 0, 1):
            s.rounded(top, i * 40 + .7, j * 40 + .7, 38.6, 38.6, 1.2, 4.0, 1.2)
    return s.render()


def paving_promenade():
    return join([promenade_piece(v) for v in range(4)])


def paving_brick():
    return join([brick_piece(v) for v in range(4)])


def paving_stone():
    return join([stone_piece(v) for v in range(4)])


def detail():
    """Grey of mean 128, almost flat: it only keeps wide tones from banding."""
    n, cell = 256, 8
    m, rng = n // cell, random.Random("calm")
    grid = [rng.gauss(0, 1.5) for _ in range(m * m)]
    def at(x, y):
        x0, y0, fx, fy = x // cell, y // cell, x % cell / cell, y % cell / cell
        fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
        g = lambda i, j: grid[(y0 + j) % m * m + (x0 + i) % m]
        return ((g(0, 0) * (1 - fx) + g(1, 0) * fx) * (1 - fy) +
                (g(0, 1) * (1 - fx) + g(1, 1) * fx) * fy)
    return [[round(128 + at(x, y)) for x in range(n)] for y in range(n)]


def foam():
    """Grey mask, 0 none to 255 thick: fat round bubbles, repeats plainly."""
    n = 256
    def web(cells, seed):
        rng, step = random.Random(seed), n / cells
        dots = [[(rng.uniform(.15, .85), rng.uniform(.15, .85))
                 for _ in range(cells)] for _ in range(cells)]
        rows = []
        for y in range(n):
            row = []
            for x in range(n):
                cx, cy, near = int(x / step), int(y / step), []
                for j in (-1, 0, 1):
                    for i in (-1, 0, 1):
                        u, v = dots[(cy + j) % cells][(cx + i) % cells]
                        near.append(math.hypot((cx + i + u) * step - x - .5,
                                               (cy + j + v) * step - y - .5) / step)
                near.sort()
                # Smooth where three walls meet, so the holes are round.
                row.append(min(near[1] - near[0], .5) - .30 * max(
                    .32 - (near[2] - near[0]), 0))
            rows.append(row)
        return rows
    big, small = web(12, "big"), web(26, "small")
    def ramp(v, a, b):
        v = min(max((v - a) / (b - a), 0), 1)
        return v * v * (3 - 2 * v)
    return [[round(255 * max(ramp(big[y][x], .34, .08),
                             .7 * ramp(small[y][x], .32, .06)))
             for x in range(n)] for y in range(n)]


# ----------------------------------------------- pictures that turn: no sun

def planks_piece(variant):
    """Four fat boards of 10 px, along x, that butt at the piece's sides."""
    s = Scene(PIECE, 64, True)
    s.plane(flat(PIECE, "5d4028", .95), -.5)
    nail = flat(PIECE, "6b4c33", .5)
    codes = ("b48860", "bc9068", "ab7f58", "b68c66", "a97b52")
    for i in range(-1, 5):
        rng = random.Random(f"board {variant} {i % 4}")
        code = rng.choice(codes)
        m = Material(PIECE, .65)
        base = linear(code)
        dark = tuple(v * .82 for v in base[:3]) + (1,)
        place = m.node("ShaderNodeCombineXYZ")
        m.set(place.inputs[0], m.math("ADD", m.math("DIVIDE", m.x, 26),
                                      rng.uniform(0, 90)))
        m.set(place.inputs[1], m.math("DIVIDE", m.y, 3.0))
        streak = m.node("ShaderNodeTexNoise")
        m.set(streak.inputs["Vector"], place.outputs[0])
        streak.inputs["Scale"].default_value = 1
        streak.inputs["Detail"].default_value = 0
        wood = m.done(m.mix(m.ramp(streak.outputs["Fac"], .46, .60), base, dark))
        for j in (-1, 0, 1):
            s.rounded(wood, j * 40 + .45, i * 10 + .55, 39.1, 8.9, 1.0, 1.6, .7)
        for x in (3.2, 36.8):
            for y in (2.9, 7.1):
                s.blob(nail, x, i * 10 + y, .98, (.75, .75, .2), wrap=False)
    return s.render()


def planks():
    return beside([planks_piece(v) for v in range(4)])


def strip(paint, wide, high, density):
    s = Scene(wide, int(wide * density), True)
    paint(s)
    return s.render()[-int(high * density):]


def joint():
    """Expansion joint of a bridge, 40 px across the road, 6.25 along: two
    steel lips and fat round fingers."""
    def paint(s):
        s.plane(flat(40.0, "3a3c42", .9), -2)
        lip, steel = flat(40.0, "85888c", .5), flat(40.0, "9a9da0", .4)
        for low in (.2, 4.85):
            s.rounded(lip, -20, low, 80, 1.2, .5, .5, .4)
        for i in range(-3, 9):
            for x, low in ((i * 8.0 + .6, 1.1), (i * 8.0 + 4.6, 2.2)):
                s.rounded(steel, x, low, 2.8, 2.95, .3, .9, .4)
    return strip(paint, 40.0, 6.25, 1.6)


def tube(s, material, y, z, radius):
    n = 20
    verts = [(x, y + radius * math.cos(i * TAU / n), z + radius * math.sin(i * TAU / n))
             for x in (-12, 52) for i in range(n)]
    s.add(material, verts, [[i, i + n, (i + 1) % n + n, (i + 1) % n]
                            for i in range(n)])


def railing():
    """From above, 40 px along by 6 across at 4 texels per px: a cream kerb,
    a fat red tube and round cream posts. The road is at the foot."""
    def paint(s):
        s.plane(flat(40.0, "4a4640"), -9)
        s.rounded(flat(40.0, "e2d4b8", .5), -20, .1, 80, 5.8, 0, 1.4, 1.2, -8)
        tube(s, flat(40.0, "c23a2a", .3), 3.0, 4, 1.35)
        post, cap = flat(40.0, "efe4cc", .4), flat(40.0, "c23a2a", .3)
        for i in (-1, 0, 1, 2):
            s.blob(post, i * 20 + 10, 3.0, 5, (2.3, 2.3, 1.6), wrap=False)
            s.blob(cap, i * 20 + 10, 3.0, 6.3, (1.1, 1.1, .6), wrap=False)
    return strip(paint, 40.0, 6, 4)


def railing_side():
    """The same from the side, 40 px by 10 high, opaque."""
    def paint(s):  # laid on its back: y is the height
        s.plane(flat(40.0, "3f5f70", .9), -4)
        cream, red = flat(40.0, "e2d4b8", .5), flat(40.0, "c23a2a", .3)
        for i in range(-2, 9):
            s.rounded(cream, i * 5 + 1.7, 2, 1.6, 7, -.8, .7, .6, -3)
        s.rounded(cream, -20, -1.5, 80, 4.7, 1, 1.2, 1.0, -3)
        for i in (-1, 0, 1, 2):
            s.rounded(cream, i * 20 + 7.9, 1, 4.2, 9.4, 1.4, 1.6, 1.0, -3)
        tube(s, red, 8.3, .6, 1.3)
    return strip(paint, 40.0, 10, 4)


# ------------------------------------------------------------ runway marks

def bend(cx, cy, rx, ry, start, stop, n=24):
    return [(cx + rx * math.cos(math.radians(start + (stop - start) * i / n)),
             cy + ry * math.sin(math.radians(start + (stop - start) * i / n)))
            for i in range(n + 1)]


def runway_marks():
    """Our own block figures 0 to 9 and L, C, R; grey mask, 13 cells of
    40 * 96 texels, which are 25 * 60 px. The top points up the runway."""
    # In a box 1 wide by 3 high, y down; strokes are .24 wide.
    top, foot = bend(.5, .5, .38, .38, 180, 360), bend(.5, 2.5, .38, .38, 0, 180)
    figures = [
        [top + foot + [top[0]]],
        [[(.18, .55), (.55, .12), (.55, 2.88)], [(.2, 2.88), (.9, 2.88)]],
        [top + [(.88, .95), (.12, 2.6), (.12, 2.88), (.9, 2.88)]],
        [bend(.5, .5, .38, .38, 180, 360) + bend(.5, 1.05, .38, .38, 0, 90),
         [(.45, 1.43), (.5, 1.43)] + bend(.5, 1.83, .38, .4, 270, 360) + foot],
        [[(.62, .12), (.12, 2.0), (.92, 2.0)], [(.68, 1.2), (.68, 2.88)]],
        [[(.88, .12), (.14, .12), (.12, 1.35)] +
         bend(.5, 1.5, .38, .38, 200, 360) + foot],
        [[(.8, .2), (.55, .12)] + bend(.5, .6, .38, .48, 270, 180) +
         [(.12, 2.5)] + foot[::-1] + bend(.5, 1.75, .38, .38, 360, 180)],
        [[(.12, .12), (.88, .12), (.88, .35), (.4, 2.88)]],
        [bend(.5, .72, .34, .6, 0, 360), bend(.5, 2.1, .38, .78, 0, 360)],
        [[(.2, 2.8), (.45, 2.88)] + bend(.5, 2.4, .38, .48, 90, 0) +
         [(.88, .5)] + top[::-1] + bend(.5, 1.25, .38, .38, 180, 0)],
        [[(.14, .12), (.14, 2.88), (.9, 2.88)]],
        [bend(.5, .5, .38, .38, 350, 180) + foot[::-1][:-2]],
        [[(.14, 2.88), (.14, .12), (.5, .12)] +
         bend(.5, .72, .38, .6, 270, 450) + [(.14, 1.32)],
         [(.5, 1.32), (.88, 2.88)]],
    ]
    def far(x, y, line):
        best = 9.0
        for (ax, ay), (bx, by) in zip(line, line[1:]):
            dx, dy = bx - ax, by - ay
            size = dx * dx + dy * dy or 1e-9
            t = min(max(((x - ax) * dx + (y - ay) * dy) / size, 0), 1)
            best = min(best, math.hypot(ax + t * dx - x, ay + t * dy - y))
        return best
    rows = []
    for y in range(96):
        row = []
        for lines in figures:
            for x in range(40):
                u, v = (x + .5 - 5) / 30, (y + .5 - 3) / 30
                near = min(far(u, v, line) for line in lines)
                row.append(round(255 * min(max((.165 - near) * 30 + .5, 0),
                                           1)))
        rows.append(row)
    return rows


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


def natural(paint, side=160.0, texels=256):
    s = Scene(side, texels)
    paint(s)
    return s.render()


def main(out, names):
    os.makedirs(out, exist_ok=True)
    makers = {f.__name__: (lambda f=f: natural(f)) for f in NATURAL}
    makers["sea"] = lambda: natural(sea, 320.0, 512)
    makers.update({f.__name__: f for f in (
        asphalt_wang, paving, detail, foam, quay, planks, joint, railing,
        railing_side, runway_marks, paving_promenade, paving_brick,
        paving_stone)})
    for name in names or makers:
        rows = makers[name]()
        if name in MEANS:
            keep, mean = CALM.get(name, 1), MEANS[name]
            rows = grade(rows, mean)
            rows = [[[round(mean[c] + keep * (p[c] - mean[c])) for c in range(3)]
                     for p in row] for row in rows]
        elif not isinstance(rows[0][0], int):
            rows = [[[round(v) for v in p] for p in row] for row in rows]
        write_png(os.path.join(out, name + ".png"), rows)
        print("wrote", name, len(rows[0]), len(rows), flush=True)


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if not args:
        sys.exit(__doc__)
    main(os.path.abspath(args[0]), args[1:])
