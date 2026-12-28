"""Renders the crates as solids and the cone's sheets (DESIGN.md "Crates and
cones").

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_crates.py -- [crate] [heavy_crate] [cone_stand]
        [cone_fall] [--out DIR] [--samples N]

Default all, in assets/props/. The shapes and the places in the pictures are
those of crate_parts.py; the wood, steel and plastic, those of
render_props_real.py; the sun and the sky, the vehicles'. Needs Blender 4.3;
no numpy, no downloads. In a model 1 unit is 1 px, x is along the body and y to
the left of it.
"""

import math
import os
import random
import sys
import tempfile

import bpy
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path.insert(0, HERE)
import crate_parts as P             # noqa: E402


def functions_of(script):
    """A sibling script's definitions, without running it."""
    path = os.path.join(HERE, script)
    scope = {"__file__": path}
    with open(path) as source:
        exec(source.read().rsplit("\nmain()", 1)[0], scope)
    return scope


posts = functions_of("render_posts.py")
tall, vehicle, METRE = posts["tall"], posts["vehicle"], posts["METRE"]
real = functions_of("render_props_real.py")
box, cyl, add = real["box"], real["cyl"], real["add"]
plain, lin = real["Mat"], real["lin"]
FILL = 1.3                          # of the light, for the sides away from it


class OwnMat(plain):
    """A material that stays with its object as it is turned."""

    def __init__(self, *args, **named):
        super().__init__(*args, **named)
        self.pos = self.node("ShaderNodeTexCoord").outputs["Object"]


def around(ob, axis, degrees):
    ob.rotation_euler["xyz".index(axis)] = math.radians(degrees)
    return ob


def made(build):
    """A studio round what build() adds to the scene."""
    def parts():
        random.seed(7)
        build()
        return {ob.name: ob for ob in bpy.context.scene.objects}

    studio = tall["studio_of"](parts)
    studio.camera.clip_end = 2000.0
    # Few rays each: the samples of a texel are many.
    for material in bpy.data.materials:
        for node in material.node_tree.nodes:
            if node.type in ("BEVEL", "AMBIENT_OCCLUSION"):
                node.samples = 2
    cycles = studio.scene.cycles
    cycles.max_bounces, cycles.diffuse_bounces = 3, 2
    return studio


def filled(image):
    """Opaque: what the soft edges leave clear takes the nearest colour."""
    width, height, data = image
    out = bytearray(data)
    known = [data[4 * i + 3] > 100 for i in range(width * height)]
    edge = [i for i, is_known in enumerate(known) if is_known]
    while edge:
        found = []
        for i in edge:
            out[4 * i + 3] = 255
            x, y = i % width, i // width
            for n, inside in ((i - 1, x > 0), (i + 1, x < width - 1),
                              (i - width, y > 0),
                              (i + width, y < height - 1)):
                if inside and not known[n]:
                    known[n] = True
                    out[4 * n:4 * n + 3] = out[4 * i:4 * i + 3]
                    found.append(n)
        edge = found
    return width, height, bytes(out)


# ---- Crates -----------------------------------------------------------------

def wooden():
    """The top is that of render_props_real.py's crate, and every side has its
    frame, boards and brace. Only the south side has all of its detail."""
    up = P.CRATES["crate"][1]
    wx = real["wood"]("wx", "a98153", "6b492a", (.06, .7, .7))
    wy = real["wood"]("wy", "a27d51", "644527", (.7, .06, .7))
    wz = real["wood"]("wz", "a27d51", "644527", (.7, .7, .06))
    wd = real["wood"]("wd", "b28b5c", "73512f", (.35, .35, .35))
    nail = real["iron"]()
    box(plain("dark").done(lin("20160e")), -12, -12, 12, 12, 0, up - 5)
    w = 22 / 5
    for i in range(5):
        x0, x1 = -11 + i * w + .25, -11 + (i + 1) * w - .25
        box(wy, x0, -11, x1, 11, up - 6, up - 3.6 + random.uniform(-.3, .3),
            .5)
        box(wz, x0, -12.4 + random.uniform(-.3, .3), x1, -10, 4, up - 4, .5)
    box(wd, -14, -2.4, 14, 2.4, up - 4, up - 1.2, .6, math.pi / 4)
    for s in (-1, 1):
        for low, high in ((up - 5, up), (0, 5)):
            box(wx, -16, s * 13.5 - 2.5, 16, s * 13.5 + 2.5, low, high, .7)
            box(wy, s * 13.5 - 2.5, -10.8, s * 13.5 + 2.5, 10.8, low, high,
                .7)
        for t in (-1, 1):
            box(wz, s * 13.5 - 2.5, t * 13.5 - 2.5, s * 13.5 + 2.5,
                t * 13.5 + 2.5, 5.1, up - 5.1, .6)
    # The side's brace, from corner to corner of its panel.
    slope = math.degrees(math.atan2(up - 10, 22))
    around(box(wd, -12.2, -14.8, 12.2, -12, up / 2 - 2.2, up / 2 + 2.2, .6),
           "y", -slope)
    for x in (-13.5, 13.5):
        for y in (-13.5, 13.5):
            cyl(nail, x, y, up, up + .5, .9, bevel=.2)
        for z in (2.5, up - 2.5):
            around(cyl(nail, x, -16.2, z - .3, z + .3, .9, bevel=.2), "x", 90)
    for x in (-7.5, 0, 7.5):
        cyl(nail, x, x, up - 1.2, up - .7, .75, bevel=.2)
        z = up / 2 + x * math.tan(math.radians(slope))
        around(cyl(nail, x, -15, z - .3, z + .3, .75, bevel=.2), "x", 90)


def steel():
    up = P.CRATES["heavy_crate"][1]
    body = real["steel"]("body", "465663")
    frame = real["steel"]("frame", "7b8487", .8)
    plate = real["steel"]("plate", "b58d38", .7)
    bolt = real["iron"]("bolt", "8b8780")
    box(body, -24, -21.5, 24, 24, 0, up - 8, .8)
    box(frame, -27.5, -3, 27.5, 3, up - 9, up - 4, .9, math.pi / 4)
    box(frame, -27.5, -3, 27.5, 3, up - 9, up - 4.2, .9, -math.pi / 4)
    box(plate, -7, -7, 7, 7, up - 9, up - 2, 1.1, math.pi / 4)
    for s in (-1, 1):
        for low, high in ((up - 8.5, up), (0, 7)):
            box(frame, -28, s * 24.5 - 3.5, 28, s * 24.5 + 3.5, low, high, 1.1)
            box(frame, s * 24.5 - 3.5, -21, s * 24.5 + 3.5, 21, low, high, 1.1)
        for t in (-1, 1):
            box(frame, s * 24.5 - 3.5, t * 24.5 - 3.5, s * 24.5 + 3.5,
                t * 24.5 + 3.5, 7.1, up - 8.6, 1.0)
        slope = math.degrees(math.atan2(up - 14, 42))
        around(box(frame, -23, -24 - .1 * s, 23, -19, up / 2 - 2.5,
                   up / 2 + 2.5, .9), "y", s * slope)
        for t in (-8, 8):
            cyl(bolt, t, s * 24.5, up, up + 1.4, 1.6, bevel=.5)
            cyl(bolt, s * 24.5, t, up, up + 1.4, 1.6, bevel=.5)
            z = up / 2 + s * (up / 2 - 3.5)
            around(cyl(bolt, t, -28.6, z - .7, z + .7, 1.5, bevel=.5), "x", 90)
    around(box(plate, -5.5, -26, 5.5, -20, up / 2 - 5.5, up / 2 + 5.5, 1.0),
           "y", 45)
    for x, z in ((3.6, 0), (-3.6, 0), (0, 3.6), (0, -3.6)):
        z += up / 2
        around(cyl(bolt, x, -26.5, z - .6, z + .6, 1.2, bevel=.4), "x", 90)
    for sx in (-1, 1):
        for sy in (-1, 1):
            corner_plate(plate, bolt, Matrix.Translation((0, 0, up - .5))
                         @ Matrix.Diagonal((sx, sy, 1, 1)), 28, 28, 13)
            cyl(bolt, sx * 3.6, sy * 3.6, up - 2, up - .8, 1.3, bevel=.4)
        for sz in (-1, 1):          # on the south side: right, up, out
            corner_plate(plate, bolt, Matrix((
                (sx, 0, 0, 0), (0, 0, -1, -27.5), (0, sz, 0, up / 2),
                (0, 0, 0, 1))), 28, up / 2, 11)


def corner_plate(plate, bolt, place, x, y, leg):
    """A triangle over the frame's corner, with three bolts."""
    bm = real["bmesh"].new()
    ops = real["bmesh"].ops
    face = bm.faces.new([bm.verts.new((*p, 0.0)) for p in
                         ((x, y), (x - leg, y), (x, y - leg))])
    out = ops.extrude_face_region(bm, geom=[face])["geom"]
    ops.translate(bm, vec=(0, 0, 1.5), verts=[
        v for v in out if isinstance(v, real["bmesh"].types.BMVert)])
    bm.transform(place)
    ops.recalc_face_normals(bm, faces=bm.faces)
    add(bm, plate, bevel=.5)
    turn = place.to_3x3().col[2].to_track_quat("Z", "Y")
    k = leg / 13
    for a, b in ((3.5, 3.5), (9, 3), (3, 9)):
        at = place @ Vector((x - a * k, y - b * k, 1.9))
        ob = cyl(bolt, 0, 0, -.6, .6, 1.5, bevel=.5)
        ob.location = at
        ob.rotation_mode = "QUATERNION"
        ob.rotation_quaternion = turn


def crate(shop, name, build):
    half, up = P.CRATES[name]
    wide, high = P.block(name)
    width = wide * P.COLUMNS
    rows = P.LIGHTS // P.COLUMNS
    sheet = bytearray(b"\0\0\0\xff" * (width * high * rows))
    studio = made(build)
    fill = posts["fill_light"](studio)
    fill.rotation_mode = "QUATERNION"
    fill.rotation_quaternion = Vector((0, -1, 0)).to_track_quat("Z", "Y")
    for cell, (left, top, w, h, across, down) in P.cells(name).items():
        side = 0 if cell == "top" else -90
        if cell == "top":
            tall["look"](studio, (0, 0, up + 40), (0, 0, 1), (0, 1, 0))
        else:
            tall["look"](studio, (0, -half - 40, up / 2), (0, -1, 0),
                         (0, 0, 1))
        for light in range(P.LIGHTS):
            turn = 22.5 * light
            studio.turn((turn + side) * vehicle["FRAMES"] / 360.0)
            # 225 degrees clockwise of east is the sun's north west.
            fill.data.energy = 0.0 if cell == "top" else FILL * (
                1.0 - math.cos(math.radians(turn - 225.0))) / 2.0
            image = filled(shop.shot(
                studio, (across * METRE, down * METRE), (w, h)))
            if cell == "side":      # the ground is dark, and near
                image = posts["shaded"](image, lambda v: 1.0 - 0.4 * v ** 3)
            posts["paste"](sheet, width, image, light % P.COLUMNS * wide
                           + left, light // P.COLUMNS * high + top)
    save(shop, name, width, high * rows, sheet)


def save(shop, name, width, height, sheet):
    vehicle["write_png"](os.path.join(shop.folder, name + ".png"),
                         (width, height, bytes(sheet)))
    print("wrote", name, width, height)


# ---- The cone ---------------------------------------------------------------

def cone():
    """Upright. Its base is first, under an empty that poses it all."""
    real["Mat"] = OwnMat
    base = real["plastic"]("base", "7c3216", .3, .75)
    orange = real["plastic"]("orange", "f4641a", .12)
    white = real["plastic"]("white", "f1eee4", .12, .4)
    dark = OwnMat("hole").done(lin("1c120c"))
    k = P.BASE
    parts = [box(base, -k, -k, k, k, 0, P.PLATE, P.CORNER / 2)]

    def radius(z):
        return P.FOOT + (P.TIP - P.FOOT) * (z - P.PLATE) / (P.TALL - P.PLATE)

    for low, high, mat in ((P.PLATE, 5.2, orange), (5.2, 10.4, white),
                           (10.4, P.TALL, orange)):
        parts.append(cyl(mat, 0, 0, low, high, radius(low), radius(high),
                         smooth=True))
    parts.append(cyl(dark, 0, 0, P.TALL, P.TALL + .05, .42))
    parts.append(cyl(dark, 0, 0, -.05, .3, 3.5))    # the hollow, from below
    return parts


def cone_studio():
    parts = []

    def build():
        parts.extend(cone())
        frame = bpy.data.objects.new("frame", None)
        bpy.context.scene.collection.objects.link(frame)
        for ob in parts:
            ob.parent = frame
        parts.append(frame)

    studio = made(build)
    fill = posts["fill_light"](studio)  # straight down, for the shaded side
    fill.data.energy = 0.5
    return studio, parts[-1], parts[:-1]


def pose(frame, tilt, roll):
    """crate_parts.posed() as a matrix."""
    o, x, y, z = (Vector(p) for p in P.posed(
        [(0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1)], tilt, roll))
    place = Matrix((x - o, y - o, z - o)).transposed().to_4x4()
    place.translation = o
    frame.matrix_world = place


def eye_view(studio, cell, away, degrees):
    """The game's own eye: over the ground, looking straight down, away px off
    towards an angle clockwise of x, with the body in the middle."""
    camera, ob = studio.camera, studio.scene.camera
    a = math.radians(degrees)
    x, y = away * math.cos(a), -away * math.sin(a)
    camera.type = "PERSP"
    camera.sensor_width = 36.0
    camera.lens = 36.0 * P.EYE / cell
    camera.shift_x, camera.shift_y = -x / cell, -y / cell
    ob.location, ob.rotation_euler = (x, y, P.EYE), (0, 0, 0)


def cell_of(shop, studio, texels):
    return tall["bled"](shop.shot(studio, (1, 1), (texels, texels)))


def put(sheet, width, image, column, row):
    side, _, data = image
    for y in range(side):
        k = 4 * ((row * side + y) * width + column * side)
        sheet[k:k + 4 * side] = data[4 * y * side:4 * (y + 1) * side]


def cone_stand(shop):
    """Rows 0 to 6: the cone without its base, leaning along x, a row for each
    lean; row 7: the base alone, from right above. Columns are lights."""
    studio, frame, parts = cone_studio()
    pose(frame, 0.0, 0.0)
    texels = P.STAND_TEXELS
    width, height = texels * P.LIGHTS, texels * (P.RINGS + 1)
    sheet = bytearray(4 * width * height)
    for row in range(P.RINGS + 1):
        base = row == P.RINGS
        for i, ob in enumerate(parts):
            ob.visible_camera = (i == 0) == base
        eye_view(studio, P.STAND_CELL, 0.0 if base else P.lean(row) * P.EYE,
                 180.0)
        for light in range(P.LIGHTS):
            studio.turn(light * vehicle["FRAMES"] / P.LIGHTS)
            put(sheet, width, cell_of(shop, studio, texels), light, row)
    save(shop, "cone_stand", width, height, sheet)


def cone_fall(shop):
    """Six blocks, 3 to a row, one for each pose: a column for each light and
    a row for each side the eye is on. The tip is towards x."""
    studio, frame, _ = cone_studio()
    texels = P.FALL_TEXELS
    width = texels * P.FALL_LIGHTS * P.FALL_COLUMNS
    height = texels * P.FALL_VIEWS * (len(P.POSES) // P.FALL_COLUMNS)
    sheet = bytearray(4 * width * height)
    for i, (_, tilt, roll, lean) in enumerate(P.POSES):
        pose(frame, tilt, roll)
        for view in range(P.FALL_VIEWS):
            eye_view(studio, P.FALL_CELL, lean * P.EYE,
                     360.0 * view / P.FALL_VIEWS)
            for light in range(P.FALL_LIGHTS):
                studio.turn(light * vehicle["FRAMES"] / P.FALL_LIGHTS)
                put(sheet, width, cell_of(shop, studio, texels),
                    i % P.FALL_COLUMNS * P.FALL_LIGHTS + light,
                    i // P.FALL_COLUMNS * P.FALL_VIEWS + view)
    save(shop, "cone_fall", width, height, sheet)


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    options = {"--out": os.path.join(HERE, "..", "assets", "props"),
               "--samples": "128"}
    for option in options:
        if option in args:
            i = args.index(option)
            options[option] = args[i + 1]
            del args[i:i + 2]
    out = os.path.abspath(options["--out"])
    os.makedirs(out, exist_ok=True)
    jobs = {"crate": lambda shop: crate(shop, "crate", wooden),
            "heavy_crate": lambda shop: crate(shop, "heavy_crate", steel),
            "cone_stand": cone_stand, "cone_fall": cone_fall}
    with tempfile.TemporaryDirectory() as scratch:
        shop = tall["Shop"](out, int(options["--samples"]), scratch)
        for name in args or jobs:
            jobs[name](shop)


main()
