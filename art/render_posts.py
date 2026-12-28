"""Renders the posts as solids (DESIGN.md "Posts as solids").

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_posts.py -- [faces] [shadows] [--out DIR] [--samples N]

Default both, in assets/props/: posts.png, every face of the street lamps and
the signal square to the camera in each of 8 lights; posts_lit.png, the lit
lenses; and the three posts' shadows. The shapes and the places in the pictures
are those of post_parts.py; the materials, sky and sun, those of
render_traffic_signal.py. Needs Blender 4.3; no numpy, no downloads.

In a model 1 unit is 1 m and the axes are the part's frame.
"""

import math
import os
import sys
import tempfile

import bpy
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path.insert(0, HERE)
import post_parts as P              # noqa: E402


def functions_of(script):
    """A sibling script's definitions, without running it."""
    path = os.path.join(HERE, script)
    scope = {"__file__": path}
    with open(path) as source:
        exec(source.read().rsplit("\nmain()", 1)[0], scope)
    return scope


tall = functions_of("render_props_3d.py")
signal, vehicle, METRE = tall["signal"], tall["vehicle"], tall["METRE"]
metres = tall["metres"]
signal["LENS"] = 0.42               # so that the ring fits under the brow

X, Y, Z = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))
TO_HEAD = (Matrix.Translation(Vector(P.FACE) / METRE)
           @ Matrix.Rotation(-P.TILT, 4, "Y"))
BANDS = (7.2, 12.8, 18.4)           # where the arm's stripes begin, px out
FILL = 1.3                          # of the light, for the sides away from it
FAR = 30.0                          # px: longer than any arm


class Solid(tall["Post"]):
    """The parts, with square sections. Lengths in px."""

    def slab(self, name, half, low, high, place=Matrix(), edge=0.35,
             soft=0.6):
        """A box from low to high up its axis, with softened edges."""
        a, b = half

        def ring(inset, z):
            r = max(soft - inset, 0.05)
            return [metres(math.copysign(a - inset - r, math.cos(t))
                           + r * math.cos(t),
                           math.copysign(b - inset - r, math.sin(t))
                           + r * math.sin(t), z)
                    for t in (math.pi / 2 * (q + (k + 0.0001) / 6.0002)
                              for q in range(4) for k in range(7))]
        return self.skin(name, [ring(edge, low), ring(edge * 0.3,
                                                      low + edge * 0.3),
                                ring(0.0, low + edge), ring(0.0, high - edge),
                                ring(edge * 0.3, high - edge * 0.3),
                                ring(edge, high)], place)

    def foot(self, *unused):
        k = P.FOOT
        self.slab("concrete", (k, k), -0.4, 0.95)
        self.slab("teal", (k - 0.15, k - 0.15), 0.8, P.FOOT_TOP, edge=0.5,
                  soft=0.9)
        for x in (-1, 1):
            for y in (-1, 1):
                self.lathe("chrome", [(0.045, 0.0), (0.045, 0.03),
                                      (0.02, 0.05)], Matrix.Translation(
                    metres(x * 2.05, y * 2.05, P.FOOT_TOP - 0.1)))

    def pole(self):
        k, count = P.POLE, 5
        step = (P.POLE_TOP - P.FOOT_TOP) / count
        return [self.slab("teal" if i % 2 else "cream", (k, k),
                          P.FOOT_TOP + i * step, P.FOOT_TOP + (i + 1) * step,
                          edge=0.2) for i in range(count)]

    def neck(self, turn=Matrix(), start=-4.0, end=14.0):
        """Past its two ends, so that they are cut and not round."""
        place = (turn @ Matrix.Translation(metres(P.BEND[0], 0, P.BEND[1]))
                 @ Matrix.Rotation(math.pi / 2 - P.SLOPE, 4, "Y"))
        self.slab("teal", (P.POLE, P.POLE), start, end, place)

    def arm(self, turn=Matrix(), start=0.0, end=FAR):
        place = (turn @ Matrix.Translation(metres(0, 0, P.ARM))
                 @ Matrix.Rotation(math.pi / 2, 4, "Y"))
        k, tones = P.POLE, ("teal", "cream", "teal", "cream")
        stops = (start, *BANDS, FAR)
        for tone, a, b in zip(tones, stops, stops[1:]):
            if a < end:
                self.slab(tone, (k, k), a, min(b, end), place, edge=0.2)
        self.slab("chrome", (k + 0.02, k + 0.02), BANDS[0] - 0.7,
                  BANDS[0] + 0.7, place, edge=0.3)

    def head(self, *unused):
        """The box with its three lamps. The brows are kept apart."""
        a, b = P.HEAD
        self.slab("yellow", (a, b), -P.DEEP, 0.0, TO_HEAD, edge=0.4)
        for x in (-P.PITCH / 2, P.PITCH / 2):   # between the sections
            self.slab("visor", (0.14, b + 0.03), -P.DEEP + 0.3, 0.02,
                      TO_HEAD @ Matrix.Translation(metres(x, 0, 0)), 0.02,
                      0.1)
        self.brows = []
        for i, name in enumerate(signal["LAMPS"]):
            place = TO_HEAD @ Matrix.Translation(
                metres((1 - i) * P.PITCH, 0, 0))
            self.lamp(name, place)
            low, high = P.BROW_AT
            for tone, x0, x1 in (("visor", low, low + 0.25),
                                 ("yellow", low + 0.2, high)):
                self.brows.append(self.slab(
                    tone, ((x1 - x0) / 2, P.BROW), -0.3, P.BROW_OUT,
                    place @ Matrix.Translation(metres((x0 + x1) / 2, 0, 0)),
                    0.1, 0.1))
        return self.parts

    def section(self, *unused):
        """The head is one box."""

    def hood(self, *unused):
        """The brows are in place of these."""

    def whole(self, name):
        """All of a post, to cast its shadow."""
        self.foot()
        self.pole()
        for turn in {"signal": (P.SIGNAL_TURN,), "lamp": (90.0,),
                     "lamp_double": (90.0, -90.0)}[name]:
            way = Matrix.Rotation(math.radians(turn), 4, "Z")
            self.neck(way, 0.0, math.hypot(P.OUT, P.ARM - P.BEND[1]))
            self.arm(way, P.OUT, P.REACH[name])
            if name != "signal":
                self.lantern(way @ metres(P.REACH[name], 0.0, 46.5))
        if name == "signal":
            self.head()
        return self.parts


tall["Post"] = Solid                # cast() makes that one's shadow


def shots():
    """Each group of parts, and its pictures: the middle, px, the way out of
    the face, the picture's up, and the side that turns with the light."""
    c, s = math.cos(P.TILT), math.sin(P.TILT)
    face, long = Vector((-s, 0, c)), Vector((c, 0, s))
    a, b = P.HEAD

    def head(x, y, out):
        return Vector(P.on_head(x, y, out))

    def foot(post):
        post.foot()
        return post.pole()          # its shade is on the foot

    def brows(post):
        post.head()
        return [ob for ob in post.parts.values() if ob not in post.brows[2:4]]

    def lantern(post):
        post.lantern(metres(0.0, 0.0, 46.5))

    way, over = Vector((math.cos(P.SLOPE), 0, math.sin(P.SLOPE))), Vector(
        (-math.sin(P.SLOPE), 0, math.cos(P.SLOPE)))
    neck = Vector((-P.POLE, 0, P.POLE_TOP)) + way * P.NECK / 2
    arm = Vector((P.ARM_FROM + P.ARM_CELL / 2, 0, P.ARM))
    k, mid = P.POLE, sum(P.BROW_AT) / 2
    (r0, z0), (r1, z1), _ = P.GLOBE
    flat = math.cos(math.pi / 8)
    lean = math.atan2((r1 - r0) * flat, z1 - z0)
    return (
        (foot, {"foot_top": (Z * P.FOOT_TOP, Z, Y, 0),
                "foot_side": (Vector((0, -P.FOOT, P.FOOT_TOP / 2)), -Y, Z,
                              -90)}),
        (lambda post: post.pole() and None,
         {"pole": (Vector((0, -k, (P.FOOT_TOP + P.POLE_TOP) / 2)), -Y, Z,
                   -90)}),
        (Solid.arm, {"arm_top": (arm + Z * k, Z, Y, 0),
                     "arm_side": (arm - Y * k, -Y, Z, -90)}),
        (Solid.neck, {"neck_top": (neck, over, Y, 0),
                      "neck_side": (neck - over * k - Y * k, -Y, over, -90)}),
        (lambda post: post.head() and post.brows, {
            "head_face": (head(0, 0, 0), face, Y, 180),
            "head_side": (head(0, -b, -P.DEEP / 2), -Y, face, -90),
            "head_far": (head(a, 0, -P.DEEP / 2), long, face, 0),
            "head_near": (head(-a, 0, -P.DEEP / 2), -long, face, 180)}),
        (brows, {
            "brow_out": (head(P.BROW_AT[1], 0, P.BROW_OUT / 2), long, face, 0),
            "brow_under": (head(P.BROW_AT[0], 0, P.BROW_OUT / 2), -long, face,
                           180),
            "brow_front": (head(mid, 0, P.BROW_OUT), face, long, 180)}),
        (lantern, {
            "globe_top": (Z * 50.0, Z, Y, 0),
            "globe_side": (Vector(((r0 + r1) / 2 * flat, 0, (z0 + z1) / 2)),
                           Vector((math.cos(lean), 0, -math.sin(lean))),
                           Vector((math.sin(lean), 0, math.cos(lean))), 0)}))


def filled(image):
    """Opaque: what the soft edges leave clear takes the nearest colour."""
    width, height, data = image
    good = [(i % width, i // width) for i in range(width * height)
            if data[4 * i + 3] > 100]
    out = bytearray(data)
    for i in range(width * height):
        if data[4 * i + 3] <= 100:
            at = i % width, i // width
            x, y = min(good, key=lambda p: math.dist(p, at))
            k = 4 * (y * width + x)
            out[4 * i:4 * i + 3] = data[k:k + 3]
        out[4 * i + 3] = 255
    return width, height, bytes(out)


def fill_light(studio):
    """A weak light from the camera, for what looks away from the sun."""
    lamp = bpy.data.lights.new("fill", "SUN")
    lamp.color = (1.0, 0.95, 0.86)
    lamp.use_shadow = False
    fill = bpy.data.objects.new("fill", lamp)
    studio.scene.collection.objects.link(fill)
    fill.visible_glossy = False     # or each side has a glint
    return fill


def paste(sheet, wide, image, left, top):
    """Puts a picture in a sheet, with its own edge again all round it."""
    width, height, data = image
    for y in range(-1, height + 1):
        row = min(max(y, 0), height - 1) * width
        for x in range(-1, width + 1):
            i = 4 * (row + min(max(x, 0), width - 1))
            k = 4 * ((top + y) * wide + left + x)
            sheet[k:k + 4] = data[i:i + 4]


def shaded(image, light):
    """light(v) is what is left of the light at a height, 0 at the top."""
    width, height, data = image
    out = bytearray(data)
    for y in range(height):
        k = light((y + 0.5) / height)
        for i in range(4 * y * width, 4 * (y + 1) * width):
            if i % 4 < 3:
                out[i] = vehicle["encode"](vehicle["LINEAR"][data[i]] * k)
    return width, height, bytes(out)


def faces(shop):
    (wide, high), (columns, rows) = P.BLOCK, P.BLOCKS
    width = wide * columns
    sheet = bytearray(b"\0\x50\x58\xff" * (width * high * rows))
    for build, views in shots():
        post = Solid()
        hidden = []

        def parts():
            hidden.extend(build(post) or ())
            return post.parts

        studio = tall["studio_of"](parts)
        for ob in hidden:           # they still cast their shade
            ob.visible_camera = False
        fill = fill_light(studio)
        for name, (middle, out, up, side) in views.items():
            fill.rotation_mode = "QUATERNION"
            fill.rotation_quaternion = out.to_track_quat("Z", "Y")
            flat = math.hypot(out.x, out.y)
            away = math.degrees(math.atan2(out.y, out.x)) - side
            left, top, across, down, w, h = P.CELLS[name]
            tall["look"](studio, middle / METRE, out, up)
            for block in range(columns * rows):
                studio.turn((45.0 * block + side) * vehicle["FRAMES"] / 360.0)
                # 225 degrees clockwise of east is the sun's north west.
                fill.data.energy = FILL * flat * (1.0 - math.cos(
                    math.radians(45.0 * block - away - 225.0))) / 2.0
                image = filled(shop.shot(studio, (w, h), (across, down)))
                if name == "pole":
                    image = shaded(image, lambda v: 1.0 - 0.3 * v ** 2)
                paste(sheet, width, image, block % columns * wide + left,
                      block // columns * high + top)
    vehicle["write_png"](os.path.join(shop.folder, "posts.png"),
                         (width, high * rows, bytes(sheet)))
    lit(shop)


def lit(shop):
    """The lenses by their own light, over a glow that ends inside the cell,
    and the underside of the lit one's brow."""
    side, post = P.LIT_CELL, Solid()
    studio = tall["studio_of"](post.head)
    studio.scene.world, studio.sun.hide_render = None, True
    signal["TEXELS"] = side / P.LIT * 6.4 / 7.5
    wide, high = 3 * side, side + 9
    sheet = bytearray(4 * wide * high)
    for i, (lens, tones) in enumerate(zip(post.lenses,
                                          signal["LAMPS"].values())):
        signal["colour"](lens, tones[2:])
        signal["shine"](lens)
        for ob in post.parts.values():
            ob.visible_camera = ob is lens
        tall["look"](studio, Vector(P.on_head((1 - i) * P.PITCH, 0, 0))
                     / METRE, TO_HEAD.to_3x3() @ Z, Y)
        image = shop.shot(studio, (P.LIT, P.LIT), (side, side))
        clear = (side, side, bytes(4 * side * side))
        image = signal["join"](image, clear, (side / 2, side / 2), tones[2])
        for y in range(side):
            k = 4 * (y * wide + i * side)
            sheet[k:k + 4 * side] = image[2][4 * y * side:4 * (y + 1) * side]
        across, down = P.CELLS["brow_under"][2:4]
        under = b"".join(
            bytes([*(vehicle["encode"](min(c * 0.8 + 0.02, 1.0)
                                       * (0.35 + 0.65 * (y + 0.5) / down)
                                       * (1.0 - 0.6 * abs(
                                           (x + 0.5) / across * 2 - 1) ** 2))
                     for c in tones[2]), 255])
            for y in range(down) for x in range(across))
        paste(sheet, wide, (across, down, under), i * side + 1, side + 2)
    vehicle["write_png"](os.path.join(shop.folder, "posts_lit.png"),
                         (wide, high, bytes(sheet)))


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
        shop = tall["Shop"](out, int(options["--samples"]), scratch)
        if not args or "faces" in args:
            faces(shop)
        if not args or "shadows" in args:
            for name in ("signal", "lamp", "lamp_double"):
                tall["cast"](shop, name)


main()
