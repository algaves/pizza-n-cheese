"""Renders the traffic signal (DESIGN.md "Sprites").

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_traffic_signal.py -- [OUT_DIR]

Default assets/sprites/: traffic_signal.png (lamps off, 16 headings),
traffic_signal_shadow.png and traffic_signal_lens.png (the top lamp lit red,
amber and green, with its glow). Uses the vehicles' sky, sun and camera, from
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
CELL = (39, 39)                     # px
MIDDLE = (14.5, 14.5)               # of a post or shadow cell, from the foot
SHADOW_CELL = (120, 120)
LENS_CELL = (24, 24)

LEAN = 0.70                         # of the post: m along x per m up
TOP, REACH, BEND = 3.0, 2.7, 0.7    # the arm
TILT = math.radians(45.0)           # of the lamps, back from facing up
LENS = 0.55                         # radius of the top one
RISE = 0.13                         # of its dome
SCALES = (1.0, 0.82, 0.68)          # of the lamps, from the top
PEEK = (0.62, 0.53)                 # of a lower rim, past the one above
DROP = (1.0, 0.86)                  # between lamps
SIDES, RINGS = 160, 44              # of a lens, dense for the mark on it

# Base colour (linear), metallic, roughness, clear coat, emission.
MATERIALS = {
    "chrome": ((0.75, 0.78, 0.82), 1.0, 0.1, 0.0, 0.0),
    "concrete": ((0.36, 0.34, 0.31), 0.0, 0.85, 0.0, 0.0),
    "visor": ((0.012, 0.012, 0.014), 0.0, 0.3, 0.3, 0.0),
    "cream": ((0.84, 0.72, 0.5), 0.0, 0.25, 1.0, 0.0),
    "teal": ((0.0, 0.23, 0.26), 0.35, 0.25, 1.0, 0.0),
    "dark": ((0.012, 0.013, 0.015), 0.0, 0.12, 0.6, 0.0),
    "amber": ((0.10, 0.036, 0.002), 0.0, 0.15, 0.6, 0.05),
    "green": ((0.002, 0.05, 0.02), 0.0, 0.15, 0.6, 0.05),
}
# The lens, its hot middle and its mark.
LIT = {
    "red": ((1.0, 0.006, 0.003), (1.0, 0.20, 0.12), (1.0, 0.80, 0.72)),
    "amber": ((1.0, 0.36, 0.0), (1.0, 0.72, 0.14), (1.0, 1.0, 1.0)),
    "green": ((0.0, 0.62, 0.14), (0.10, 0.95, 0.36), (0.85, 1.0, 0.90)),
}


class Signal:
    """Builds the parts. `lens` is the top one and `centre` its middle."""

    def __init__(self):
        self.parts, self.materials = {}, {}
        self.lens = self.centre = None

    def add(self, name, points, faces, place=Matrix(), lean=0.0):
        if name not in self.materials:
            self.materials[name] = vehicle["material"](name, *MATERIALS[name])
        moved = []
        for point in points:
            p = place @ Vector(point)
            moved.append((p.x + lean * p.z, p.y, p.z))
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
        self.parts[f"{name}_{len(self.parts)}"] = ob
        return ob

    def skin(self, name, rings, place=Matrix(), lean=0.0):
        """Joins rings of points of equal length and closes the ends."""
        n = len(rings[0])
        faces = [(k * n + i, k * n + (i + 1) % n,
                  (k + 1) * n + (i + 1) % n, (k + 1) * n + i)
                 for k in range(len(rings) - 1) for i in range(n)]
        last = (len(rings) - 1) * n
        faces += [tuple(range(n)), tuple(range(last, last + n))]
        return self.add(name, [p for ring in rings for p in ring], faces,
                        place, lean)

    def lathe(self, name, profile, place=Matrix(), lean=0.0):
        """Turns a profile of (radius, height) round z."""
        turns = [2.0 * math.pi * i / 64 for i in range(64)]
        self.skin(name, [[(r * math.cos(a), r * math.sin(a), z)
                          for a in turns] for r, z in profile], place, lean)

    def sweep(self, name, path, radii):
        """A round tube along a path."""
        rings, side = [], Vector((1.0, 0.0, 0.0))
        for k, p in enumerate(path):
            t = path[min(k + 1, len(path) - 1)] - path[max(k - 1, 0)]
            t.normalize()
            side = (side - t * side.dot(t)).normalized()
            up = t.cross(side)
            turns = [2.0 * math.pi * i / 40 for i in range(40)]
            rings.append([p + (side * math.cos(a) + up * math.sin(a))
                          * radii[k] for a in turns])
        self.skin(name, rings)

    def bands(self, path, thick, thin, count, first=0):
        """Cream and teal bands of equal length along a path; `first` is 1 to
        start with teal."""
        run = [0.0]
        for a, b in zip(path, path[1:]):
            run.append(run[-1] + (b - a).length)

        def at(distance):
            for k in range(1, len(run)):
                if distance <= run[k]:
                    return path[k - 1].lerp(path[k], (distance - run[k - 1])
                                            / (run[k] - run[k - 1]))
            return path[-1]

        for band in range(count):
            steps = [run[-1] * (band + part) / count for part in
                     (0.0, 0.04, 0.15, 0.3, 0.45, 0.6, 0.75, 0.88, 0.96, 1.0)]
            radii = [thick + (thin - thick) * s / run[-1] for s in steps]
            radii[0] -= 0.02
            radii[-1] -= 0.02
            self.sweep("teal" if (band + first) % 2 else "cream",
                       [at(s) for s in steps], radii)

    def hood(self, name, radius, deep, thick, place):
        """A visor round the far side of a lens, deepest at the top."""
        points, faces, n = [], [], 60
        for i in range(n + 1):
            part = 2.0 * i / n - 1.0
            a = math.radians(105.0 * part)
            lip = 0.03 + deep * max(math.cos(math.pi / 2 * part), 0.0) ** 0.7
            for r, z in ((radius, 0.0), (radius, lip), (radius + thick, lip),
                         (radius + thick, 0.0)):
                points.append((r * math.cos(a), r * math.sin(a), z))
        for i in range(n):
            for e in range(4):
                a, b = 4 * i + e, 4 * i + (e + 1) % 4
                faces.append((a, b, b + 4, a + 4))
        faces += [(0, 1, 2, 3), tuple(range(4 * n, 4 * n + 4))]
        self.add(name, points, faces, place)

    def lamp(self, at, scale, glass):
        """A striped drum with its hood. Returns the lens and its middle."""
        place = (Matrix.Translation(at) @ Matrix.Rotation(-TILT, 4, "Y")
                 @ Matrix.Scale(scale, 4))
        self.lathe("teal", [(0.1, -0.62), (0.3, -0.6), (0.48, -0.53),
                            (0.6, -0.41), (0.65, -0.27), (0.66, -0.2)], place)
        self.lathe("cream", [(0.64, -0.2), (0.67, -0.18), (0.67, 0.06),
                             (0.64, 0.08)], place)
        self.lathe("teal", [(0.64, 0.08), (0.67, 0.1), (0.67, 0.3),
                            (0.64, 0.32)], place)
        self.lathe("cream", [(0.64, 0.3), (0.70, 0.33), (0.70, 0.4),
                             (0.67, 0.43), (0.5, 0.43)], place)
        front = place @ Matrix.Translation((0.0, 0.0, 0.41))
        self.hood("teal", LENS + 0.065, 0.30, 0.045, front)
        self.hood("visor", LENS + 0.035, 0.27, 0.03, front)
        self.lathe("chrome", [(LENS + 0.05, 0.38), (LENS + 0.05, 0.43),
                              (LENS + 0.03, 0.455), (LENS - 0.005, 0.455),
                              (LENS - 0.02, 0.42)], place)
        rings = []
        for k in range(RINGS, -1, -1):
            f = max(k / RINGS, 0.001) * math.pi / 2
            rings.append([(LENS * math.sin(f) * math.cos(a),
                           LENS * math.sin(f) * math.sin(a),
                           0.42 + RISE * math.cos(f))
                          for a in (2.0 * math.pi * i / SIDES
                                    for i in range(SIDES))])
        lens = self.skin(glass, rings, place)
        return (lens, [(p[0] / LENS, p[1] / LENS) for r in rings for p in r],
                place @ Vector((0.0, 0.0, 0.42 + RISE / 2)))

    def foot(self, lean):
        """A bolted bell foot, under 6 px wide: some sidewalks have only 5."""
        self.lathe("concrete", [(0.32, 0.0), (0.32, 0.07), (0.295, 0.1)])
        self.lathe("teal", [(0.28, 0.09), (0.28, 0.2), (0.262, 0.28),
                            (0.235, 0.38), (0.22, 0.4)], lean=lean)
        for i in range(6):
            a = math.pi / 3 * (i + 0.5)
            self.lathe("chrome", [(0.03, 0.0), (0.03, 0.05), (0.012, 0.07)],
                       Matrix.Translation((0.285 * math.cos(a),
                                           0.285 * math.sin(a), 0.07)))

    def neck(self, lean, top, bend, reach):
        """The way from the foot up, round the bend and out to the left."""
        low = top - bend
        path = [Vector((lean * z, 0.0, z)) for z in (0.4, 0.2 + low / 2, low)]
        for i in range(1, 17):
            a = math.pi / 2 * i / 16
            z = low + bend * math.sin(a)
            path.append(Vector((lean * z, bend * (1.0 - math.cos(a)), z)))
        return path + [Vector((lean * top, reach, top))]

    def collar(self, at, along, radius):
        turned = Vector(along).to_track_quat("Z", "X").to_matrix().to_4x4()
        self.lathe("chrome", [(radius - 0.03, -0.11), (radius + 0.045, -0.08),
                              (radius + 0.045, 0.08), (radius - 0.03, 0.11)],
                   Matrix.Translation(at) @ turned)

    def build(self):
        self.foot(LEAN)
        self.bands(self.neck(LEAN, TOP, BEND, REACH - 0.5), 0.22, 0.18, 9)
        self.collar((LEAN * TOP, REACH - 0.84, TOP), (0.0, 1.0, 0.0), 0.185)

        # Three lamps in depth: each rim shows PEEK past the one above.
        def rim(scale):
            return scale * (0.41 + 0.70) * math.cos(TILT)

        at = [Vector((LEAN * TOP, REACH, TOP))]
        for i in range(2):
            edge = at[i].x - rim(SCALES[i]) - PEEK[i]
            at.append(Vector((edge + rim(SCALES[i + 1]), REACH,
                              at[i].z - DROP[i])))
        made = [self.lamp(*each) for each in
                zip(at, SCALES, ("dark", "amber", "green"))]
        self.lens, self.flat, self.centre = made[0]
        # The shell that joins them, behind.
        back = Vector((math.sin(TILT), 0.0, -math.cos(TILT))) * 0.2
        a, b, c = (p + back * s for p, s in zip(at, SCALES))
        self.sweep("teal", [a, a.lerp(b, 0.5), b, b.lerp(c, 0.5), c],
                   [0.52, 0.48, 0.43, 0.39, 0.35])
        return self.parts


def mark(name, x, y):
    """How much of the mark is at a point of the lens, x up and y left in
    radii: a bar on red, an arrow on green, nothing on amber."""
    if name == "red":
        outside = max(abs(x + 0.08) - 0.17, abs(y) - 0.60)
    elif name == "green":
        outside = max(abs(x + 0.85 * abs(y) - 0.28) - 0.24, abs(y) - 0.58)
    else:
        return 0.0
    return min(max(0.5 - outside / 0.05, 0.0), 1.0)


def shine(signal, name):
    """Lights the top lens, hot in the middle, with its mark."""
    mesh = signal.lens.data
    lit = mesh.attributes.get("lit")
    if lit is None:
        lit = mesh.attributes.new("lit", "FLOAT_COLOR", "POINT")
        made = bpy.data.materials.new("lit")
        made.use_nodes = True
        tree = made.node_tree
        tree.nodes.clear()
        colour = tree.nodes.new("ShaderNodeAttribute")
        colour.attribute_name = "lit"
        light = tree.nodes.new("ShaderNodeEmission")
        out = tree.nodes.new("ShaderNodeOutputMaterial")
        tree.links.new(colour.outputs["Color"], light.inputs["Color"])
        tree.links.new(light.outputs["Emission"], out.inputs["Surface"])
        mesh.materials[0] = made
    for i, (x, y) in enumerate(signal.flat):
        heat = 1.0 - vehicle["smooth"](0.05, 0.90, math.hypot(x, y))
        ink = mark(name, x, y)
        lit.data[i].color = (*((b + (h - b) * heat) * (1.0 - ink) + m * ink
                               for b, h, m in zip(*LIT[name])), 1.0)


def glow(image, colour):
    """The lamp's halo, under the lens and too weak to light the lamps below.
    Clear texels keep the colour, so filtering leaves no dark fringe."""
    width, height, data = image
    out = bytearray(data)
    rgb = [vehicle["encode"](c) for c in colour]
    for y in range(height):
        for x in range(width):
            i = 4 * (y * width + x)
            r = math.hypot((x + 0.5 - width / 2) * 1.45,
                           y + 0.5 - height / 2) / TEXELS
            fade = min(max((9.0 - r) / 4.5, 0.0), 1.0)
            under, top = 0.42 * fade * fade, out[i + 3] / 255.0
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
        HERE, "..", "assets", "sprites")), "traffic_signal")
    signal = Signal()
    # The studio empties the scene before it asks for its model.
    vehicle["load_car"] = lambda spec, name: signal.build()
    vehicle["dress"] = lambda *unused: None
    studio = vehicle["Studio"]("traffic_signal", None, 0)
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

        # The lit lens, with the hood that stands over it cut out.
        for ob in signal.parts.values():
            ob.is_holdout = ob is not signal.lens
        camera.location.xy = signal.centre.xy
        cells = []
        for name in LIT:
            shine(signal, name)
            cells.append(glow(studio.frame(
                LENS_CELL, round(LENS_CELL[0] * TEXELS), 64, path),
                LIT[name][0]))
        print("lens", *(round(v * METRE, 2) for v in signal.centre.xy))
        vehicle["write_png"](out + "_lens.png", sheet(cells, len(cells)))

        for ob in signal.parts.values():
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
