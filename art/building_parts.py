"""The shapes the buildings are made of; art/render_buildings.py uses them.

Units are world px (9 px = 1 m), +x east, +y north, and the origin the middle
of the footprint on the ground. Every part belongs to a layer: "walls", "roof"
(the edge and the deck), "block" (what stands on the roof) or "awning".
Needs Blender 4.3; no numpy, no downloads.
"""

import math
import os

import bmesh
import bpy
from mathutils import Matrix, Vector, geometry

HERE = os.path.dirname(os.path.abspath(__file__))
FONT = "/usr/share/fonts/truetype/noto/NotoSerif-BlackItalic.ttf"   # OFL
OUTLINE = 12                        # points of a block's outline, at most
ROUND_OUTLINE = 24                  # the same, for large round ones


def functions_of(script):
    """A sibling script's definitions, without running it."""
    path = os.path.join(HERE, script)
    scope = {"__file__": path}
    with open(path) as source:
        exec(source.read().rsplit("\nmain()", 1)[0], scope)
    return scope


vehicle = functions_of("render_vehicle.py")
METRE = vehicle["METRE"]

# Base colour (linear), metallic, roughness, clear coat, emission.
MATERIALS = {
    "cream": ((0.84, 0.70, 0.47), 0.0, 0.3, 0.8, 0.0),
    "white": ((0.80, 0.79, 0.74), 0.0, 0.3, 0.8, 0.0),
    "butter": ((0.86, 0.56, 0.17), 0.0, 0.3, 0.9, 0.0),
    "blush": ((0.84, 0.43, 0.38), 0.0, 0.3, 0.9, 0.0),
    "red": ((0.62, 0.02, 0.012), 0.1, 0.25, 1.0, 0.0),
    "coral": ((0.62, 0.11, 0.055), 0.0, 0.3, 0.9, 0.0),
    "raspberry": ((0.45, 0.022, 0.085), 0.05, 0.27, 1.0, 0.0),
    "burgundy": ((0.24, 0.012, 0.028), 0.1, 0.27, 1.0, 0.0),
    "orange": ((0.80, 0.20, 0.012), 0.0, 0.25, 1.0, 0.0),
    "brown": ((0.17, 0.060, 0.022), 0.0, 0.28, 1.0, 0.0),
    "green": ((0.02, 0.20, 0.07), 0.1, 0.25, 1.0, 0.0),
    "teal": ((0.0, 0.23, 0.26), 0.2, 0.25, 1.0, 0.0),
    "blue": ((0.10, 0.30, 0.50), 0.1, 0.3, 1.0, 0.0),
    "navy": ((0.018, 0.055, 0.20), 0.1, 0.27, 1.0, 0.0),
    "slate": ((0.075, 0.17, 0.27), 0.15, 0.3, 1.0, 0.0),
    "deck": ((0.60, 0.49, 0.34), 0.0, 0.6, 0.25, 0.0),
    "stone": ((0.43, 0.45, 0.44), 0.0, 0.6, 0.25, 0.0),
    "brick": ((0.42, 0.10, 0.045), 0.0, 0.6, 0.2, 0.0),
    "mortar": ((0.50, 0.40, 0.30), 0.0, 0.8, 0.0, 0.0),
    "claytile": ((0.52, 0.115, 0.038), 0.0, 0.32, 0.6, 0.0),
    "clayridge": ((0.42, 0.08, 0.025), 0.0, 0.32, 0.6, 0.0),
    "tealtile": ((0.035, 0.20, 0.22), 0.0, 0.32, 0.6, 0.0),
    "tealridge": ((0.02, 0.13, 0.15), 0.0, 0.32, 0.6, 0.0),
    "ochretile": ((0.56, 0.29, 0.06), 0.0, 0.32, 0.6, 0.0),
    "ochreridge": ((0.42, 0.19, 0.03), 0.0, 0.32, 0.6, 0.0),
    "pot": ((0.52, 0.115, 0.038), 0.0, 0.32, 0.6, 0.0),
    "wood": ((0.72, 0.47, 0.24), 0.0, 0.5, 0.3, 0.0),
    "steel": ((0.30, 0.32, 0.35), 0.8, 0.35, 0.0, 0.0),
    "chrome": ((0.75, 0.78, 0.82), 1.0, 0.14, 0.0, 0.0),
    "dark": ((0.012, 0.012, 0.015), 0.1, 0.35, 0.5, 0.0),
    "glass": ((0.035, 0.075, 0.11), 0.55, 0.06, 1.0, 0.0),
    "glow": ((1.0, 0.62, 0.22), 0.0, 0.4, 0.0, 1.1),
    "yellow": ((0.90, 0.50, 0.02), 0.0, 0.25, 1.0, 0.0),
    "rubber": ((0.80, 0.22, 0.22), 0.0, 0.35, 0.8, 0.0),
    "salt": ((0.92, 0.90, 0.84), 0.0, 0.4, 0.5, 0.0),
    "dough": ((0.42, 0.155, 0.035), 0.0, 0.25, 1.0, 0.0),
    "coffee": ((0.055, 0.018, 0.006), 0.0, 0.12, 1.0, 0.0),
    "foam": ((0.66, 0.40, 0.19), 0.0, 0.5, 0.4, 0.0),
    "leaf": ((0.05, 0.24, 0.025), 0.0, 0.4, 0.4, 0.0),
    "soil": ((0.035, 0.018, 0.010), 0.0, 0.95, 0.0, 0.0),
    "limestone": ((0.68, 0.55, 0.37), 0.0, 0.5, 0.4, 0.0),
    "copper": ((0.10, 0.34, 0.25), 0.1, 0.4, 0.5, 0.0),
    "brass": ((0.80, 0.46, 0.09), 1.0, 0.2, 0.3, 0.0),
    "sheet": ((0.20, 0.33, 0.40), 0.3, 0.32, 0.6, 0.0),
    "rust": ((0.50, 0.16, 0.045), 0.1, 0.4, 0.5, 0.0),
    "verdigris": ((0.17, 0.42, 0.33), 0.1, 0.4, 0.5, 0.0),
    "zinc": ((0.30, 0.36, 0.42), 0.3, 0.35, 0.5, 0.0),
    "dusk": ((0.13, 0.25, 0.37), 0.0, 0.5, 0.3, 0.0),
    "terrace": ((0.50, 0.20, 0.10), 0.0, 0.55, 0.3, 0.0),
    "plank": ((0.40, 0.20, 0.08), 0.0, 0.5, 0.3, 0.0),
    "card": ((0.52, 0.31, 0.13), 0.0, 0.6, 0.1, 0.0),
    "tape": ((0.80, 0.66, 0.40), 0.0, 0.25, 0.8, 0.0),
    "tank": ((0.03, 0.035, 0.05), 0.0, 0.3, 0.8, 0.0),
    "tyre": ((0.022, 0.022, 0.026), 0.0, 0.5, 0.3, 0.0),
    "melon": ((0.62, 0.05, 0.04), 0.0, 0.35, 0.6, 0.0),
    "lime": ((0.22, 0.42, 0.04), 0.0, 0.35, 0.7, 0.0),
    "aubergine": ((0.07, 0.015, 0.09), 0.0, 0.2, 1.0, 0.0),
    "lilac": ((0.42, 0.26, 0.58), 0.0, 0.4, 0.6, 0.0),
    "sky": ((0.24, 0.46, 0.62), 0.0, 0.6, 0.2, 0.0),
    "water": ((0.02, 0.32, 0.42), 0.0, 0.08, 1.0, 0.0),
    "mint": ((0.33, 0.62, 0.47), 0.0, 0.3, 0.9, 0.0),
    "powder": ((0.36, 0.55, 0.70), 0.0, 0.3, 0.9, 0.0),
    "rose": ((0.80, 0.27, 0.25), 0.0, 0.3, 0.9, 0.0),
    "ivory": ((0.86, 0.78, 0.62), 0.0, 0.3, 0.9, 0.0),
    "slatetile": ((0.10, 0.145, 0.20), 0.0, 0.32, 0.6, 0.0),
    "slateridge": ((0.06, 0.09, 0.13), 0.0, 0.32, 0.6, 0.0),
    "fur": ((0.78, 0.30, 0.055), 0.0, 0.55, 0.1, 0.0),
    "stripe": ((0.36, 0.10, 0.02), 0.0, 0.55, 0.1, 0.0),
    "cactus": ((0.07, 0.30, 0.09), 0.0, 0.4, 0.5, 0.0),
    "waffle": ((0.66, 0.33, 0.10), 0.0, 0.45, 0.4, 0.0),
    "leather": ((0.33, 0.115, 0.04), 0.0, 0.3, 0.8, 0.0),
    "rope": ((0.62, 0.42, 0.20), 0.0, 0.7, 0.0, 0.0),
    "barnred": ((0.40, 0.035, 0.022), 0.0, 0.4, 0.5, 0.0),
    "straw": ((0.80, 0.52, 0.13), 0.0, 0.6, 0.1, 0.0),
    "pane": ((0.30, 0.52, 0.48), 0.1, 0.12, 1.0, 0.0),
    "basil": ((0.10, 0.34, 0.12), 0.0, 0.5, 0.3, 0.0),
    "turf": ((0.10, 0.30, 0.055), 0.0, 0.7, 0.1, 0.0),
    "mown": ((0.17, 0.42, 0.085), 0.0, 0.7, 0.1, 0.0),
    "putt": ((0.30, 0.60, 0.13), 0.0, 0.7, 0.1, 0.0),
    "dimple": ((0.62, 0.62, 0.60), 0.0, 0.4, 0.3, 0.0),
    "lamp": ((1.0, 0.72, 0.28), 0.0, 0.4, 0.0, 0.0),
    "paving": ((0.32, 0.30, 0.26), 0.0, 0.9, 0.0, 0.0),
}
# These stay clean; the rest is stained and sun-bleached, like the fleet.
CLEAN = ("chrome", "dark", "glass", "glow", "yellow", "rubber", "salt",
         "coffee", "foam", "leaf", "soil", "paving", "mortar", "water")


def material(name):
    """A material of the table, made once."""
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    values = MATERIALS[name]
    made = vehicle["material"](name, *values)
    if name not in CLEAN:
        tree, shader, where = vehicle["surface_of"](made)
        blend, rise, grain = (vehicle[k] for k in ("blend", "rise", "grain"))
        colour = blend(
            tree, rise(tree, grain(tree, where, 1.1, 6.0, 0.6), 0.38, 0.72),
            tuple(min(1.0, c * 1.1 + 0.012) for c in values[0]),
            tuple(c * 0.7 for c in values[0]))
        colour = blend(
            tree, rise(tree, grain(tree, where, 7.0, 5.0, 0.4), 0.60, 0.74),
            colour, tuple(c * 0.55 + 0.012 for c in values[0]))
        tree.links.new(colour, shader.inputs["Base Color"])
    return made


def rounded(width, depth, radius, steps=8, at=(0.0, 0.0)):
    """The outline of a rectangle with round corners, counter clockwise from
    the south east one."""
    ring = []
    for quarter, (sx, sy) in enumerate(((1, -1), (1, 1), (-1, 1), (-1, -1))):
        for i in range(steps + 1):
            a = math.pi / 2.0 * (quarter - 1 + i / steps)
            ring.append((at[0] + sx * (width / 2 - radius)
                         + radius * math.cos(a),
                         at[1] + sy * (depth / 2 - radius)
                         + radius * math.sin(a)))
    return ring


def move(x, y, z, turn=0.0, tilt=0.0):
    """A place: turned about z and tilted about x, in degrees."""
    return (Matrix.Translation((x, y, z))
            @ Matrix.Rotation(math.radians(turn), 4, "Z")
            @ Matrix.Rotation(math.radians(tilt), 4, "X"))


def bands(rows, columns, closed=True):
    """The quads between rows of points."""
    return [(i * columns + j, i * columns + (j + 1) % columns,
             (i + 1) * columns + (j + 1) % columns, (i + 1) * columns + j)
            for i in range(rows - 1)
            for j in range(columns if closed else columns - 1)]


class Building:
    """row is the building's line of the table; swap changes its materials."""

    def __init__(self, row, swap=None):
        self.row, self.swap = row, swap or {}
        self.parts, self.blocks, self.blocked = {}, [], set()

    # --- Meshes

    def add(self, layer, name, points, faces, place=Matrix(), sharp=40.0,
            bevel=0.0, segments=3):
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata([(place @ Vector(p)) / METRE for p in points], [],
                         faces)
        work = bmesh.new()
        work.from_mesh(mesh)
        bmesh.ops.recalc_face_normals(work, faces=work.faces)
        work.to_mesh(mesh)
        work.free()
        mesh.shade_smooth()
        mesh.set_sharp_from_angle(angle=math.radians(sharp))
        return self.keep(layer, name, mesh, bevel, segments)

    def keep(self, layer, name, mesh, bevel=0.0, segments=3):
        name = self.swap.get(name, name)
        mesh.materials.clear()
        mesh.materials.append(material(name))
        ob = bpy.data.objects.new(f"{layer}_{name}_{len(self.parts)}", mesh)
        bpy.context.scene.collection.objects.link(ob)
        if bevel:
            edge = ob.modifiers.new("bevel", "BEVEL")
            edge.width, edge.segments = bevel / METRE, segments
            edge.limit_method, edge.harden_normals = "ANGLE", True
        self.parts[ob.name] = ob
        return ob

    def prism(self, layer, name, ring, low, high, place=Matrix(), bevel=0.0):
        n = len(ring)
        self.add(layer, name, [(x, y, z) for z in (low, high)
                               for x, y in ring],
                 [tuple(range(n)), tuple(range(n, 2 * n))] + bands(2, n),
                 place, bevel=bevel)

    def box(self, layer, name, x, y, z, width, depth, height, bevel=1.0,
            turn=0.0, radius=0.01):
        self.prism(layer, name,
                   rounded(width, depth, radius, 5 if radius > 0.01 else 1),
                   0.0, height, move(x, y, z, turn), bevel)

    def frame(self, layer, name, outer, inner, low, high, bevel=0.0,
              segments=4):
        """A ring between two outlines of as many points."""
        n = len(outer)
        points = [(x, y, z) for z, ring in (
            (low, outer), (high, outer), (high, inner), (low, inner))
            for x, y in ring]
        faces = bands(4, n) + [(3 * n + i, 3 * n + (i + 1) % n, (i + 1) % n, i)
                               for i in range(n)]
        self.add(layer, name, points, faces, bevel=bevel, segments=segments)

    def lathe(self, layer, name, profile, place, sides=40, caps=True):
        """Turns a profile of (radius, height) round z; caps closes it."""
        points = [(r * math.cos(2 * math.pi * i / sides),
                   r * math.sin(2 * math.pi * i / sides), z)
                  for r, z in profile for i in range(sides)]
        last = len(points)
        ends = [tuple(range(sides)), tuple(range(last - sides, last))]
        self.add(layer, name, points,
                 bands(len(profile), sides) + (ends if caps else []), place)

    def ball(self, layer, name, place, radius, sides=28):
        self.lathe(layer, name, [
            (max(0.05, radius * math.sin(math.pi * i / 12)),
             -radius * math.cos(math.pi * i / 12)) for i in range(13)],
            place, sides)

    def tube(self, layer, name, path, radius, sides=16):
        """radius is a number, or a function of the place along, 0 to 1."""
        path, points = [Vector(p) for p in path], []
        for i, p in enumerate(path):
            along = (path[min(i + 1, len(path) - 1)]
                     - path[max(i - 1, 0)]).normalized()
            side = along.cross(Vector((0.0, 0.0, 1.0)))
            side = (side if side.length > 0.01
                    else Vector((1.0, 0.0, 0.0))).normalized()
            up = side.cross(along)
            r = radius(i / (len(path) - 1)) if callable(radius) else radius
            points += [p + r * (side * math.cos(2 * math.pi * j / sides)
                                + up * math.sin(2 * math.pi * j / sides))
                       for j in range(sides)]
        last = len(points)
        self.add(layer, name, points, bands(len(path), sides) + [
            tuple(range(sides)), tuple(range(last - sides, last))], sharp=60.0)

    def text(self, layer, name, line, place, height, widest):
        """Raised letters. The font's outlines overlap, so a curve offset tears
        them: bolder letters are six shifted copies."""
        curve = bpy.data.curves.new("text", "FONT")
        curve.font = bpy.data.fonts.load(FONT, check_existing=True)
        curve.body, curve.extrude, curve.space_character = line, 0.1, 1.07
        ob = bpy.data.objects.new("text", curve)
        bpy.context.scene.collection.objects.link(ob)
        flat = bpy.data.meshes.new_from_object(ob.evaluated_get(
            bpy.context.evaluated_depsgraph_get()))
        bpy.data.objects.remove(ob)
        work = bmesh.new()
        work.from_mesh(flat)
        bmesh.ops.recalc_face_normals(work, faces=work.faces)
        work.to_mesh(flat)
        work.free()
        low, high = ([pick(v.co[a] for v in flat.vertices) for a in (0, 1)]
                     for pick in (min, max))
        wide = min(height / (high[1] - low[1]), widest / (high[0] - low[0]))
        tall = min(height / (high[1] - low[1]), wide * 1.35)
        for i in range(6):
            mesh, a = flat.copy(), i * math.pi / 3.0
            for vertex in mesh.vertices:
                x, y, z = vertex.co
                vertex.co = place @ Vector((
                    (x - (low[0] + high[0]) / 2) * wide
                    + 0.035 * height * math.cos(a),
                    (y - (low[1] + high[1]) / 2) * tall
                    + 0.035 * height * math.sin(a),
                    1.2 + 0.004 * i if z > 0.0 else 0.0)) / METRE
            self.keep(layer, name, mesh)

    # --- Walls: side 0 south, 1 east, 2 north, 3 west; x runs to the right as
    # seen from outside, from the wall's middle.

    def wall(self, side):
        """The wall's place and length."""
        width, depth = self.row["size"]
        if side % 2:
            width, depth = depth, width
        return (Matrix.Rotation(side * math.pi / 2, 4, "Z")
                @ Matrix.Translation((0.0, -depth / 2, 0.0))
                @ Matrix.Rotation(math.pi / 2, 4, "X")), width

    def panel(self, side, name, x, z, width, height, out=1.0, bevel=0.6,
              radius=1.5):
        self.prism("walls", name,
                   rounded(width, height, radius, 4, (x, z + height / 2)),
                   -1.0, out, self.wall(side)[0], bevel)

    def window(self, side, x, z, width, height, frame="white", pane="glass",
               bars=1, sill=True, shutter=None):
        self.panel(side, frame, x, z, width, height, 1.6, 0.7)
        self.panel(side, pane, x, z + 1.6, width - 3.6, height - 3.4, 1.9, 0.2,
                   1.0)
        for i in range(bars):
            self.panel(side, frame,
                       x + (width - 2) * ((i + 1) / (bars + 1) - 0.5), z + 1,
                       1.3, height - 2, 2.5, 0.3, 0.3)
        if sill:
            self.panel(side, frame, x, z - 1.6, width + 3, 2.6, 3.0, 0.8, 1.0)
        if shutter:
            for way in (-1, 1):
                self.panel(side, shutter, x + way * (width / 2 + 3.4), z - 0.2,
                           6, height + 0.4, 2.2, 0.7, 1.0)

    def door(self, side, x, name):
        self.panel(side, "cream", x, 0, 17, 23, 1.6, 0.7)
        self.panel(side, name, x, 0, 13, 21, 2.4, 0.7)
        self.panel(side, "glass", x, 9, 8, 9.5, 2.8, 0.3)
        self.panel(side, "chrome", x + 4.6, 6, 1.4, 3, 3.6, 0.3, 0.6)

    def awnings(self, stripes, materials, scallop):
        """The row's awnings, in fat bulging stripes with round lips."""
        # Cloth that ends short of its cell, so that a house does not hide its door.
        short = self.row.get("short", 1.0)
        reach, scallop = 12.4 * short, scallop * short
        for (side, x, width, high, low), count in zip(
                self.row["awnings"], stripes):
            place, step = self.wall(side)[0], width / count
            for i in range(count):
                points = []
                for u in range(11):
                    for v in range(9):
                        arch = math.sin(math.pi * v / 8)
                        lip = scallop * arch ** 0.7 if u == 10 else 0.0
                        points.append((
                            x - width / 2 + step * (i + v / 8),
                            high - (high - low) * (u / 10) ** 1.4
                            + 1.05 * arch ** 0.6,
                            (reach - scallop) * u / 10 + lip))
                ob = self.add("awning", materials[i % 2], points,
                              bands(11, 9, False), place, 80.0)
                ob.modifiers.new("thick", "SOLIDIFY").thickness = 0.12

    def shell(self, wall, base, rim, deck, dado, rim_width, sink):
        """Walls, a fat roof edge and a flat deck, whose height it returns."""
        width, depth = self.row["size"]
        radius, grow = self.row["radius"], self.row["overhang"]
        low, high = self.row["edge"]
        out_w, out_d = width + 2 * grow, depth + 2 * grow
        self.prism("walls", wall, rounded(width, depth, radius), 0,
                   high - sink - 1)
        self.prism("walls", base,
                   rounded(width + 1.6, depth + 1.6, radius + 0.8), 0, dado,
                   bevel=0.7)
        self.frame("roof", rim, rounded(out_w, out_d, radius + grow),
                   rounded(out_w - 2 * rim_width, out_d - 2 * rim_width,
                           max(radius + grow - rim_width, 2)), low, high, 3.0)
        self.prism("roof", deck,
                   rounded(out_w - rim_width, out_d - rim_width,
                           max(radius + grow - rim_width / 2, 2)),
                   high - sink - 2, high - sink)
        return high - sink

    def face(self, side):
        """Turns all of it, built facing south, to face the side, and its line
        of the table too."""
        row = dict(self.row)
        if side % 2:
            row["size"] = row["size"][::-1]
        row["awnings"] = tuple(((a[0] + side) % 4, *a[1:])
                               for a in row["awnings"])
        self.row = row
        turn = Matrix.Rotation(side * math.pi / 2, 4, "Z")
        for ob in self.parts.values():
            ob.matrix_world = turn @ ob.matrix_world
        for block in self.blocks:
            for _ in range(side):
                block["outline"] = [(y, -x) for x, y in block["outline"]]

    # --- On the roof

    def block(self, name, low, high, colour=None, corners=OUTLINE):
        """What was added to the block layer since the last call is one block:
        the game lifts its outline as seen from above, of so many corners at
        most. colour: of its sides, that of its first part unless given."""
        new = [k for k in self.parts
               if k.startswith("block") and k not in self.blocked]
        self.blocked.update(new)
        points = [Vector((v.co.x * METRE, v.co.y * METRE))
                  for k in new for v in self.parts[k].data.vertices]
        ring = [points[i] for i in geometry.convex_hull_2d(points)]
        while len(ring) > corners:  # drop the corner that matters least
            def loss(i):
                after = ring[(i + 1) % len(ring)]
                return abs((ring[i] - ring[i - 1]).cross(after - ring[i]))
            ring.pop(min(range(len(ring)), key=loss))
        # As in the game: from the middle, y down, in half pixels.
        outline = list(dict.fromkeys(
            (round(p.x * 2) / 2, round(-p.y * 2) / 2) for p in ring))
        first = self.swap.get(colour, colour) or new[0].split("_")[1]
        self.blocks.append({
            "name": name, "low": low, "high": high,
            "colour": [vehicle["encode"](0.85 * c)
                       for c in MATERIALS[first][0]],
            "outline": outline})

    def slopes(self, name, colour, *levels):
        """As block, for a large part whose sides slope or curve. levels, from
        the bottom, are (height, width, depth, x, y) or, if round, (height,
        outline). Between two of them the game stretches the roof's picture;
        the top one is a flat block."""
        self.blocked.update(k for k in self.parts if k.startswith("block"))
        for i, (z, *shape) in enumerate(levels):
            last = i == len(levels) - 1
            if len(shape) == 1:
                ring = shape[0]
            else:
                width, depth, x, y = shape
                ring = [(x + sx * width / 2, y + sy * depth / 2)
                        for sx, sy in ((1, -1), (1, 1), (-1, 1), (-1, -1))]
            self.blocks.append({
                "name": name, "low": z,
                "high": z if last else levels[i + 1][0],
                "colour": [vehicle["encode"](0.85 * c) for c in MATERIALS[
                    self.swap.get(colour, colour)][0]] if last else None,
                "outline": [(round(2 * x) / 2, round(-2 * y) / 2)
                            for x, y in ring]})

    def stairs(self, x, y, z, width, depth, wall, lid):
        """The hut at the head of the stairs."""
        self.box("block", wall, x, y, z, width, depth, 13, 1.0, radius=2)
        self.box("block", lid, x, y, z + 13, width + 3, depth + 3, 2.5, 0.9,
                 radius=3)
        self.block("stairs", z, z + 15, wall)

    def sign(self, line, x, y, z, width, depth, rim, plate, tilt, border=2.8,
             letters=None):
        """A board leaning towards the street."""
        place = move(x, y, z, 0.0, tilt)
        self.prism("block", rim, rounded(width, depth, depth * 0.28), 0.0, 3.2,
                   place, 1.1)
        self.prism("block", plate,
                   rounded(width - 2 * border, depth - 2 * border + 0.4,
                           depth * 0.2), 2.8, 4.0, place, 0.5)
        self.text("block", letters or rim, line, place @ move(0, 0, 3.9),
                  depth * 0.57, width - 4.4 * border)

    def fan(self, x, y, z, radius):
        place = move(x, y, z)
        side = 2 * radius + 5
        self.box("block", "white", x, y, z, side, side, 8, 1.6, radius=3)
        self.lathe("block", "steel", [
            (radius + 0.6, 7.5), (radius + 0.6, 9.6), (radius - 0.8, 9.6),
            (radius - 0.8, 8.2)], place)
        self.lathe("block", "dark", [(radius - 0.6, 8.1), (0.1, 8.2)], place)
        for i in range(5):
            a, tip = 2 * math.pi * i / 5, radius - 1.4
            self.add("block", "steel", [
                (r * math.cos(a + b), r * math.sin(a + b), z)
                for r, b, z in ((1.5, 0.0, 9.0), (tip, -0.1, 8.6),
                                (tip, 0.62, 9.4), (2.2, 1.0, 9.2))],
                [(0, 1, 2, 3)], place)
        self.lathe("block", "chrome", [(2.6, 9), (2.4, 10.4), (0.1, 11)],
                   place)
        self.block("fan", z, z + 10)

    def bush(self, x, y, z, radius):
        r, place = radius, move(x, y, z)
        self.lathe("block", "pot", [
            (r * 0.62, 0), (r * 0.8, 4), (r * 0.92, 4.2), (r * 0.92, 6),
            (r * 0.7, 6), (r * 0.6, 5)], place)
        self.lathe("block", "soil", [(r * 0.75, 5), (0.1, 5.4)], place)
        for i in range(34):
            h = 1.0 - 1.15 * (i + 0.5) / 34
            q = math.sqrt(1.0 - h * h)
            out = Vector((q * math.cos(2.4 * i), q * math.sin(2.4 * i), h))
            turn = Vector((0, 0, 1)).rotation_difference(out)
            self.lathe("block", "leaf", [
                (0.1, -0.8), (r * 0.24, -0.2), (r * 0.3, 0.3), (r * 0.2, 0.9),
                (0.1, 1.2)],
                Matrix.Translation(Vector((x, y, z + 8)) + out * r * 0.75)
                @ turn.to_matrix().to_4x4(), 8)
        self.block("bush", z, z + 13)

    def chimney(self, x, y, z, height, width, pots=0):
        """Brick, with a cap: open, or with clay pots."""
        depth = width if not pots else width - 2
        self.box("block", "brick", x, y, z, width, depth, height, 1.0)
        for part in (0.35, 0.7):
            self.box("block", "mortar", x, y, z + height * part, width + 0.4,
                     depth + 0.4, 0.8, 0.1)
        top = z + height
        if pots:
            self.box("block", "white", x, y, top, width + 4, depth + 4, 4, 1.2,
                     radius=2)
            for way in (-4, 4):
                self.lathe("block", "pot", [
                    (3, 0), (3, 5), (3.6, 5.2), (3.6, 6.4), (2.2, 6.4),
                    (2.1, 2)], move(x + way, y, top + 3))
        else:
            self.box("block", "dark", x, y, top - 2, width - 5, depth - 5, 3,
                     0.1)
            self.frame("block", "cream",
                       rounded(width + 5, depth + 5, 3, 3, (x, y)),
                       rounded(width - 6, depth - 6, 2, 3, (x, y)), top,
                       top + 4, 1.2)
        self.block("chimney", z, top + 4, "brick")

    def skylight(self, x, y, z, radius):
        place = move(x, y, z)
        r = radius - 1.6
        self.lathe("block", "white", [
            (radius, 0), (radius, 4), (radius - 1.4, 5), (radius - 2, 4)],
            place)
        self.lathe("block", "glass", [
            (r * math.cos(a), 4 + 8 * math.sin(a))
            for a in (i * math.pi / 20 for i in range(10))] + [(0.1, 12)],
            place)
        for k in range(3):
            a = k * math.pi / 3
            arc = [math.pi * i / 20 for i in range(21)]
            self.tube("block", "white", [
                (x + r * math.cos(u) * math.cos(a),
                 y + r * math.cos(u) * math.sin(a),
                 z + 4.2 + 8.1 * math.sin(u)) for u in arc], 0.7, 8)
        self.block("skylight", z, z + 11)

    def pizza(self, x, y, z, radius):
        """La Bola's own pizza, with its slice pulled out."""
        before = set(bpy.data.objects)
        bpy.ops.wm.obj_import(
            filepath=os.path.join(HERE, "vehicles", "delivery_a.obj"),
            forward_axis="Y", up_axis="Z")
        kept = []
        for ob in [o for o in bpy.data.objects if o not in before]:
            name = ob.name.split(".")[0]
            if name.endswith(("_pie", "_slice")) or name == "steel_tray":
                kept.append((name, ob))
            else:
                bpy.data.objects.remove(ob)
        crust = [v.co for name, ob in kept if name == "crust_pie"
                 for v in ob.data.vertices]
        low, high = ([pick(c[a] for c in crust) for a in range(3)]
                     for pick in (min, max))
        scale = 2.0 * radius / (high[0] - low[0])
        turn = Matrix.Rotation(math.radians(-38.0), 3, "Z")
        for name, ob in kept:
            for vertex in ob.data.vertices:
                p = turn @ Vector((
                    (vertex.co.x - (low[0] + high[0]) / 2) * scale,
                    (vertex.co.y - (low[1] + high[1]) / 2) * scale, 0.0))
                vertex.co = Vector((
                    x + p.x, y + p.y,
                    z + 3 + (vertex.co.z - low[2]) * scale * 1.15)) / METRE
            food = name.split("_")[0]
            ob.data.materials.clear()
            ob.data.materials.append(
                material("steel") if food == "steel" else
                bpy.data.materials.get(food) or vehicle["food"](food, False))
            ob.data.shade_smooth()
            ob.name = "block_" + name
            self.parts[ob.name] = ob
        self.block("pizza", z + 3, z + 18, "dough")
