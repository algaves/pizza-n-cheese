"""Renders the guide of a round (DESIGN.md "Delivery markers"): in
assets/icons/ mark_base.png, mark_door.png, mark_beach.png and mark_park.png,
which lie on the ground at a stop, always upright on the screen; in assets/hud/ arrow.png, which
turns to the target, with arrow_base.png, arrow_door.png and arrow_beach.png and
arrow_park.png to lay over it, never turned, and count_pizza.png and count_money.png for beside
the numbers.

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_markers.py -- [--out DIR] [--samples N] [--only NAME ...]

DIR is assets/ by default. The symbols are small models that lean back to show
their front, on a plate of domed enamel that takes their shadow; an order's mark is a
plain ring with a tinted inside. Uses the
instrument's shapes and studio (render_hud.py). Needs Blender 4.3; no numpy, no
downloads.
"""

import math
import os
import sys
import tempfile

from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.path.join(HERE, "render_hud.py")
hud = {"__file__": SCRIPT}
with open(SCRIPT) as source:
    exec(source.read().rsplit("\nmain()", 1)[0], hud)

parts, vehicle = hud["parts"], hud["vehicle"]
rounded, move, polar = hud["rounded"], hud["move"], hud["polar"]
bands, ring = parts["bands"], hud["ring"]
WORLD_SKY, TENT = vehicle["build_sky"], hud["build_sky"]
MATERIALS = hud["MATERIALS"]
MATERIALS.update({
    # The four kinds.
    "base": ((0.52, 0.010, 0.006), 0.0, 0.25, 1.0, 0.0),
    "door": ((1.0, 0.40, 0.012), 0.0, 0.25, 1.0, 0.0),
    "beach": ((0.0, 0.17, 0.20), 0.0, 0.25, 1.0, 0.0),
    "park": ((0.045, 0.23, 0.020), 0.0, 0.25, 1.0, 0.0),
    "leaves": ((0.36, 0.72, 0.045), 0.0, 0.3, 0.8, 0.0),
    "cream": ((0.95, 0.85, 0.65), 0.0, 0.25, 1.0, 0.0),
    "print": ((0.72, 0.014, 0.008), 0.0, 0.25, 1.0, 0.0),
    "kraft": ((0.52, 0.28, 0.10), 0.0, 0.5, 0.2, 0.0),
    "crust": ((0.52, 0.18, 0.03), 0.0, 0.35, 0.6, 0.0),
    "melted": ((1.0, 0.47, 0.02), 0.0, 0.25, 0.9, 0.0),
    "wood": ((0.16, 0.05, 0.018), 0.0, 0.3, 0.8, 0.0),
    "sand": ((0.86, 0.58, 0.26), 0.0, 0.6, 0.1, 0.0),
    "gold": ((1.0, 0.58, 0.10), 0.85, 0.2, 0.6, 0.0),
    "bread": ((0.84, 0.42, 0.12), 0.0, 0.35, 0.6, 0.0),
    "struck": ((0.34, 0.12, 0.012), 0.5, 0.35, 0.4, 0.0),
})
parts["CLEAN"] = tuple(MATERIALS)   # stains would read as dirt
TEXELS = 4                          # per unit
INK = (43, 38, 44)                  # the other icons' dark line


def grown(points, by):
    """The outline of a convex shape, by so much larger all round."""
    points, out = [Vector(p) for p in points], []
    for i, p in enumerate(points):
        a = (p - points[i - 1]).normalized()
        b = (points[(i + 1) % len(points)] - p).normalized()
        normal = Vector((a.y + b.y, -a.x - b.x)).normalized()
        out.append(p + normal * by / max(normal.dot((a.y, -a.x)), 0.5))
    return out


def circle(radius, at=(0.0, 0.0), sides=64):
    return [polar(-360 * i / sides, radius, at) for i in range(sides)]


def swell(b, name, outline, profile, place=Matrix()):
    """A cushion: outline(inset) at each (inset, height) of the profile."""
    rows = [[(*p, z) for p in outline(inset)] for inset, z in profile]
    n, points = len(rows[0]), sum(rows, [])
    b.add("hud", name, points, bands(len(profile), n) + [
        tuple(range(n)), tuple(range(len(points) - n, len(points)))], place)


def puff(wide, low, high, steps=10):
    """The profile of a round shoulder so wide."""
    return [(wide * (1 - math.cos(math.pi / 2 * i / steps)),
             low + (high - low) * math.sin(math.pi / 2 * i / steps))
            for i in range(steps + 1)]


class Model:
    """A symbol in units of its own: x right, y away, z up. It turns by yaw,
    leans back so that its front shows, and is pressed to a high relief, or its
    shadow would miss the plate."""

    def __init__(self, b, at, size, lean, yaw=0.0, roll=0.0, press=0.6):
        turn = Matrix.Rotation
        self.b, self.size = b, size
        self.place = (Matrix.Translation(at) @ Matrix.Scale(size, 4)
                      @ Matrix.Diagonal((1.0, 1.0, press, 1.0))
                      @ turn(math.radians(roll), 4, "Z")
                      @ turn(math.radians(-lean), 4, "X")
                      @ turn(math.radians(yaw), 4, "Z"))

    def prism(self, name, points, low, high, bevel=0.4, place=Matrix()):
        self.b.prism("hud", name, points, low, high, self.place @ place,
                     bevel * self.size)

    def box(self, name, x, y, z, wide, deep, tall, bevel=0.4, place=Matrix()):
        self.prism(name, rounded(wide, deep, 0.05, 1, (x, y)), z, z + tall,
                   bevel, place)

    def lathe(self, name, profile, place=Matrix(), sides=64, caps=True):
        self.b.lathe("hud", name, profile, self.place @ place, sides, caps)


# --- The symbols, about 20 across.

def pizza_box(b, at, size):
    """Open, turned to show a side, a whole pizza in it."""
    m = Model(b, at, size, 42.0, -26.0)
    wide, deep, tall = 15.6, 12.6, 3.6
    m.place = m.place @ Matrix.Translation((0, -0.8, -3.4))
    m.box("cream", 0, 0, 0, wide, deep, 1.2)
    for side in (-1, 1):
        m.box("cream", side * (wide / 2 - 0.5), 0, 0, 1.0, deep, tall, 0.3)
        m.box("cream", 0, side * (deep / 2 - 0.5), 0, wide, 1.0, tall, 0.3)
    m.box("print", 0, -deep / 2 - 0.05, 0.9, wide - 1.6, 0.5, 1.7, 0.15)
    m.box("print", wide / 2 + 0.05, 0, 0.9, 0.5, deep - 1.6, 1.7, 0.15)
    lid = Matrix.Translation((0, deep / 2, tall)) @ Matrix.Rotation(
        math.radians(-8.0), 4, "X")
    m.box("cream", 0, 0.6, 0, wide, 1.2, 7.6, 0.4, lid)
    m.box("kraft", 0, -0.1, 1.2, wide - 2.6, 0.5, 5.2, 0.2, lid)
    pie = Matrix.Translation((0, 0, 1.6))
    radius = 5.7
    m.lathe("melted", [(radius - 0.9, 0), (radius - 0.3, 1.3),
                       (radius * 0.6, 1.9), (0.05, 2.1)], pie)
    m.lathe("crust", [(radius - 0.6 + 1.05 * math.cos(math.pi * i / 6),
                       1.5 + 1.15 * math.sin(math.pi * i / 6))
                      for i in range(13)], pie, 64, False)
    for i in range(5):
        x, y = polar(72 * i, 2.9)
        m.lathe("print", [(1.25, 1.2), (1.25, 2.4), (0.9, 2.7), (0.05, 2.8)],
                pie @ move(x, y, 0), 24)


def house(b, at, size):
    """A gable to the front, turned to show a side too."""
    m = Model(b, at, size, 58.0, -30.0)
    m.place = m.place @ Matrix.Translation((0, 0, -5.6))
    half, deep, eaves, top = 5.0, 4.6, 6.2, 11.0
    front = Matrix.Rotation(math.pi / 2, 4, "X")    # its z is the front
    m.prism("cream", [(-half, 0), (half, 0), (half, eaves), (0, top),
                      (-half, eaves)], -deep, deep, 0.25, front)
    slope = math.atan2(top - eaves, half)
    for side in (-1, 1):
        place = (Matrix.Translation((0, 0, top + 0.3))
                 @ Matrix.Rotation(side * slope, 4, "Y"))
        long = half / math.cos(slope) + 2.0
        m.box("print", side * long / 2, 0, -0.3, long, 2 * deep + 2.4, 1.7,
              0.45, place)
    m.box("print", 2.5, 1.6, eaves, 2.4, 2.4, 7.0, 0.3)
    m.box("cream", 2.5, 1.6, eaves + 6.6, 3.1, 3.1, 1.2, 0.3)
    m.prism("wood", rounded(3.4, 5.4, 0.8, 4, (0, 2.7)), deep - 0.2,
            deep + 0.5, 0.2, front)
    m.box("wood", half, 0, 2.2, 0.8, 3.6, 2.6, 0.2)


def parasol(b, at, size):
    """Leaning, its canopy of eight gores, in a heap of sand."""
    m = Model(b, at, size, 70.0, 0.0, 20.0)
    m.place = m.place @ Matrix.Translation((0, 0, -9.2))
    hem, radius, tall, gores = 10.6, 9.2, 6.4, 8
    m.lathe("cream", [(1.15, 0), (1.15, hem + tall)], sides=24)
    m.lathe("cream", [(1.1, hem + tall - 0.6), (1.3, hem + tall + 0.5),
                      (0.8, hem + tall + 1.5), (0.05, hem + tall + 1.8)],
            sides=24)
    m.lathe("sand", [(4.4, -0.2), (3.7, 0.9), (2.2, 2.0), (0.05, 2.4)])
    rows, columns = 12, 8
    for g in range(gores):
        points = []
        for i in range(rows + 1):
            t = math.pi / 2 * i / rows
            for j in range(columns + 1):
                a = 2 * math.pi * (g + j / columns) / gores
                belly = math.sin(math.pi * j / columns)
                r = radius * math.cos(t) * (0.93 + 0.07 * belly) + 0.02
                rise = hem + tall * math.sin(t) ** 0.9
                points.append((r * math.cos(a), r * math.sin(a),
                               rise + 0.9 * belly * math.cos(t) ** 6))
        b.add("hud", ("print", "cream")[g % 2], points,
              bands(rows + 1, columns + 1, False), m.place, sharp=70.0)


def tree(b, at, size):
    """A round crown of three heaps on its trunk, on a mound of grass."""
    m = Model(b, at, size, 70.0)
    m.place = m.place @ Matrix.Translation((0, 0, -9.0))
    m.lathe("wood", [(2.0, 0), (1.4, 2.0), (1.3, 8.0)], sides=24)
    m.lathe("park", [(6.0, -0.2), (5.0, 0.8), (2.8, 1.6), (0.05, 2.0)])
    for x, z, radius in ((-3.9, 8.6, 4.6), (3.9, 9.0, 4.8), (0.0, 12.4, 6.0)):
        m.lathe("leaves", [(radius * math.sin(math.pi * i / 12) + 0.02,
                           -radius * math.cos(math.pi * i / 12))
                          for i in range(13)], move(x, 0, z))


# Each kind's symbol, and where its middle lies on a plate of radius 10.
KINDS = {"base": (pizza_box, 0.8, (-0.5, -1.0)),
         "door": (house, 0.98, (-0.2, -0.3)),
         "beach": (parasol, 0.86, (0.0, -0.4)),
         "park": (tree, 0.86, (0.0, -0.4))}


# --- The pictures, in units: px, but for the arrow's, of 1.5 px each.

def plate(b, kind, radius):
    """Domed enamel, and its symbol over it."""
    rise = 0.16 * radius
    b.lathe("hud", kind, [(radius, -2)] + [
        (radius * math.cos(math.pi / 2 * i / 24) + 0.02,
         rise * math.sin(math.pi / 2 * i / 24)) for i in range(25)],
        move(0, 0, 0), 160)
    symbol, size, (x, y) = KINDS[kind]
    unit = radius / 10
    symbol(b, (x * unit, y * unit, rise + 4.4 * unit), size * unit)


def hoop(b, name, inner, outer, low, high):
    """A ring as round as a tube."""
    middle, half = (inner + outer) / 2, (outer - inner) / 2
    ring(b, name, [(inner, low)] + [
        (middle - half * math.cos(math.pi * i / 16),
         high - half + half * math.sin(math.pi * i / 16))
        for i in range(17)] + [(outer, low)])


def mark(b, kind, radius, line):
    wide = 0.12 * radius + 0.5
    b.lathe("hud", "ink", [(radius, -2), (radius, -0.6), (0.05, -0.6)],
            move(0, 0, 0), 160)
    hoop(b, "cream", radius - line - wide, radius - line, -1, 0.95 * wide)
    plate(b, kind, radius - line - wide + 0.2)


# An order's mark: a glossy ring, its inside tinted, no symbol.
TINTS = {"door": (0xFF, 0xB9, 0x30), "beach": (0x00, 0x80, 0x8A),
         "park": (0x3C, 0x8C, 0x28)}
TINT = 0.28                         # how much of the ground the inside hides


def circle_mark(b, kind):
    hoop(b, "ink", 11.6, 12.0, -2, -0.4)
    hoop(b, kind, 9.0, 11.7, -1, 2.0)
    hoop(b, "cream", 8.4, 9.2, -1, 0.5)


def tinted(image, ink, reach=0.72):
    """A flat wash under the picture, to so much of its width."""
    width, height, data = image
    out, edge = bytearray(data), reach * width / 2
    for y in range(height):
        for x in range(width):
            far = math.hypot(x + 0.5 - width / 2, y + 0.5 - height / 2)
            under = TINT * min(1.0, max(0.0, edge - far + 0.5))
            at = 4 * (y * width + x)
            top = data[at + 3] / 255
            alpha = top + under * (1 - top)
            if alpha:
                for k, tone in enumerate(ink):
                    out[at + k] = round((data[at + k] * top + tone * under
                                         * (1 - top)) / alpha)
            out[at + 3] = round(255 * alpha)
    return width, height, bytes(out)


BADGE = 7.6                         # an arrow's symbol's radius, in its units


def arrow(b):
    """A drop: a round body about the picture's middle and a point to +x,
    swollen, with a chrome edge."""
    half = math.radians(52.0)

    def drop(less):
        radius, tip = 10.4 - less, 15.4 - 1.5 * less
        wide = max(0.1, 0.7 - 0.3 * less)
        return [(radius * math.cos(t), radius * math.sin(t)) for t in (
            half + (2 * math.pi - 2 * half) * i / 96 for i in range(97))] + [
                (tip, -wide), (tip, wide)]

    b.prism("hud", "ink", drop(0.0), -2, -0.6)
    swell(b, "cream", lambda less: drop(0.6 + less),
          [(0, -1)] + puff(2.4, 0, 3.4))


def arrow_symbol(b, kind):
    b.lathe("hud", "ink", [(BADGE + 0.4, -2), (BADGE + 0.4, 0), (0.05, 0)],
            move(0, 0, -0.3), 128)
    plate(b, kind, BADGE)


def count_pizza(b):
    pizza_box(b, (-0.2, -1.6, 0), 0.94)


def count_money(b):
    """A thick gold coin that leans back, with a slice in high relief."""
    m = Model(b, (0, 0.9, 0), 1.0, 30.0, press=1.0)
    m.lathe("gold", [(10.0, -4.6), (10.5, -4.2), (10.5, -0.5), (10.1, 0.1),
                     (9.4, 0.3), (8.6, 0.0), (8.3, -0.9), (0.05, -0.9)],
            sides=160)
    for i in range(40):                 # its milled edge
        x, y = polar(9 * i, 10.5)
        m.box("struck", 0, 0, -3.8, 0.55, 0.5, 2.9, 0.1, move(x, y, 0, -9 * i))
    m.lathe("struck", [(8.4, -0.95), (8.4, -0.8), (0.05, -0.8)], sides=96)
    wedge = [(-4.9, 3.2), (-0.7, -7.3), (0.7, -7.3), (4.9, 3.2)]
    swell(b, "melted", lambda less: grown(wedge, -less),
          [(0, -0.9)] + puff(0.5, 0.0, 1.2), m.place)
    path = [m.place @ Vector((5.9 * t, 5.0 - 2.0 * t * t, 0.9))
            for t in (i / 12 - 1 for i in range(25))]
    b.tube("hud", "bread", path, lambda along: 0.1 + 1.6 * math.sqrt(
        max(0.0, 1 - abs(2 * along - 1) ** 6)))
    for x, y in ((-1.9, 1.2), (1.9, 0.2), (-0.1, -3.2)):
        m.lathe("print", [(1.35, 1.0), (1.35, 1.9), (0.9, 2.3), (0.05, 2.4)],
                move(x, y, 0), 24)


# Name: its folder, its builder, its size in units, and whether it stands still
# or turns.
PICTURES = {
    "mark_base": ("icons", lambda b: mark(b, "base", 20.0, 0.8), 48, "still"),
    "mark_door": ("icons", lambda b: circle_mark(b, "door"), 32, "still"),
    "mark_beach": ("icons", lambda b: circle_mark(b, "beach"), 32, "still"),
    "mark_park": ("icons", lambda b: circle_mark(b, "park"), 32, "still"),
    "arrow": ("hud", arrow, 32, "turns"),
    "arrow_base": ("hud", lambda b: arrow_symbol(b, "base"), 32, "still"),
    "arrow_door": ("hud", lambda b: arrow_symbol(b, "door"), 32, "still"),
    "arrow_beach": ("hud", lambda b: arrow_symbol(b, "beach"), 32, "still"),
    "arrow_park": ("hud", lambda b: arrow_symbol(b, "park"), 32, "still"),
    "count_pizza": ("hud", count_pizza, 24, "edged"),
    "count_money": ("hud", count_money, 24, "edged"),
}

# The marks of an order are also drawn large, from the van: more texels.
FINER = {"mark_door": 2, "mark_beach": 2, "mark_park": 2}


def edged(image, reach=3.4):
    """What has no plate gets a thin dark line round it, for pale ground."""
    width, height, data = image
    out, span = bytearray(data), math.ceil(reach)
    near = [(i, j, min(1.0, reach + 0.5 - math.hypot(i, j)))
            for i in range(-span, span + 1) for j in range(-span, span + 1)
            if math.hypot(i, j) < reach + 0.5]
    for y in range(height):
        for x in range(width):
            at = 4 * (y * width + x)
            top = data[at + 3] / 255
            under = max(share * data[4 * ((y + j) * width + x + i) + 3] / 255
                        for i, j, share in near
                        if 0 <= x + i < width and 0 <= y + j < height)
            alpha = top + under * (1 - top)
            if alpha:
                for k, ink in enumerate(INK):
                    out[at + k] = round((data[at + k] * top + ink * under
                                         * (1 - top)) / alpha)
            out[at + 3] = round(255 * alpha)
    return width, height, bytes(out)


def render(name, samples, path):
    _, build, size, kind = PICTURES[name]

    def load(spec, given):
        model = parts["Building"]({})
        build(model)
        return model.parts

    vehicle["build_sky"] = TENT if name in ("arrow", "count_money"
                                            ) else WORLD_SKY
    # The studio empties the scene before it asks for its model.
    vehicle["load_car"] = load
    vehicle["dress"] = lambda *unused: None
    studio = vehicle["Studio"](name, None, 0)
    studio.scene.cycles.caustics_reflective = False
    if kind != "turns":
        fill = studio.sun.copy()        # the fronts face away from the sun
        fill.data = studio.sun.data.copy()
        fill.data.energy, fill.data.use_shadow = 1.3, False
        fill.rotation_quaternion = Vector((-0.35, -0.8, 0.5)).to_track_quat(
            "Z", "Y")
        studio.scene.collection.objects.link(fill)
    images = []
    # What turns is lit from four sides, so that no light turns with it.
    for heading in range(0, 64, 16) if kind == "turns" else (0,):
        studio.turn(heading)
        studio.sun.data.angle = math.radians(4.0)   # crisp at this size
        images.append(studio.frame(
            (size, size), size * TEXELS * FINER.get(name, 1), samples, path))
    image = hud["mean"](images)
    if name.startswith("mark_") and name[5:] in TINTS:
        image = tinted(image, TINTS[name[5:]])
    return hud["spread"](edged(image) if kind == "edged" else image)


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    folder, samples = os.path.join(HERE, "..", "assets"), 512
    names = list(PICTURES)
    while args:
        word = args.pop(0)
        if word == "--out":
            folder = args.pop(0)
        elif word == "--samples":
            samples = int(args.pop(0))
        elif word == "--only":
            names, args = args, []
        else:
            sys.exit("unknown argument: " + word)
    with tempfile.TemporaryDirectory() as temp:
        for name in names:
            where = os.path.join(os.path.abspath(folder), PICTURES[name][0])
            os.makedirs(where, exist_ok=True)
            vehicle["write_png"](os.path.join(where, name + ".png"), render(
                name, samples, os.path.join(temp, "cell.png")))


main()
