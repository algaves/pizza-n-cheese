"""Renders the traffic light post (DESIGN.md "Sprites").

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_traffic_pole.py -- [OUT_DIR]

Default assets/sprites/: traffic_pole.png (the post with its lamps off, 16
headings), traffic_pole_shadow.png and traffic_pole_lens.png (red, amber and
green lit, with their glow). Uses the vehicles' sky, sun and camera, from
render_vehicle.py. Needs Blender 4.3; no numpy, no downloads.

In the model 1 unit is 1 m, +x the travel of the traffic it controls, +y the
driver's left, and the origin the middle of the foot.
"""

import math
import os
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
TEXELS = vehicle["TEXELS"]          # 16 / 3 per px
HEADINGS = 16
COLUMNS = 4
CELL = (48, 18)                     # px
MIDDLE = (16.5, 1.5)                # of a post or shadow cell, from the foot
SHADOW_CELL = (120, 120)
LENS_CELL = (18, 18)

LEAN = (0.80, 0.16)                 # of the post: m along x and y per m up
TALL = 2.0
TILT = math.radians(28.0)           # of the head, back from facing up
LENS = 0.33                         # radius
PITCH = 0.78
SIDES = 64

# Base colour (linear), metallic, roughness, clear coat, emission.
MATERIALS = {
    "chrome": ((0.75, 0.78, 0.82), 1.0, 0.1, 0.0, 0.0),
    "concrete": ((0.36, 0.34, 0.31), 0.0, 0.85, 0.0, 0.0),
    "face": ((0.006, 0.006, 0.007), 0.0, 0.45, 0.0, 0.0),
    "visor": ((0.012, 0.012, 0.014), 0.0, 0.3, 0.3, 0.0),
    "cream": ((0.84, 0.72, 0.5), 0.0, 0.25, 1.0, 0.0),
    "teal": ((0.0, 0.23, 0.26), 0.35, 0.25, 1.0, 0.0),
    "red": ((0.10, 0.004, 0.004), 0.0, 0.2, 0.35, 0.1),
    "amber": ((0.115, 0.042, 0.002), 0.0, 0.2, 0.35, 0.1),
    "green": ((0.002, 0.06, 0.024), 0.0, 0.2, 0.35, 0.1),
}
# Lit: the lens and its hot middle, which is what tells red in grey.
LIT = {
    "red": ((1.0, 0.008, 0.003), (1.0, 0.42, 0.28)),
    "amber": ((1.0, 0.33, 0.0), (1.0, 0.62, 0.10)),
    "green": ((0.0, 0.74, 0.16), (0.16, 1.0, 0.42)),
}


class Post:
    """Builds the parts; `lamps` holds each lens's object and middle."""

    def __init__(self):
        self.parts, self.materials, self.lamps = {}, {}, {}

    def add(self, name, points, faces, place=Matrix(), lean=(0.0, 0.0),
            bevel=0.0):
        if name not in self.materials:
            self.materials[name] = vehicle["material"](name, *MATERIALS[name])
        moved = []
        for point in points:
            p = place @ Vector(point)
            moved.append((p.x + lean[0] * p.z, p.y + lean[1] * p.z, p.z))
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(moved, [], faces)
        mesh.materials.append(self.materials[name])
        work = bmesh.new()
        work.from_mesh(mesh)
        bmesh.ops.recalc_face_normals(work, faces=work.faces)
        work.to_mesh(mesh)
        work.free()
        mesh.shade_smooth()
        mesh.set_sharp_from_angle(angle=math.radians(38.0))
        ob = bpy.data.objects.new(name, mesh)
        bpy.context.scene.collection.objects.link(ob)
        if bevel:
            edge = ob.modifiers.new("bevel", "BEVEL")
            edge.width, edge.segments = bevel, 4
            edge.limit_method, edge.harden_normals = "ANGLE", True
        self.parts[f"{name}_{len(self.parts)}"] = ob
        return ob

    def lathe(self, name, profile, place=Matrix(), lean=(0.0, 0.0)):
        """Turns a profile of (radius, height) round z."""
        n, points, faces = SIDES, [], []
        for radius, height in profile:
            for i in range(n):
                a = 2.0 * math.pi * i / n
                points.append((radius * math.cos(a), radius * math.sin(a),
                               height))
        for k in range(len(profile) - 1):
            for i in range(n):
                j = (i + 1) % n
                faces.append((k * n + i, k * n + j,
                              (k + 1) * n + j, (k + 1) * n + i))
        faces += [tuple(range(n)), tuple(range(len(points) - n, len(points)))]
        return self.add(name, points, faces, place, lean)

    def slab(self, name, length, width, corner, low, high, place, bevel):
        """A box with round corners."""
        ring = []
        for quarter, (sx, sy) in enumerate(((1, 1), (-1, 1), (-1, -1),
                                            (1, -1))):
            for i in range(13):
                a = math.pi / 2.0 * (quarter + i / 12.0)
                ring.append((sx * (length / 2 - corner) + corner * math.cos(a),
                             sy * (width / 2 - corner) + corner * math.sin(a)))
        n = len(ring)
        points = [(x, y, z) for z in (low, high) for x, y in ring]
        faces = [tuple(range(n)), tuple(range(n, 2 * n))]
        faces += [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)]
        self.add(name, points, faces, place, bevel=bevel)

    def visor(self, place):
        """A short hood round the far half of a lens."""
        points, faces, n = [], [], 40
        for i in range(n + 1):
            a = math.radians(-78.0 + 156.0 * i / n)
            lip = 0.05 + 0.17 * max(math.cos(a * 0.96), 0.0) ** 0.7
            for radius, height in ((LENS + 0.02, 0.0), (LENS + 0.02, lip),
                                   (LENS + 0.055, lip), (LENS + 0.055, 0.0)):
                points.append((radius * math.cos(a), radius * math.sin(a),
                               height))
        for i in range(n):
            for e in range(4):
                a, b = 4 * i + e, 4 * i + (e + 1) % 4
                faces.append((a, b, b + 4, a + 4))
        faces += [(0, 1, 2, 3), tuple(range(4 * n, 4 * n + 4))]
        self.add("visor", points, faces, place)

    def head(self, at):
        """The three lenses, red on the far side."""
        place = Matrix.Translation(at) @ Matrix.Rotation(-TILT, 4, "Y")
        length, width = 3 * PITCH + 0.16, 2 * LENS + 0.30
        self.slab("teal", length - 0.1, width - 0.1, 0.2, -0.3, 0.02, place,
                  0.08)
        self.slab("cream", length, width, 0.26, 0.0, 0.13, place, 0.05)
        self.slab("face", length - 0.13, width - 0.13, 0.2, 0.1, 0.145, place,
                  0.012)
        dome = [(LENS * math.cos(math.pi / 28 * i),
                 0.02 + 0.1 * math.sin(math.pi / 28 * i)) for i in range(14)]
        for k, name in enumerate(LIT):
            middle = place @ Matrix.Translation(((1 - k) * PITCH, 0.0, 0.14))
            self.lathe("chrome", [
                (LENS + 0.025, 0.0), (LENS + 0.025, 0.035),
                (LENS + 0.012, 0.05), (LENS - 0.012, 0.05),
                (LENS - 0.02, 0.02)], middle)
            lens = self.lathe(name, dome + [(0.002, 0.12)], middle)
            self.lamps[name] = (lens, middle @ Vector((0.0, 0.0, 0.07)))
            self.visor(middle)
        far = (place @ Matrix.Translation((1.17, 0.0, -0.17))
               @ Matrix.Rotation(math.pi / 2, 4, "Y"))
        self.lathe("teal", [(0.17, 0.0), (0.17, 0.1), (0.13, 0.18),
                            (0.06, 0.2)], far)
        self.lathe("chrome", [(0.09, 0.17), (0.1, 0.23), (0.07, 0.29),
                              (0.02, 0.31)], far)

    def build(self):
        # The foot is under 6 px wide: some sidewalks have only 5.
        self.lathe("concrete", [(0.32, 0.0), (0.32, 0.07), (0.295, 0.1)])
        self.lathe("teal", [(0.28, 0.09), (0.28, 0.2), (0.26, 0.28),
                            (0.225, 0.38), (0.21, 0.4)], lean=LEAN)
        low, band = 0.4, (TALL - 0.4) / 5
        for i in range(5):
            a, b = 0.21 - 0.004 * i, 0.206 - 0.004 * i
            self.lathe("teal" if i % 2 else "cream", [
                (a - 0.02, low), (a, low + 0.015),
                (b, low + band - 0.015), (b - 0.02, low + band)], lean=LEAN)
            low += band
        self.lathe("chrome", [(0.2, TALL - 0.03), (0.27, TALL),
                              (0.27, TALL + 0.1), (0.2, TALL + 0.15)],
                   lean=LEAN)
        self.lathe("teal", [(0.2, TALL + 0.1), (0.2, TALL + 0.3)], lean=LEAN)
        self.head(Vector((LEAN[0] * TALL + 1.12, LEAN[1] * TALL + 0.02,
                          TALL + 0.85)))
        return self.parts


def shine(lens, name):
    """Replaces a lens's material with its lit one, hot in the middle."""
    colour, hot = LIT[name]
    mesh = lens.data
    rim = mesh.attributes.new("rim", "FLOAT", "POINT")
    last = len(mesh.vertices) // SIDES - 1
    for i in range(len(mesh.vertices)):
        rim.data[i].value = 1.0 - i // SIDES / last
    made = bpy.data.materials.new("lit")
    made.use_nodes = True
    tree = made.node_tree
    tree.nodes.clear()
    place = tree.nodes.new("ShaderNodeAttribute")
    place.attribute_name = "rim"
    ramp = tree.nodes.new("ShaderNodeValToRGB")
    ends = ramp.color_ramp.elements
    ends[0].position, ends[0].color = 0.08, (*hot, 1.0)
    ends[1].position, ends[1].color = 0.80, (*colour, 1.0)
    light = tree.nodes.new("ShaderNodeEmission")
    out = tree.nodes.new("ShaderNodeOutputMaterial")
    tree.links.new(place.outputs["Fac"], ramp.inputs["Fac"])
    tree.links.new(ramp.outputs["Color"], light.inputs["Color"])
    tree.links.new(light.outputs["Emission"], out.inputs["Surface"])
    mesh.materials[0] = made


def glow(image, colour):
    """The lamp's halo, under the lens. Clear texels keep the colour, so
    filtering leaves no dark fringe."""
    width, height, data = image
    out = bytearray(data)
    rgb = [vehicle["encode"](c) for c in colour]
    inner, outer = 2.4 * TEXELS, 7.05 * TEXELS
    for y in range(height):
        for x in range(width):
            i = 4 * (y * width + x)
            r = math.hypot(x + 0.5 - width / 2, y + 0.5 - height / 2)
            fade = min(max((outer - r) / (outer - inner), 0.0), 1.0)
            under, top = 0.62 * fade * fade, out[i + 3] / 255.0
            alpha = top + under * (1.0 - top)
            for c in range(3):
                out[i + c] = rgb[c] if alpha < 0.004 else int(min(
                    (out[i + c] * top + rgb[c] * under * (1.0 - top)) / alpha
                    + 0.5, 255.0))
            out[i + 3] = int(alpha * 255.0 + 0.5)
    return width, height, bytes(out)


def sheet(cells, columns):
    """Joins the cells row by row; warns if one touches its border."""
    width, height = cells[0][:2]
    for n, (_, _, data) in enumerate(cells):
        edge = max(data[4 * (y * width + x) + 3] for y in range(height)
                   for x in range(width)
                   if min(x, y, width - 1 - x, height - 1 - y) < 2)
        if edge:
            print("WARNING cell", n, "reaches its border: alpha", edge)
    rows = [c[2][y * 4 * width:(y + 1) * 4 * width]
            for first in range(0, len(cells), columns)
            for y in range(height) for c in cells[first:first + columns]]
    return (width * columns, height * (len(cells) // columns), b"".join(rows))


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    out = os.path.join(os.path.abspath(args[0] if args else os.path.join(
        HERE, "..", "assets", "sprites")), "traffic_pole")
    post = Post()
    # The studio empties the scene before it asks for its model.
    vehicle["load_car"] = lambda spec, name: post.build()
    vehicle["dress"] = lambda *unused: None
    studio = vehicle["Studio"]("traffic_pole", None, 0)
    studio.camera.sensor_fit = "HORIZONTAL"
    camera = studio.scene.camera
    step = vehicle["FRAMES"] // HEADINGS

    with tempfile.TemporaryDirectory() as temp:
        path = os.path.join(temp, "cell.png")
        camera.location.xy = [v / METRE for v in MIDDLE]
        cells = []
        for heading in range(HEADINGS):
            studio.turn(heading * step)
            cells.append(studio.frame(CELL, round(CELL[0] * TEXELS), 256,
                                      path))
        vehicle["write_png"](out + ".png", sheet(cells, COLUMNS))

        # A lit lens, with whatever stands over it cut out.
        cells = []
        for ob in post.parts.values():
            ob.is_holdout = True
        for name, (lens, middle) in post.lamps.items():
            shine(lens, name)
            lens.is_holdout = False
            camera.location.xy = middle.xy
            cells.append(glow(studio.frame(
                LENS_CELL, round(LENS_CELL[0] * TEXELS), 64, path),
                LIT[name][0]))
            lens.is_holdout = True
            print("lens", name, *(round(v * METRE, 2) for v in middle.xy))
        vehicle["write_png"](out + "_lens.png", sheet(cells, len(cells)))

        for ob in post.parts.values():
            ob.is_holdout = False
        camera.location.xy = [v / METRE for v in MIDDLE]
        studio.cast_shadow()
        cells = []
        for heading in range(HEADINGS):
            studio.turn(heading * step)
            cells.append(vehicle["soften"](studio.frame(
                SHADOW_CELL, round(SHADOW_CELL[0] * vehicle["SHADOW_TEXELS"]),
                192, path)))
        vehicle["write_png"](out + "_shadow.png", sheet(cells, COLUMNS))


main()
