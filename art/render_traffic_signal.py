"""Renders the traffic signal (DESIGN.md "Sprites").

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_traffic_signal.py -- [OUT_DIR [SAMPLES]]

Default assets/sprites/: traffic_signal.png (lamps off, 16 headings),
traffic_signal_shadow.png and traffic_signal_lens.png (red, amber and green,
each lit in its own place in a cell of the post's size, with the light on its
hood and a small glow). Uses the vehicles' sky, sun and camera, from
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

LEAN = 0.70                         # of the post: m along x per m up
TOP, REACH, BEND = 3.0, 2.7, 0.7    # the arm
TILT = math.radians(27.0)           # of the head, back from facing up
SIDE = 1.1                          # of each of its three square sections
AHEAD = -0.30                       # of its middle, from the arm's end
FACE = 0.17                         # of the sections, over the arm
LENS = 0.44                         # radius
RISE = 0.07                         # of its dome
HOOD = 0.50                         # its depth at the top
FLARE = 1.10                        # of its lip
DOT = 0.170                         # between the LEDs of a lens
TINGE = 0.72                        # of a lit lens on its hood
SIDES, RINGS = 160, 44              # of a lens, dense for the LEDs on it

# Base colour (linear), metallic, roughness, clear coat, emission.
MATERIALS = {
    "chrome": ((0.75, 0.78, 0.82), 1.0, 0.1, 0.0, 0.0),
    "concrete": ((0.36, 0.34, 0.31), 0.0, 0.85, 0.0, 0.0),
    "visor": ((0.012, 0.012, 0.014), 0.0, 0.3, 0.3, 0.0),
    "cream": ((0.84, 0.72, 0.5), 0.0, 0.25, 1.0, 0.0),
    "teal": ((0.0, 0.23, 0.26), 0.35, 0.25, 1.0, 0.0),
    "yellow": ((0.80, 0.42, 0.012), 0.0, 0.3, 0.8, 0.0),
}
# Each lamp from the top: its lens and its LEDs, off and lit.
LAMPS = {
    "red": ((0.085, 0.004, 0.003), (0.20, 0.022, 0.016),
            (1.0, 0.008, 0.004), (1.0, 0.36, 0.26)),
    "amber": ((0.105, 0.036, 0.001), (0.24, 0.095, 0.008),
              (1.0, 0.43, 0.0), (1.0, 0.92, 0.50)),
    "green": ((0.002, 0.050, 0.018), (0.012, 0.13, 0.055),
              (0.0, 0.66, 0.16), (0.42, 1.0, 0.62)),
}


class Signal:
    """Builds the parts. `lenses` are the three, from the top,
    and `hoods` what stands round each."""

    def __init__(self):
        self.parts, self.materials = {}, {}
        self.lenses, self.hoods = [], []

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

    def hood(self, name, radius, thick, place):
        """A deep tube round the far side of a lens, open below."""
        points, faces, n = [], [], 60
        for i in range(n + 1):
            part = 2.0 * i / n - 1.0
            a = math.radians(125.0 * part)
            lip = 0.03 + HOOD * max(math.cos(math.pi / 2 * part), 0.0) ** 0.6
            wide = radius * (1.0 + (FLARE - 1.0) * lip / HOOD)
            for r, z in ((radius, 0.0), (wide, lip), (wide + thick, lip),
                         (radius + thick, 0.0)):
                points.append((r * math.cos(a), r * math.sin(a), z))
        for i in range(n):
            for e in range(4):
                a, b = 4 * i + e, 4 * i + (e + 1) % 4
                faces.append((a, b, b + 4, a + 4))
        faces += [(0, 1, 2, 3), tuple(range(4 * n, 4 * n + 4))]
        return self.add(name, points, faces, place)

    def section(self, place):
        """One square box of the head, with rounded corners and edges."""
        def ring(inset, z):
            half, r = SIDE / 2 - 0.012 - inset, 0.09
            return [(math.copysign(half - r, math.cos(a)) + r * math.cos(a),
                     math.copysign(half - r, math.sin(a)) + r * math.sin(a), z)
                    for a in (math.pi / 2 * (q + (k + 0.0001) / 6.0002)
                              for q in range(4) for k in range(7))]
        self.skin("yellow", [ring(0.05, -0.40), ring(0.0, -0.34),
                             ring(0.0, -0.05), ring(0.012, -0.018),
                             ring(0.045, 0.0)], place)

    def lamp(self, name, place):
        """A section with its lens, dark ring, hood and screws."""
        self.section(place)
        self.lathe("visor", [(LENS + 0.075, -0.02), (LENS + 0.075, 0.025),
                             (LENS + 0.05, 0.04), (LENS - 0.005, 0.04),
                             (LENS - 0.02, 0.0)], place)
        self.hoods.append((self.hood("yellow", LENS + 0.058, 0.03, place),
                           self.hood("visor", LENS + 0.036, 0.022, place)))
        for i in range(4):
            a = math.pi / 4 + i * math.pi / 2
            spot = Matrix.Translation((0.66 * math.cos(a), 0.66 * math.sin(a),
                                       -0.01))
            self.lathe("chrome", [(0.034, 0.0), (0.034, 0.02), (0.015, 0.035)],
                       place @ spot)
        rings = []
        for k in range(RINGS, -1, -1):
            f = max(k / RINGS, 0.001) * math.pi / 2
            rings.append([(LENS * math.sin(f) * math.cos(a),
                           LENS * math.sin(f) * math.sin(a),
                           0.02 + RISE * math.cos(f))
                          for a in (2.0 * math.pi * i / SIDES
                                    for i in range(SIDES))])
        self.materials[name] = lens_material(name)
        lens = self.skin(name, rings, place)
        self.lenses.append(lens)
        colour(lens, LAMPS[name][:2])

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
        self.collar((LEAN * TOP, REACH - 0.70, TOP), (0.0, 1.0, 0.0), 0.185)

        # One rigid head, slanted so that it shows its face to the sky.
        head = (Matrix.Translation((LEAN * TOP + AHEAD, REACH, TOP))
                @ Matrix.Rotation(-TILT, 4, "Y"))
        for i, name in enumerate(LAMPS):
            self.lamp(name, head @ Matrix.Translation(((1 - i) * SIDE, 0.0,
                                                       FACE)))
        # The bracket: a black clamp on its side, held at both seams.
        for x in (-SIDE / 2, SIDE / 2):
            self.sweep("visor", [head @ Vector((x * f, y, 0.0)) for f, y in
                                 ((0.0, -0.70), (0.5, -0.70), (0.95, -0.66),
                                  (1.0, -0.60), (1.0, -0.48))], [0.06] * 5)
        return self.parts


def lens_material(name):
    """Takes its colour from the mesh. Rough, so that the sky does not make a
    lamp that is off look lit."""
    made = vehicle["material"](name, (0.0, 0.0, 0.0), 0.0, 0.6, 0.0, 0.0)
    tree = made.node_tree
    shader = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
    shader.inputs["Specular IOR Level"].default_value = 0.12
    colours = tree.nodes.new("ShaderNodeAttribute")
    colours.attribute_name = "led"
    for slot in ("Base Color", "Emission Color"):
        tree.links.new(colours.outputs["Color"], shader.inputs[slot])
    return made


def shine(lens):
    """Lights a lens: only its own colour is left of it."""
    tree = lens.data.materials[0].node_tree
    shader = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
    tree.links.remove(shader.inputs["Base Color"].links[0])
    shader.inputs["Specular IOR Level"].default_value = 0.0
    shader.inputs["Emission Strength"].default_value = 1.0


def colour(lens, colours):
    """Paints the LEDs, few and large: smaller ones would flicker in the
    game, which has no mipmaps."""
    mesh = lens.data
    led = mesh.attributes.get("led") or mesh.attributes.new(
        "led", "FLOAT_COLOR", "POINT")
    row = DOT * math.sqrt(3.0) / 2.0
    for k in range(RINGS + 1):
        r = LENS * math.sin(max((RINGS - k) / RINGS, 0.001) * math.pi / 2)
        for i in range(SIDES):
            a = 2.0 * math.pi * i / SIDES
            x, y = r * math.cos(a), r * math.sin(a)
            near = 1.0
            for v in (math.floor(x / row), math.floor(x / row) + 1):
                shift = (v % 2) / 2.0
                u = (round(y / DOT - shift) + shift) * DOT
                if math.hypot(u, v * row) < LENS - 0.04:
                    near = min(near, math.hypot(x - v * row, y - u))
            dot = 1.0 - vehicle["smooth"](0.034, 0.070, near)
            heat = 0.4 * (1.0 - vehicle["smooth"](0.0, 0.8, r / LENS))
            dot = max(dot, heat)
            led.data[k * SIDES + i].color = (
                *(b + (d - b) * dot for b, d in zip(*colours)), 1.0)


def join(lens, hood, centre, rgb):
    """The lit lens and the light on its hood, over a small halo. Clear texels
    keep the colour, so that filtering leaves no dark fringe."""
    width, height, data = lens
    out = bytearray(data)
    flat = [vehicle["encode"](c) for c in rgb]
    for y in range(height):
        for x in range(width):
            i = 4 * (y * width + x)
            r = math.hypot((x + 0.5 - centre[0]) * 1.08,
                           y + 0.5 - centre[1]) / TEXELS
            fade = min(max((7.5 - r) / 3.0, 0.0), 1.0)
            tone, alpha = flat, 0.0
            for over, cover in ((flat, 0.34 * fade * fade),
                                (hood[2][i:i + 3],
                                 TINGE * hood[2][i + 3] / 255.0),
                                (data[i:i + 3], data[i + 3] / 255.0)):
                total = cover + alpha * (1.0 - cover)
                if total > 0.002:
                    tone = [(o * cover + t * alpha * (1.0 - cover)) / total
                            for o, t in zip(over, tone)]
                alpha = total
            out[i:i + 3] = bytes(int(min(v, 255.0) + 0.5) for v in tone)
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
    samples = int(args[1]) if len(args) > 1 else 256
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
            cells.append(studio.frame(CELL, round(CELL[0] * TEXELS), samples,
                                      path))
        vehicle["write_png"](out + ".png", sheet(cells, COLUMNS))

        # The lit lenses, from the same place and by their own light alone:
        # each one, and then its hood, with all that hides them cut out.
        cells = []
        world, studio.scene.world = studio.scene.world, None
        studio.sun.hide_render = True
        for lens, hoods, (name, tones) in zip(signal.lenses, signal.hoods,
                                              LAMPS.items()):
            colour(lens, tones[2:])
            shine(lens)
            lit = vehicle["material"](name, tones[2], 0.0, 1.0, 0.0, 1.0)
            for ob in hoods:
                ob.data.materials[0] = lit
            layers = []
            for shown in ((lens,), hoods):
                for ob in signal.parts.values():
                    ob.is_holdout = ob not in shown
                layers.append(studio.frame(CELL, round(CELL[0] * TEXELS),
                                           samples // 2, path))
            points = [v.co for v in lens.data.vertices]
            x, y = (sum(p[k] for p in points) / len(points) * METRE
                    for k in (0, 1))
            print("lens", name, round(x, 2), round(y, 2))
            cells.append(join(*layers, (
                (x - MIDDLE[0] + CELL[0] / 2) * TEXELS,
                (MIDDLE[1] + CELL[1] / 2 - y) * TEXELS), tones[2]))
        studio.sun.hide_render = False
        studio.scene.world = world
        vehicle["write_png"](out + "_lens.png", sheet(cells, len(cells)))

        for ob in signal.parts.values():
            ob.is_holdout = False
        studio.cast_shadow()
        cells = []
        for heading in range(HEADINGS):
            studio.turn(heading * step)
            cells.append(vehicle["soften"](studio.frame(
                SHADOW_CELL, round(SHADOW_CELL[0] * vehicle["SHADOW_TEXELS"]),
                samples * 3 // 4, path)))
        vehicle["write_png"](out + "_shadow.png", sheet(cells, COLUMNS))


main()
