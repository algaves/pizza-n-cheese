"""Renders the props with height (DESIGN.md "Props with height").

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_props_3d.py -- [NAME ...] [--out DIR] [--samples N]

NAME is posts, signal, lamps, basil, fir or palm (default all) and DIR
assets/props/. The models, materials, sky and sun are those of
render_traffic_signal.py, render_street_lamp.py and render_trees.py, stood
upright and taken apart: strips for what stands or hangs, and pictures from
above. Needs Blender 4.3; no numpy, no downloads.

In a model 1 unit is 1 m. Posts: +x along, +y left. Trees: +x east, +y north.
"""

import math
import os
import sys
import tempfile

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


lamp = functions_of("render_street_lamp.py")
trees = functions_of("render_trees.py")
signal, vehicle = lamp["signal"], lamp["vehicle"]

METRE = 9.0                         # px
TEXELS = 8.0 / 3.0                  # per px
UPRIGHT = TEXELS / 2.0              # along what is always seen foreshortened
HEADINGS = 16
SUN = math.radians(135.0)           # from +x: north west
STRIP = 6.0                         # px, a pole's or an arm's width

# Posts, px. The middle of the signal's face, and how deep its box is.
POLE, ARM = 39.0, 45.0
FACE, DEPTH = Vector((16.0, 24.0, 51.0)), 5.4
TILT = signal["TILT"]
BOX = (29.4, 9.6)                   # of the face, in its plane
GLOBE = 48.0
LAMP_REACH, DOUBLE_REACH = 19.5, 16.8
POST_SHADOWS = {"signal": (140, (17, 23)), "lamp": (112, (0, 15)),
                "lamp_double": (148, (0, 0))}

# Trees: how much the crown is raised (m), its plane and the trunk's foot (px),
# and the turn between shapes.
TREES = {"basil": (2.3, 48.0, 0.0), "fir": (1.5, 40.0, 0.0),
         "palm": (2.9, 60.0, 45.0)}
SOIL = 5.0
TRUNK = 9.0                         # px, a trunk strip's width
CANOPY, POT, TREE_SHADOW = 60, 18, (96, (24, 24))


def metres(*values):
    return Vector([v / METRE for v in values])


class Post(lamp["Lamp"]):
    """Parts of the posts, upright."""

    def pole(self):
        path = [metres(0.0, 0.0, z) for z in (2.0, POLE / 2, POLE + 1.0)]
        self.bands(path, 0.215, 0.195, 5)

    def arm(self, way, reach, count, chrome):
        """From behind the pole's top up a bend and out to reach px."""
        def at(run, up):
            return metres(way.x * run, way.y * run, up)

        path = [at(-0.4, POLE)]
        for i in range(1, 9):       # a soft bend round the straight one
            t = i / 8.0
            path.append(at(-0.4 + 9.0 * t, POLE + 6.0 * (1.0 - (1.0 - t) ** 2)))
        path.append(at(reach, ARM))
        self.ball(at(-0.4, POLE))
        self.bands(path, 0.195, 0.175, count, first=1)
        self.collar(at(chrome, ARM), (way.x, way.y, 0.0), 0.185)

    def ball(self, at):
        turns = [math.pi * (0.02 + 0.96 * i / 24) for i in range(25)]
        self.lathe("teal", [(0.195 * math.sin(a), -0.195 * math.cos(a))
                            for a in turns], Matrix.Translation(at))

    def straight_arm(self, length, bend, count, chrome):
        """The same arm, unrolled along +y from 0 to length px."""
        path = [metres(0.0, y, 0.0) for y in (1.6, bend, length)]
        self.ball(path[0])
        self.bands(path, 0.195, 0.175, count, first=1)
        self.collar(metres(0.0, chrome, 0.0), (0.0, 1.0, 0.0), 0.185)

    def head(self, deep, dressed=True):
        """The signal's box, deep px, with its lamps if dressed."""
        place = (Matrix.Translation(FACE / METRE)
                 @ Matrix.Rotation(-TILT, 4, "Y"))
        half, wide, r = BOX[0] / 2 / METRE, BOX[1] / 2 / METRE, 0.07

        def ring(inset, z):
            return [(math.copysign(half - inset - r, math.cos(a))
                     + r * math.cos(a),
                     math.copysign(wide - inset - r, math.sin(a))
                     + r * math.sin(a), z)
                    for a in (math.pi / 2 * (q + (k + 0.0001) / 6.0002)
                              for q in range(4) for k in range(7))]
        if deep > 0.0:
            low = -deep / METRE
            self.skin("yellow", [ring(0.05, low), ring(0.0, low + 0.05),
                                 ring(0.0, -0.03)], place)
            for x in (-0.55, 0.55): # the seams between the sections
                self.skin("visor", [[(x + s * 0.014, y, z) for s, y in
                                     ((-1, -wide - 0.004), (1, -wide - 0.004),
                                      (1, wide + 0.004), (-1, wide + 0.004))]
                                    for z in (low + 0.03, -0.045)], place)
        if dressed:
            for i, name in enumerate(signal["LAMPS"]):
                self.lamp(name, place @ Matrix.Translation(
                    ((1 - i) * BOX[0] / 3 / METRE, 0.0, 0.0)))
        return self.parts

    def section(self, place):
        """Only the front of a section: its sides have their own picture."""
        side = BOX[0] / 3 / METRE
        wide = BOX[1] / METRE

        def ring(inset, z):
            x, y, r = side / 2 - 0.008 - inset, wide / 2 - inset, 0.07
            return [(math.copysign(x - r, math.cos(a)) + r * math.cos(a),
                     math.copysign(y - r, math.sin(a)) + r * math.sin(a), z)
                    for a in (math.pi / 2 * (q + (k + 0.0001) / 6.0002)
                              for q in range(4) for k in range(7))]
        self.skin("yellow", [ring(0.0, -0.045), ring(0.01, -0.02),
                             ring(0.035, 0.0)], place)

    def whole(self, name):
        """All of a post, to cast its shadow."""
        self.foot(0.0)
        self.pole()
        if name == "signal":
            way = Vector((FACE.x, FACE.y)).normalized()
            self.arm(way, 28.8, 4, 20.0)
            self.head(DEPTH)
        elif name == "lamp":
            self.arm(Vector((0.0, 1.0)), LAMP_REACH, 4, 14.0)
            self.lantern(metres(0.0, LAMP_REACH, GLOBE - 1.5))
        else:
            for side in (1.0, -1.0):
                self.arm(Vector((0.0, side)), DOUBLE_REACH, 4, 11.5)
                self.lantern(metres(0.0, side * DOUBLE_REACH, GLOBE - 1.5))
        return self.parts


class Tree(trees["Tree"]):
    """The same trees, with a tall trunk and a crown all the way round."""

    def build(self, name, turn):
        lift = TREES[name][0]
        self.lift, self.name = lift, name
        trees["TREES"][name] = (lambda z: 0.0, *trees["TREES"][name][1:])
        return super().build(name, turn)

    def add(self, layer, material, points, faces, shades=None):
        if layer == "canopy":
            up = Vector((0.0, 0.0, self.lift))
            points = [Vector(p) + up for p in points]
        elif material in ("bark", "trunk", "ring"):
            layer = "trunk"
        super().add(layer, material, points, faces, shades)

    def lathe(self, layer, material, profile, sides=48, wave=None):
        if layer == "base" and material == "bark":
            # As tall as the crown now is, thinner on its way up.
            top = TREES[self.name][1] / METRE
            first, thick = profile[0], profile[-2][0]
            profile = [first, profile[1], (thick, 1.1),
                       (thick * 0.86, top * 0.6), (thick * 0.8, top)]
        super().lathe(layer, material, profile, sides, wave)

    def skirt(self, radius, height, boughs, gap, turn, lift):
        """No bough is shorter: nothing has to show the tub from above."""
        super().skirt(radius, height, boughs, 0.0, turn, lift)

    def lobe(self, middle, radius, others):
        super().lobe(self.around(middle), radius,
                     [(self.around(at), r) for at, r in others])

    def ball(self, layer, material, at, radius, shade=0.5, sides=16, flat=1.0):
        if material == "under":
            at = self.around(at)
        super().ball(layer, material, at, radius, shade, sides, flat)

    def around(self, at):
        """The basil's six side lobes left a gap over the pot: closes it."""
        if math.hypot(at.x, at.y) < 0.1:
            return at
        turn = (math.atan2(at.y, at.x) - trees["LEAN"]
                + math.radians(140.0)) % (2.0 * math.pi)
        if turn > math.radians(320.0):
            turn -= 2.0 * math.pi
        out = trees["polar"](turn * 60.0 / 56.0, math.hypot(at.x, at.y))
        return Vector((out.x, out.y, at.z))

    def frond(self, turn, length, rise, fall, shade):
        """Longer below and shorter above, so that the crown is as open from
        straight above as the leaning one was."""
        long = length > 2.0
        super().frond(turn, length * (1.16 if long else 0.86), rise,
                      fall * (0.85 if long else 1.0), shade)

    def palm(self):
        """Its trunk is a stack of cups that ends at 3.55: more of them."""
        super().palm()
        for (layer, _), (points, _, _) in self.meshes.items():
            if layer == "trunk":
                stretch = (TREES["palm"][1] / METRE - 0.55) / 3.24
                for p in points:
                    p.z = 0.55 + (p.z - 0.55) * stretch


def studio_of(parts):
    """The vehicles' studio round what parts() builds."""
    # The studio empties the scene before it asks for its model.
    vehicle["load_car"] = lambda *unused: parts()
    vehicle["dress"] = lambda *unused: None
    studio = vehicle["Studio"]("prop", None, 0)
    studio.camera.sensor_fit = "HORIZONTAL"
    studio.turn(0)
    return studio


def turn_sun(studio, towards):
    """Brings the sun, and the sky, from the north west to an azimuth."""
    studio.turn((towards - SUN) * vehicle["FRAMES"] / (2.0 * math.pi))


def look(studio, at, back, up):
    """Puts the camera 20 m from a point, on the side `back` points to."""
    back, up = Vector(back).normalized(), Vector(up)
    across = up.cross(back).normalized()
    turn = Matrix((across, back.cross(across), back)).transposed()
    camera = studio.scene.camera
    camera.location = Vector(at) + back * 20.0
    camera.rotation_euler = turn.to_euler()


class Shop:
    """Renders to files."""

    def __init__(self, folder, samples, scratch):
        self.folder, self.samples = folder, samples
        self.path = os.path.join(scratch, "cell.png")

    def shot(self, studio, cell, size):
        """A cell of cell px in size texels, stretched if they disagree."""
        render = studio.scene.render
        render.pixel_aspect_x = 1.0
        render.pixel_aspect_y = (cell[1] / size[1]) / (cell[0] / size[0])
        if render.pixel_aspect_y < 1.0:     # Blender takes 1 at the least
            render.pixel_aspect_x = 1.0 / render.pixel_aspect_y
            render.pixel_aspect_y = 1.0
        studio.camera.ortho_scale = cell[0] / METRE
        render.resolution_x, render.resolution_y = size
        render.filepath = self.path
        studio.scene.cycles.samples = self.samples
        bpy.ops.render.render(write_still=True)
        return vehicle["read_image"](self.path)

    def save(self, name, image):
        vehicle["write_png"](os.path.join(self.folder, name + ".png"),
                             bled(image))
        print("wrote", name, image[0], image[1])


def bled(image):
    """Clear texels take the colour of their neighbours, so that filtering
    leaves no dark fringe."""
    width, height, data = image
    out = bytearray(data)
    known = {i for i in range(width * height) if data[4 * i + 3] > 8}
    for _ in range(2):
        found = {}
        for i in range(width * height):
            if i in known:
                continue
            x, y = i % width, i // width
            near = [n for n in ((x > 0) and i - 1, (x < width - 1) and i + 1,
                                (y > 0) and i - width,
                                (y < height - 1) and i + width)
                    if n is not False and n in known]
            if near:
                found[i] = [sum(out[4 * n + c] for n in near) // len(near)
                            for c in range(3)]
        for i, tone in found.items():
            out[4 * i:4 * i + 3] = bytes(tone)
        known |= found.keys()
    return width, height, bytes(out)


def symmetric(image, shade):
    """The same on both sides of the axis, as it turns to the eye. shade(v) is
    the light left at a height, 0 at the top."""
    width, height, data = image
    out = bytearray(data)
    linear, encode = vehicle["LINEAR"], vehicle["encode"]
    for y in range(height):
        light = shade((y + 0.5) / height)
        for x in range(width):
            a, b = 4 * (y * width + x), 4 * (y * width + width - 1 - x)
            alphas = data[a + 3] / 255.0, data[b + 3] / 255.0
            total = sum(alphas)
            if total > 0.0:
                for c in range(3):
                    out[a + c] = encode(light * (
                        linear[data[a + c]] * alphas[0]
                        + linear[data[b + c]] * alphas[1]) / total)
            out[a + 3] = int(total / 2.0 * 255.0 + 0.5)
    return width, height, bytes(out)


def filled(image):
    """Opaque: its rounded corners take the nearest colour in their row."""
    width, height, data = image
    out = bytearray(data)
    good = [[x for x in range(width) if data[4 * (y * width + x) + 3] > 250]
            for y in range(height)]
    rows = [y for y in range(height) if good[y]]
    for y in range(height):
        row = min(rows, key=lambda r: abs(r - y))
        for x in range(width):
            i, near = 4 * (y * width + x), min(good[row],
                                               key=lambda g: abs(g - x))
            if out[i + 3] <= 250:
                k = 4 * (row * width + near)
                out[i:i + 3] = data[k:k + 3]
            out[i + 3] = 255
    return width, height, bytes(out)


def stacked(images):
    return (images[0][0], sum(i[1] for i in images),
            b"".join(i[2] for i in images))


def upright(shop, studio, name, width, low, high, shade):
    """A strip from low to high px, seen from where the sun is."""
    look(studio, (0.0, 0.0, (low + high) / 2 / METRE), (-1.0, 1.0, 0.0),
         (0.0, 0.0, 1.0))
    size = round(width * TEXELS), round((high - low) * UPRIGHT)
    shop.save(name, symmetric(shop.shot(studio, (width, high - low), size),
                              shade))


def above(studio, x, y):
    look(studio, metres(x, y, 90.0), (0.0, 0.0, 1.0), (0.0, 1.0, 0.0))


def posts(shop):
    def foot():
        post = Post()
        post.foot(0.0)
        return post.parts

    studio = studio_of(foot)
    above(studio, 0, 0)
    shop.save("post_foot", shop.shot(studio, (7.5, 7.5), (20, 20)))

    def pole():
        post = Post()
        post.pole()
        return post.parts

    upright(shop, studio_of(pole), "post_pole", STRIP, 0.0, POLE,
            lambda v: 1.0 - 0.3 * v ** 1.5)


def arm(shop, name, length, bend, count, chrome):
    def parts():
        post = Post()
        post.straight_arm(length, bend, count, chrome)
        return post.parts

    studio = studio_of(parts)
    turn_sun(studio, math.pi / 2)   # along it
    above(studio, 0.0, length / 2)
    shop.save(name, symmetric(
        shop.shot(studio, (STRIP, length), (16, round(length * TEXELS))),
        lambda v: 1.0))


def cast(shop, name):
    """A post's shadow, for each heading."""
    cell, middle = POST_SHADOWS[name]
    studio = studio_of(lambda: Post().whole(name))
    studio.cast_shadow()
    above(studio, *middle)
    cells = []
    for heading in range(HEADINGS):
        studio.turn(heading * vehicle["FRAMES"] // HEADINGS)
        cells.append(vehicle["soften"](shop.shot(studio, (cell, cell),
                                                 (cell, cell))))
    shop.save(name + "_shadow", signal["sheet"](cells, 4))


def lamps(shop):
    arm(shop, "lamp_arm", 23.4, 10.4, 4, 17.8)

    def globe():
        post = Post()
        post.lantern(metres(0.0, 0.0, GLOBE - 1.5))
        return post.parts

    studio = studio_of(globe)
    above(studio, 0, 0)
    shop.save("lamp_head", shop.shot(studio, (12, 12), (32, 32)))
    cast(shop, "lamp")
    cast(shop, "lamp_double")


def sides(shop):
    """The four sides of the signal's box, each square to the camera."""
    studio = studio_of(lambda: Post().head(DEPTH, dressed=False))
    tilt = Matrix.Rotation(-TILT, 3, "Y")
    face = tilt @ Vector((0.0, 0.0, 1.0))
    middle = (FACE - face * DEPTH / 2) / METRE
    images = []
    for way, width in ((Vector((-1, 0, 0)), BOX[1]), (Vector((1, 0, 0)), BOX[1]),
                       (Vector((0, 1, 0)), BOX[0]), (Vector((0, -1, 0)), BOX[0])):
        back = tilt @ way
        turn_sun(studio, math.atan2(back.y, back.x))
        look(studio, middle, back, face)
        images.append(filled(shop.shot(studio, (width, DEPTH), (80, 16))))
    shop.save("signal_sides", stacked(images))


def traffic_signal(shop):
    arm(shop, "signal_arm", 32.7, 10.4, 4, 23.5)
    sides(shop)
    cast(shop, "signal")

    cell, size = (36, 18), (96, 48)
    post = None

    def face():
        nonlocal post
        post = Post()
        return post.head(0.0)

    studio = studio_of(face)
    above(studio, FACE.x, FACE.y)
    cells = []
    for heading in range(HEADINGS):
        studio.turn(heading * vehicle["FRAMES"] // HEADINGS)
        cells.append(shop.shot(studio, cell, size))
    shop.save("signal_head", signal["sheet"](cells, 4))

    # The lit lamps by their own light alone: each lens, and then its hood,
    # with all that hides them cut out, over a glow.
    signal["TEXELS"] = TEXELS
    studio.scene.world, studio.sun.hide_render = None, True
    cells = []
    for lens, hoods, (name, tones) in zip(post.lenses, post.hoods,
                                          signal["LAMPS"].items()):
        signal["colour"](lens, tones[2:])
        signal["shine"](lens)
        lit = vehicle["material"](name, tones[2], 0.0, 1.0, 0.0, 1.0)
        for ob in hoods:
            ob.data.materials[0] = lit
        layers = []
        for shown in ((lens,), hoods):
            for ob in post.parts.values():
                ob.is_holdout = ob not in shown
            layers.append(shop.shot(studio, cell, size))
        points = [v.co for v in lens.data.vertices]
        x, y = (sum(p[k] for p in points) / len(points) * METRE
                for k in (0, 1))
        print("lens", name, round(x, 2), round(y, 2))
        cells.append(signal["join"](*layers, (
            (x - FACE.x + cell[0] / 2) * TEXELS,
            (FACE.y + cell[1] / 2 - y) * TEXELS), tones[2]))
    shop.save("signal_lens", signal["sheet"](cells, 3))


def tree(shop, name):
    _, plane, turn = TREES[name]
    canopies, shadows = [], []
    side, middle = TREE_SHADOW
    for shape in range(4):
        studio = studio_of(lambda: Tree(shape).build(
            name, shape * math.radians(turn)))
        trees["measure"](name, shape, studio.parts)

        def show(layer):
            for part, ob in studio.parts.items():
                ob.visible_camera = part.startswith(layer)
                # The crown must not blacken what is below it: the strip has
                # its own shade, and the pot shows where the crown is not.
                ob.hide_render = layer != "canopy" and part.startswith(
                    "canopy")

        above(studio, 0, 0)
        show("canopy")
        canopies.append(shop.shot(studio, (CANOPY, CANOPY), (160, 160)))
        if shape == 0:
            show("base")
            for ob in (o for p, o in studio.parts.items() if "trunk_" in p):
                ob.hide_render = True
            shop.save(f"tree_{name}_pot",
                      shop.shot(studio, (POT, POT), (48, 48)))
            show("trunk")
            upright(shop, studio, f"tree_{name}_trunk", TRUNK, SOIL, plane,
                    lambda v: 1.0 - 0.4 * (1.0 - v) ** 2)
        for ob in studio.parts.values():
            ob.hide_render = False
        studio.cast_shadow()
        above(studio, middle[0], -middle[1])
        shadows.append(vehicle["soften"](shop.shot(studio, (side, side),
                                                   (128, 128))))
    shop.save(f"tree_{name}_canopy", trees["row"](canopies))
    shop.save(f"tree_{name}_shadow", trees["row"](shadows))


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    options = {"--out": os.path.join(HERE, "..", "assets", "props"),
               "--samples": "256"}
    for option in options:
        if option in args:
            i = args.index(option)
            options[option] = args[i + 1]
            del args[i:i + 2]
    out = os.path.abspath(options["--out"])
    os.makedirs(out, exist_ok=True)
    with tempfile.TemporaryDirectory() as scratch:
        shop = Shop(out, int(options["--samples"]), scratch)
        jobs = {"posts": posts, "lamps": lamps, "signal": traffic_signal}
        for name in args or (*jobs, *TREES):
            if name in jobs:
                jobs[name](shop)
            else:
                tree(shop, name)


main()
