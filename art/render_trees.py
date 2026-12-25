"""Renders the trees (DESIGN.md "Sprites").

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_trees.py -- [NAME ...] [--out DIR] [--samples N]

NAME is basil, fir or palm (default all) and DIR assets/sprites/. For each it
writes tree_<name>.png (the canopy), tree_<name>_base.png (pot and trunk) and
tree_<name>_shadow.png, every one a row of 4 shapes of the same tree. Uses the
vehicles' sky, sun and camera, from render_vehicle.py. Needs Blender 4.3; no
numpy, no downloads.

In the model 1 unit is 1 m, +x east, +y north, and the origin the middle of the
foot. Trees never turn, so the sun stays in the north west in every cell.
"""

import math
import os
import random
import sys
import tempfile

import bmesh
import bpy
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))


def functions_of(script):
    """A sibling script's definitions, without running it."""
    path = os.path.join(HERE, script)
    scope = {"__file__": path}
    with open(path) as source:
        exec(source.read().rsplit("\nmain()", 1)[0], scope)
    return scope


vehicle = functions_of("render_vehicle.py")

METRE = vehicle["METRE"]
TEXELS = 8.0 / 3.0                  # per px: not to be reduced at load
SHAPES = 4
CANOPY_CELL, BASE_CELL, SHADOW_CELL = 72, 42, 108   # px, square
BASE_MIDDLE = (4, -4)               # of a cell, from the foot: px east, south
UP = Vector((0.0, 0.0, 1.0))
LEAN = math.radians(38.0)           # every tree leans this way, from east

# How far the axis has moved at a height (m), the middles of the canopy's and
# the shadow's cells, and the turn between shapes (degrees).
TREES = {
    "basil": (lambda z: 0.62 * z, (11, -8), (30, 18), 0.0),
    "fir": (lambda z: 0.50 * z, (6, -5), (26, 13), 0.0),
    "palm": (lambda z: 0.10 * z + 0.15 * z * z, (16, -12), (34, 18), 45.0),
}
# Dark, middle and light colour (linear), roughness, clear coat.
FOLIAGE = {
    "basil": ((0.010, 0.050, 0.006), (0.058, 0.19, 0.015),
              (0.21, 0.40, 0.05), 0.44, 0.3),
    "fir": ((0.004, 0.028, 0.010), (0.022, 0.125, 0.036),
            (0.17, 0.38, 0.10), 0.5, 0.2),
    "palm": ((0.035, 0.10, 0.006), (0.145, 0.26, 0.018),
             (0.34, 0.43, 0.06), 0.4, 0.35),
}
# Base colour (linear), metallic, roughness, clear coat, emission.
MATERIALS = {
    "terracotta": ((0.42, 0.115, 0.038), 0.0, 0.5, 0.35, 0.0),
    "soil": ((0.035, 0.018, 0.010), 0.0, 0.95, 0.0, 0.0),
    "bark": ((0.13, 0.062, 0.028), 0.0, 0.7, 0.1, 0.0),
    "oak": ((0.50, 0.27, 0.105), 0.0, 0.5, 0.4, 0.0),
    "iron": ((0.10, 0.11, 0.13), 1.0, 0.3, 0.0, 0.0),
    "cream": ((0.84, 0.72, 0.5), 0.0, 0.25, 1.0, 0.0),
    "teal": ((0.0, 0.23, 0.26), 0.35, 0.25, 1.0, 0.0),
    "trunk": ((0.36, 0.215, 0.10), 0.0, 0.55, 0.25, 0.0),
    "ring": ((0.15, 0.078, 0.034), 0.0, 0.6, 0.2, 0.0),
    "moss": ((0.06, 0.14, 0.018), 0.0, 0.8, 0.0, 0.0),
    "pebble": ((0.40, 0.37, 0.31), 0.0, 0.6, 0.2, 0.0),
    "coconut": ((0.24, 0.095, 0.022), 0.0, 0.35, 0.7, 0.0),
    "under": ((0.008, 0.03, 0.005), 0.0, 0.95, 0.0, 0.0),
}


def polar(angle, radius=1.0, height=0.0):
    return Vector((radius * math.cos(angle), radius * math.sin(angle), height))


def clamp(value):
    return min(1.0, max(0.0, value))


def grid(rows, columns, closed):
    """The quads between rows of points; closed joins each row's ends."""
    return [(i * columns + j, i * columns + (j + 1) % columns,
             (i + 1) * columns + (j + 1) % columns, (i + 1) * columns + j)
            for i in range(rows - 1)
            for j in range(columns if closed else columns - 1)]


class Tree:
    """Gathers the points of the parts, upright; build() leans them. A leaf's
    shade, 0 to 1, picks its colour from dark to light."""

    def __init__(self, shape):
        self.meshes, self.rng = {}, random.Random(7 + shape)

    def add(self, layer, material, points, faces, shades=None):
        mesh = self.meshes.setdefault((layer, material), ([], [], []))
        first = len(mesh[0])
        mesh[0].extend(Vector(p) for p in points)
        mesh[1].extend(tuple(first + i for i in face) for face in faces)
        mesh[2].extend(shades or [0.5] * len(points))

    def lathe(self, layer, material, profile, sides=48, wave=None):
        """Turns a profile of (radius, height) round z, closed at its end."""
        points = []
        for radius, height in profile:
            for i in range(sides):
                a = 2.0 * math.pi * i / sides
                points.append(polar(a, radius * (wave(a) if wave else 1.0),
                                    height))
        faces = grid(len(profile), sides, True)
        faces.append(tuple(range(len(points) - sides, len(points))))
        self.add(layer, material, points, faces)

    def ball(self, layer, material, at, radius, shade=0.5, sides=16,
             flat=1.0):
        points = []
        for k in range(sides // 2 + 1):
            down = math.pi * k / (sides // 2)
            for i in range(sides):
                points.append(Vector(at) + polar(
                    2.0 * math.pi * i / sides, radius * math.sin(down),
                    radius * flat * math.cos(down)))
        self.add(layer, material, points, grid(sides // 2 + 1, sides, True),
                 [shade] * len(points))

    def pebbles(self, material, inner, outer, height, count):
        for _ in range(count):
            a = self.rng.uniform(0.0, 6.283)
            r = math.sqrt(self.rng.uniform(inner * inner, outer * outer))
            self.ball("base", material, polar(a, r, height),
                      0.1 * self.rng.uniform(0.7, 1.25), sides=10, flat=0.6)

    def leaf(self, root, along, face, length, width, shade, cup=0.28,
             curl=0.25, blunt=0.72):
        """A plump cupped leaf with a crease; its tip curls away from face."""
        along = along.normalized()
        side = face.cross(along).normalized()
        face = along.cross(side)
        rows, columns, points, shades = 9, 7, [], []
        for i in range(rows):
            u = i / (rows - 1)
            half = (width / 2.0 * math.sin(math.pi * u ** 0.78) ** blunt
                    if 0 < i < rows - 1 else 0.012)
            for j in range(columns):
                v = 2.0 * j / (columns - 1) - 1.0
                crease = j == columns // 2
                rise = (0.1 * width * math.sin(math.pi * u)
                        - 1.6 * cup * half * v * v - curl * length * u * u
                        - (0.05 * width if crease else 0.0))
                points.append(root + along * (length * u) + side * (half * v)
                              + face * rise)
                shades.append(clamp(shade - (0.22 if crease else 0.0)
                                    + 0.12 * (u - 0.4)))
        self.add("canopy", "leaf", points, grid(rows, columns, False), shades)

    def basil(self):
        rng = self.rng
        self.lathe("base", "terracotta", [
            (0.56, 0.0), (0.66, 0.38), (0.67, 0.40), (0.76, 0.40),
            (0.80, 0.44), (0.80, 0.60), (0.76, 0.65), (0.68, 0.65),
            (0.64, 0.60), (0.62, 0.52)])
        self.lathe("base", "soil", [(0.64, 0.5), (0.4, 0.56), (0.05, 0.58)])
        self.pebbles("moss", 0.3, 0.58, 0.56, 16)
        self.lathe("base", "bark", [(0.40, 0.5), (0.27, 0.68), (0.21, 1.0),
                                    (0.20, 1.5), (0.24, 2.2)], 32,
                   lambda a: 1.0 + 0.1 * math.sin(5.0 * a)
                   + 0.05 * math.sin(9.0 * a + 1.0))
        # A top lobe and six round it, parted over the pot.
        lobes = [(Vector((0.0, 0.0, 3.7)), 1.14)]
        for i in range(6):
            a = LEAN + math.radians(56.0 * i - 140.0 + rng.uniform(-8.0, 8.0))
            out = 1.27 + rng.uniform(-0.1, 0.12)
            lobes.append((polar(a, out, 2.85 + rng.uniform(-0.1, 0.2)),
                          0.92 + rng.uniform(-0.13, 0.11)))
        for lobe in lobes:
            self.ball("canopy", "under", lobe[0], lobe[1] * 0.86, 0.0, 24)
            self.lobe(*lobe, [other for other in lobes if other != lobe])

    def lobe(self, middle, radius, others):
        """Leaves in a spiral from the top, like shingles, and a bud on it."""
        def buried(point, part):
            return any((point - at).length < r * part for at, r in others)

        rng = self.rng
        pole = (Vector((middle.x, middle.y, 0.0)) * 0.28 + UP).normalized()
        turn = UP.rotation_difference(pole)
        top = middle + pole * radius * 0.93
        for i in range(4):
            out = turn @ polar(i * math.pi / 2.0 + middle.x)
            if middle.z > 3.0 or not buried(top, 0.9):
                self.leaf(top - out * 0.05, out + pole * 0.55, pole, 0.36,
                          0.30, 0.80 + rng.uniform(-0.06, 0.06))
        count = int(74.0 * radius * radius)
        for i in range(count):
            h = 1.0 - 1.45 * (i + 0.15) / count
            face = turn @ polar(2.39996 * i + 1.0,
                                math.sqrt(max(0.0, 1.0 - h * h)), h)
            at = middle + face * radius * 0.93
            if buried(at, 0.84):
                continue
            high, h = max(0.0, (at.z - 2.4) / 2.4), max(0.0, h)
            down = (face * face.dot(pole) - pole).normalized()
            self.leaf(at - down * 0.24 * min(1.0, 3.3 - 3.0 * h),
                      down + face * (0.34 + 0.5 * h ** 8), face,
                      0.66 * rng.uniform(0.88, 1.12),
                      0.47 * rng.uniform(0.9, 1.1),
                      -0.02 + 0.4 * high + 0.52 * h ** 1.5
                      + rng.uniform(-0.08, 0.08))

    def fir(self):
        rng = self.rng
        self.lathe("base", "oak", [
            (0.60, 0.0), (0.72, 0.2), (0.80, 0.42), (0.80, 0.64),
            (0.77, 0.69), (0.62, 0.69), (0.60, 0.60)], 96,
            lambda a: 1.0 - 0.035 * (abs(math.sin(9.0 * a)) < 0.16))
        for radius, z in ((0.775, 0.18), (0.815, 0.36)):
            self.lathe("base", "iron", [
                (0.66, z - 0.06), (radius, z - 0.05), (radius, z + 0.05),
                (0.66, z + 0.06)])
        self.lathe("base", "soil", [(0.66, 0.58), (0.4, 0.62), (0.05, 0.64)])
        self.pebbles("pebble", 0.3, 0.56, 0.63, 13)
        self.lathe("base", "bark", [(0.30, 0.55), (0.20, 0.8), (0.17, 1.6)],
                   24, lambda a: 1.0 + 0.1 * math.sin(6.0 * a))
        turn = rng.uniform(0.0, 6.283)
        # Radius, height, boughs, and how much shorter they are over the tub.
        for k, tier in enumerate((
                (2.42, 1.35, 11, 0.62), (1.92, 2.15, 10, 0.34),
                (1.42, 2.95, 9, 0.0), (0.95, 3.75, 7, 0.0),
                (0.52, 4.5, 5, 0.0))):
            self.skirt(*tier, turn + 0.4 * k + rng.uniform(-0.1, 0.1), 0.1 * k)
        self.lathe("canopy", "under", [(0.8, 1.45), (0.75, 2.2), (0.5, 3.4),
                                       (0.1, 4.9)], 24)
        self.lathe("canopy", "leaf", [(0.15, 4.7), (0.19, 4.9), (0.15, 5.2),
                                      (0.06, 5.45), (0.01, 5.5)], 16)

    def skirt(self, radius, height, boughs, gap, turn, lift):
        """A tier: a drooping star with toothed points, grooved like a
        herringbone. Its underside is dark."""
        rows, each, points, shades = 31, 32, [], []
        around = boughs * each
        size = [self.rng.uniform(0.9, 1.06) for _ in range(boughs)]
        for under in (0, 1):
            for i in range(rows):
                u = i / (rows - 1)
                for j in range(around):
                    v = 2.0 * (j % each) / each - 1.0   # across a bough
                    side = abs(v)
                    a = turn + 2.0 * math.pi * j / around
                    from_tub = math.remainder(a - LEAN - math.pi,
                                              2.0 * math.pi)
                    reach = radius * (1.0 - gap * math.exp(
                        -(from_tub / 0.52) ** 2))
                    tooth = 1.0 - abs(2.0 * ((4.0 * side) % 1.0) - 1.0)
                    edge = (reach * (0.66 + (size[j // each] - 0.66)
                                     * (1.0 - side) ** 0.95)
                            + 0.055 * math.sqrt(radius) * tooth
                            * min(1.0, 6.0 * side))
                    r = 0.1 * radius + (edge - 0.1 * radius) * u
                    out = r / radius
                    groove = math.sin(2.0 * math.pi * (
                        r / 0.235 - 1.25 * side * r))
                    z = (height + 0.62 * radius ** 0.6 * (1.0 - out)
                         - 0.2 * out ** 3 - 0.1 * u ** 8
                         + 0.2 * math.sqrt(radius) * out
                         * math.cos(v * math.pi / 2.0)
                         + 0.055 * groove * min(1.0, 4.0 * u)
                         * min(1.0, 0.3 + 3.0 * side)
                         - under * (0.2 - 0.1 * u))
                    points.append(polar(a, r, z))
                    shades.append((1 - under) * clamp(
                        -0.1 + 0.55 * out ** 1.5 + 0.13 * groove + lift
                        + (0.2 if side < 0.1 else 0.0)
                        + 1.5 * max(0.0, u - 0.72)))
        faces = grid(rows, around, True)
        below = rows * around
        faces += [tuple(below + i for i in face) for face in faces]
        rim = below - around
        for j in range(around):
            k = (j + 1) % around
            faces.append((rim + j, rim + k, below + rim + k, below + rim + j))
        self.add("canopy", "leaf", points, faces, shades)

    def palm(self):
        self.lathe("base", "teal", [(0.58, 0.0), (0.70, 0.12), (0.76, 0.36),
                                    (0.72, 0.5)], 128,
                   lambda a: 1.0 + 0.022 * math.cos(16.0 * a))
        self.lathe("base", "cream", [
            (0.70, 0.46), (0.80, 0.50), (0.82, 0.56), (0.80, 0.64),
            (0.74, 0.67), (0.66, 0.65), (0.62, 0.56)], 64)
        self.lathe("base", "soil", [(0.66, 0.55), (0.4, 0.60), (0.05, 0.62)])
        self.pebbles("moss", 0.34, 0.58, 0.60, 14)
        z, cup = 0.55, 0.27
        while z < 3.55:                 # the trunk is a stack of cups
            r = 0.3 - 0.035 * z + 0.1 * math.exp(-4.0 * (z - 0.5))
            self.lathe("base", "trunk", [
                (r * 0.80, z), (r, z + cup * 0.45), (r * 1.10, z + cup * 0.82),
                (r * 1.04, z + cup * 0.95), (r * 0.8, z + cup)], 28)
            self.lathe("base", "ring", [(r * 0.84, z + cup * 0.9),
                                        (r * 0.84, z + cup * 1.12)], 28)
            z += cup
        self.ball("canopy", "leaf", (0.0, 0.0, 3.72), 0.3, 0.45)
        for a in (0.5, 1.9, 3.1, 5.0):
            self.ball("canopy", "coconut", polar(a, 0.46, 3.55), 0.24)
        for i in range(8):
            self.frond(i / 8.0, 2.35, 0.50, 1.9, 0.24)
        for i in range(5):
            self.frond((i + 0.5) / 5.0, 1.55, 0.85, 1.3, 0.50)

    def frond(self, turn, length, rise, fall, shade):
        rng = self.rng
        out = polar(2.0 * math.pi * turn + rng.uniform(-0.09, 0.09) + 0.2)
        side = UP.cross(out)
        length *= rng.uniform(0.93, 1.05)
        bend = 0.6 * length * rng.uniform(-0.22, 0.22)

        def rib(u):
            return (Vector((0.0, 0.0, 3.75)) + out * (length * u)
                    + side * (bend * u * u)
                    + UP * (2.0 * rise * u - fall * u * u))

        for i in range(11):
            u = 0.13 + 0.083 * i
            along = (rib(u + 0.02) - rib(u - 0.02)).normalized()
            face = along.cross(side)
            face = -face if face.z < 0.0 else face
            blade = 0.2 + 0.6 * math.sin(
                math.pi * min(1.0, 0.16 + 0.86 * u)) ** 0.8
            for way in (-1.0, 1.0):
                self.leaf(rib(u), along * (0.62 + 0.75 * u) + side * way
                          - face * 0.22, face, blade, 0.27,
                          shade + 0.16 * u + rng.uniform(-0.06, 0.06),
                          cup=0.5, curl=0.16, blunt=0.65)
        points = []
        for i in range(17):
            r = 0.085 * (1.1 - 0.85 * i / 16.0)
            for j in range(6):
                a = j * math.pi / 3.0
                points.append(rib(0.97 * i / 16.0) + side * (r * math.cos(a))
                              + UP * (r * math.sin(a) + 0.02))
        self.add("canopy", "leaf", points, grid(17, 6, True),
                 [0.92] * len(points))
        self.leaf(rib(0.93), rib(1.0) - rib(0.93), UP, 0.5, 0.26, shade + 0.3)

    def build(self, name, turn):
        """The parts by name, leaned; the lean moves no point up or down."""
        getattr(self, name)()
        lean, way = TREES[name][0], polar(LEAN)
        spin = Matrix.Rotation(turn, 3, "Z")
        parts = {}
        for (layer, material), (points, faces, shades) in self.meshes.items():
            mesh = bpy.data.meshes.new(material)
            mesh.from_pydata([spin @ p + way * lean(p.z) for p in points], [],
                             faces)
            if material == "leaf":
                shade = mesh.attributes.new("shade", "FLOAT", "POINT")
                shade.data.foreach_set("value", shades)
                mesh.materials.append(foliage(*FOLIAGE[name]))
                mesh.shade_smooth()
            else:
                mesh.materials.append(vehicle["material"](
                    material, *MATERIALS[material]))
                work = bmesh.new()
                work.from_mesh(mesh)
                bmesh.ops.recalc_face_normals(work, faces=work.faces)
                work.to_mesh(mesh)
                work.free()
                mesh.shade_smooth()
                mesh.set_sharp_from_angle(angle=math.radians(50.0))
            ob = bpy.data.objects.new(f"{layer}_{material}", mesh)
            bpy.context.scene.collection.objects.link(ob)
            parts[ob.name] = ob
        return parts


def foliage(dark, middle, light, roughness, coat):
    """Coloured by each point's shade, and darker in the hollows."""
    made = vehicle["material"]("leaf", middle, 0.0, roughness, coat, 0.0)
    tree = made.node_tree
    shader = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
    shader.inputs["Coat Roughness"].default_value = 0.22
    shade = tree.nodes.new("ShaderNodeAttribute")
    shade.attribute_name = "shade"
    ramp = tree.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements.new(0.5)
    for stop, place, colour in zip(ramp.color_ramp.elements, (0.0, 0.5, 1.0),
                                   (dark, middle, light)):
        stop.position, stop.color = place, (*colour, 1.0)
    hollow = tree.nodes.new("ShaderNodeAmbientOcclusion")
    hollow.inputs["Distance"].default_value = 1.0
    node = vehicle["math_node"]
    scale = tree.nodes.new("ShaderNodeVectorMath")
    scale.operation = "SCALE"
    tree.links.new(shade.outputs["Fac"], ramp.inputs["Fac"])
    tree.links.new(ramp.outputs["Color"], scale.inputs[0])
    tree.links.new(node(tree, "ADD", 0.22,
                        node(tree, "MULTIPLY", hollow.outputs["AO"], 0.78)),
                   scale.inputs["Scale"])
    tree.links.new(scale.outputs["Vector"], shader.inputs["Base Color"])
    return made


def row(cells):
    """Joins the cells side by side; warns if one touches its border."""
    width, height = cells[0][:2]
    for n, (_, _, data) in enumerate(cells):
        edge = max(data[4 * (y * width + x) + 3] for y in range(height)
                   for x in range(width)
                   if min(x, y, width - 1 - x, height - 1 - y) < 2)
        if edge > 2:
            print("WARNING cell", n, "reaches its border: alpha", edge)
    return (width * len(cells), height, b"".join(
        c[2][y * 4 * width:(y + 1) * 4 * width]
        for y in range(height) for c in cells))


def measure(name, shape, parts):
    """Prints each layer's box in px: west, east, south, north."""
    for layer in ("canopy", "base"):
        points = [v.co * METRE for part, ob in parts.items()
                  if part.startswith(layer) for v in ob.data.vertices]
        print("box", name, shape, layer, *(
            round(pick(p[axis] for p in points), 1)
            for axis in (0, 1) for pick in (min, max)))


def render(name, samples, out):
    _, canopy_middle, shadow_middle, turn = TREES[name]
    canopies, bases, shadows = [], [], []
    with tempfile.TemporaryDirectory() as temp:
        path = os.path.join(temp, "cell.png")
        for shape in range(SHAPES):
            # The studio empties the scene before it asks for its model.
            vehicle["load_car"] = lambda *unused: Tree(shape).build(
                name, shape * math.radians(turn))
            vehicle["dress"] = lambda *unused: None
            studio = vehicle["Studio"](name, None, 0)
            studio.turn(0)
            measure(name, shape, studio.parts)
            place = studio.scene.camera.location

            def shot(cell, middle, texels, count):
                place.xy = middle[0] / METRE, -middle[1] / METRE
                return studio.frame((cell, cell), round(cell * texels), count,
                                    path)

            # What is hidden from the camera still casts its shadow.
            for layer, cells, cell, middle in (
                    ("canopy", canopies, CANOPY_CELL, canopy_middle),
                    ("base", bases, BASE_CELL, BASE_MIDDLE)):
                for part, ob in studio.parts.items():
                    ob.visible_camera = part.startswith(layer)
                cells.append(shot(cell, middle, TEXELS, samples))
            studio.cast_shadow()
            shadows.append(vehicle["soften"](shot(
                SHADOW_CELL, shadow_middle, vehicle["SHADOW_TEXELS"],
                samples)))
    for suffix, cells in (("", canopies), ("_base", bases),
                          ("_shadow", shadows)):
        vehicle["write_png"](os.path.join(out, f"tree_{name}{suffix}.png"),
                             row(cells))


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    options = {"--out": os.path.join(HERE, "..", "assets", "sprites"),
               "--samples": "256"}
    for option in options:
        if option in args:
            i = args.index(option)
            options[option] = args[i + 1]
            del args[i:i + 2]
    for name in args or TREES:
        render(name, int(options["--samples"]),
               os.path.abspath(options["--out"]))


main()
