"""Renders the pizzas' pictures at the pizzeria (DESIGN.md "Icons"), in assets/
icons/: item_pizza.png, a turning stack of pizza boxes to take, with
item_pizza_shadow.png; and item_oven.png, the oven that stands in its place
while they cook, with item_oven_lit.png, item_oven_shadow.png and
item_oven_lamp.png, one lit lamp of its twelve.

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_pizza_icons.py -- [--out DIR] [--samples N]
                                        [--only pizza|oven]

It adds two items to render_icons.py, whose own pictures stay as they are.
"""

import math
import os
import sys
import tempfile

import bpy
from mathutils import Matrix, Vector, noise

HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.path.join(HERE, "render_icons.py")
icons = {"__file__": SCRIPT}
with open(SCRIPT) as source:
    exec(source.read().rsplit("\nmain()", 1)[0], icons)

parts, vehicle, METRE = icons["parts"], icons["vehicle"], icons["METRE"]
rounded, move = icons["rounded"], icons["move"]
bands = parts["bands"]
SCALE = icons["ITEM_SCALE"]         # game px of a px of the models
CELL, TEXELS = icons["ITEM_CELL"], icons["ITEM_TEXELS"]
SHADOW_CELL = icons["SHADOW_CELL"]

parts["MATERIALS"].update({
    "lid": ((1.0, 0.93, 0.79), 0.0, 0.45, 0.35, 0.0),
    "flap": ((0.50, 0.29, 0.12), 0.0, 0.6, 0.1, 0.0),
    "ink": ((0.62, 0.012, 0.008), 0.0, 0.4, 0.4, 0.0),
    "baked": ((0.8, 0.5, 0.1), 0.0, 0.38, 0.2, 0.18),
    "crisp": ((0.30, 0.012, 0.006), 0.0, 0.35, 0.6, 0.0),
    "basil": ((0.035, 0.24, 0.020), 0.0, 0.35, 0.5, 0.0),
    "cheese": ((0.98, 0.52, 0.05), 0.0, 0.3, 0.6, 0.0),
    "salami": ((0.62, 0.030, 0.014), 0.0, 0.3, 0.6, 0.0),
    "tomato": ((0.52, 0.010, 0.006), 0.0, 0.28, 0.9, 0.0),
    "plaster": ((0.86, 0.72, 0.50), 0.0, 0.4, 0.5, 0.0),
    "clay": ((0.50, 0.115, 0.040), 0.0, 0.45, 0.4, 0.0),
    "hearth": ((0.36, 0.30, 0.24), 0.0, 0.7, 0.0, 0.0),
    "soot": ((0.030, 0.014, 0.009), 0.0, 0.8, 0.0, 0.0),
    "dough": ((0.90, 0.66, 0.36), 0.0, 0.5, 0.2, 0.0),
    "ember": ((1.0, 0.20, 0.015), 0.0, 0.5, 0.0, 0.9),
    "flame": ((1.0, 0.50, 0.05), 0.0, 0.5, 0.0, 1.0),
    "brass": ((0.90, 0.55, 0.12), 0.55, 0.2, 0.8, 0.0),
    "bulb": ((1.0, 0.72, 0.22), 0.0, 0.15, 0.6, 1.1),
    "bulb_off": ((0.16, 0.10, 0.045), 0.0, 0.08, 1.0, 0.0),
})
parts["CLEAN"] = tuple(parts["MATERIALS"])  # stains would not turn


def circle(radius, at=(0.0, 0.0), sides=72):
    return [(at[0] + radius * math.cos(2 * math.pi * i / sides),
             at[1] + radius * math.sin(2 * math.pi * i / sides))
            for i in range(sides)]


def in_metres(place):
    """A place in px as one for a finished part."""
    place = place.copy()
    place.translation /= METRE
    return place


# The pizza on the lid: four slices, each a surface with its height and colour
# worked out, and its toppings. All four are the same, for the loop.

PIZZA, HEART, APART = 7.7, 6.2, 0.42    # radius, the cheese's, from the cuts
SALAMI = ((4.4, 20.0, 1.35), (3.0, 66.0, 1.3))
BASIL = ((5.2, 53.0, 100.0),)       # radius, angle, turn


def mix(a, b, t):
    t = min(max(t, 0.0), 1.0)
    return tuple(p + (q - p) * t for p, q in zip(a, b))


def baked(radius, angle):
    """The height and the colour of a slice, angle in degrees."""
    a = math.radians(angle)
    x, y = radius * math.cos(a), radius * math.sin(a)

    def grain(size, seed):
        return noise.noise(Vector((x / size, y / size, seed)))

    edge = (radius - HEART) / (PIZZA - HEART)
    if edge > 0:                        # the crust, blistered and browned
        round_back = math.sqrt(max(0.0, 1.0 - (2 * edge - 0.9) ** 2 / 1.21))
        blister = grain(1.5, 3.0) + 0.5 * grain(0.7, 5.0)
        colour = mix((0.80, 0.40, 0.11), (0.50, 0.17, 0.035),
                     0.35 + 0.9 * grain(2.2, 8.0) + 0.35 * edge)
        colour = mix(colour, (0.13, 0.035, 0.010),
                     5.0 * (blister - 0.17))
        return 0.5 + 1.5 * round_back + 0.45 * blister, colour
    # Sauce at the crust, then cheese that has run, browned here and there.
    melted = grain(1.7, 1.0) + 0.4 * grain(0.8, 2.0)
    colour = mix((1.0, 0.66, 0.12), (1.0, 0.46, 0.025), 0.4 + 1.3 * melted)
    colour = mix(colour, (0.52, 0.13, 0.015), 4.0 * (grain(1.2, 11.0) - 0.40))
    bare = (radius - HEART + 0.62 + 0.9 * melted) / 0.35
    return (0.95 + 0.22 * melted - 0.35 * min(max(bare, 0.0), 1.0),
            mix(colour, (0.50, 0.030, 0.008), bare))


def baked_slice(b, place, across=64, along=60):
    """One slice, its point at the origin, between 0 and 90 degrees."""
    points, colours = [], []
    for i in range(along + 1):
        for j in range(across + 1):
            radius = max(0.02, PIZZA * i / along)
            angle = 90.0 * j / across
            height, colour = baked(radius, angle)
            # It falls to the lid at the cuts and round the outside.
            if j in (0, across) or i == along:
                height = -0.1
            a = math.radians(angle)
            points.append((radius * math.cos(a), radius * math.sin(a),
                           height))
            colours.append(colour)
    ob = b.add("item", "baked", points, bands(along + 1, across + 1, False),
               place, 60.0)
    layer = ob.data.color_attributes.new("baked", "FLOAT_COLOR", "POINT")
    for entry, colour in zip(layer.data, colours):
        entry.color = (*colour, 1.0)
    tree = bpy.data.materials["baked"].node_tree
    if not any(n.type == "VERTEX_COLOR" for n in tree.nodes):
        source = tree.nodes.new("ShaderNodeVertexColor")
        source.layer_name = "baked"
        shader = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
        for socket in ("Base Color", "Emission Color"):
            tree.links.new(source.outputs["Color"], shader.inputs[socket])


def pizza(b, top):
    for quarter in range(4):
        place = move(0, 0, top, 90 * quarter + 20) @ move(APART, APART, 0)
        baked_slice(b, place)
        for radius, angle, size in SALAMI:
            a = math.radians(angle)
            at = place @ move(radius * math.cos(a), radius * math.sin(a), 0.95,
                              7 * angle, 5)
            # A cup, its rim crisp and dark, with its fat shining in it.
            b.lathe("item", "crisp", [
                (size * 0.93, -0.5), (size, 0.35), (size * 0.97, 0.62),
                (size * 0.84, 0.60), (size * 0.78, 0.38)], at, 40, False)
            b.lathe("item", "salami", [(size * 0.84, 0.50), (size * 0.6, 0.34),
                                       (0.05, 0.28)], at, 40, False)
        for radius, angle, turn in BASIL:
            a = math.radians(angle)
            leaf(b, place @ move(radius * math.cos(a), radius * math.sin(a),
                                 1.5, turn))


def leaf(b, place, long=1.45, wide=0.75):
    """A basil leaf, folded along its middle."""
    points = []
    for i in range(13):
        t = i / 12
        half = wide * max(0.0, math.sin(math.pi * t ** 0.8)) ** 0.8 + 0.02
        points += [(long * (2 * t - 1), side * half, 0.15 + 0.32 * abs(side)
                    + 0.35 * math.sin(math.pi * t))
                   for side in (-1.0, -0.5, 0.0, 0.5, 1.0)]
    b.add("item", "basil", points, bands(13, 5, False), place, 25.0)


# --- The stack, seen from the screen's bottom as the vehicles are, so that its
# front always shows. A column of its atlas is its turn on the screen: a quarter
# turn leaves it the same, its print too, so 16 make a whole loop. A row is the
# camera's turn, which takes the sun with it.

SPIN, CAMERA = 16, 16               # columns, and rows
EYE = 30.0                          # degrees from straight overhead
SIDE, THICK = 20.4, 5.4
TWISTS = (6.0, -9.0, 0.0)           # degrees, of each box from the lowest


def stack(b):
    for i, turn in enumerate(TWISTS):
        place = move(0, 0, i * THICK, turn)
        b.prism("item", "flap", rounded(SIDE - 1.0, SIDE - 1.0, 0.8), 0,
                THICK - 1.2, place, 0.3)
        b.prism("item", "lid", rounded(SIDE, SIDE, 1.1), THICK - 1.9, THICK,
                place, 0.5)
    top = len(TWISTS) * THICK
    b.frame("item", "ink", rounded(SIDE - 1.2, SIDE - 1.2, 0.9),
            rounded(SIDE - 3.0, SIDE - 3.0, 0.6), top - 0.2, top + 0.12)
    pizza(b, top)


def spin(frame):
    """Clockwise on the screen, upright, a little off the road."""
    return (Matrix.Translation((0, 0, icons["HOVER"]))
            @ Matrix.Rotation(-math.pi / 2 * frame / SPIN, 4, "Z"))


# --- The oven: a dome that leans back to show its mouth, on a round red base
# with twelve lamps.

LAMPS, LAMP_AT = 12, 8.4 / SCALE    # as the game places them
BASE, FLOOR, DOME = 14.9, 3.0, 9.7  # radius, height, radius
BACK = -48.0                        # how far the dome leans
MOUTH = (6.0, 8.2)                  # half its width, and its height


def arch(half, high, sides=16):
    """A mouth's outline: upright sides and a round top."""
    return [(half, 0.0)] + [
        (half * math.cos(math.pi * i / sides),
         high - half + half * math.sin(math.pi * i / sides))
        for i in range(sides + 1)] + [(-half, 0.0)]


def lamp(b, name, at, grow=1.0):
    b.lathe("item", name, [(1.62 * grow, 0.2), (1.55 * grow, 1.0),
                           (1.2 * grow, 1.75), (0.65 * grow, 2.15),
                           (0.05, 2.25)], move(*at, FLOOR), 32)


def oven(b):
    b.lathe("item", "tomato", [
        (BASE - 0.4, 0), (BASE, 0.6), (BASE, FLOOR - 0.9),
        (BASE - 0.35, FLOOR - 0.25), (BASE - 1.0, FLOOR), (0.05, FLOOR)],
        move(0, 0, 0), 128)
    b.frame("item", "brass", circle(10.7), circle(9.7), FLOOR - 0.2,
            FLOOR + 0.7, 0.3)
    for i in range(LAMPS):
        a = 2 * math.pi * i / LAMPS
        at = (LAMP_AT * math.sin(a), LAMP_AT * math.cos(a))
        b.lathe("item", "brass", [(2.05, -0.2), (2.0, 0.45), (1.7, 0.6),
                                  (1.6, 0.3), (1.6, -0.2)],
                move(*at, FLOOR), 32, False)
        lamp(b, "bulb_off", at)

    place = move(0, -0.3, FLOOR + 1.0, 0, BACK)
    south = place @ Matrix.Rotation(math.pi / 2, 4, "X")  # its z is south
    before = set(b.parts)
    b.lathe("item", "plaster", [
        (max(0.05, DOME * math.sin(math.pi * i / 40)),
         -DOME * math.cos(math.pi * i / 40)) for i in range(41)], place, 96)
    dome = b.parts[(set(b.parts) - before).pop()]
    hollow(b, dome, south)
    # The mouth's bricks, fat, with mortar showing between them.
    half, high = MOUTH
    slab(b, "plaster", [arch(half + 1.75, high + 1.75), arch(half, high)],
         5.6, 9.2, south)
    for i in range(11):
        a = math.pi * (i + 0.5) / 11
        middle = ((half + 0.95) * math.cos(a),
                  high - half + (half + 0.95) * math.sin(a))
        b.prism("item", "clay", rounded(2.3, 1.72, 0.4, 4), 5.4, 9.9,
                south @ move(*middle, 0, math.degrees(a)), 0.35)
    for side in (-1, 1):
        b.prism("item", "clay", rounded(2.3, 1.7, 0.4, 4), 5.4, 9.9,
                south @ move(side * (half + 0.95), 1.15, 0), 0.35)
    # The hearth, its lip outside, the pizza on it and the fire behind.
    b.prism("item", "hearth", rounded(14.4, 14.6, 1.6, at=(0, -3.6)), -1.6,
            0.1, place, 0.4)
    b.prism("item", "dough", circle(4.3, (0, -7.0), 40), 0.1, 0.9, place, 0.35)
    b.prism("item", "cheese", circle(3.4, (0, -7.0), 40), 0.4, 1.1, place,
            0.15)
    for x, y in ((-1.9, -7.7), (-0.1, -5.4), (1.9, -7.2),
                 (0.1, -9.4), (0.0, -7.4)):
        b.prism("item", "salami", circle(0.72, (x, y), 20), 0.6, 1.3, place,
                0.12)
    for i, x in enumerate((-4.2, -1.4, 1.5, 4.2)):
        b.ball("item", "ember", place @ Matrix.Translation(
            (x, -1.7 - 0.5 * (i % 2), 0.6)), 1.25, 16)
        b.lathe("item", "flame", [(0.9, 0), (1.15, 0.9), (0.7, 2.4),
                                  (0.05, 3.9 + 0.8 * (i % 2))],
                place @ Matrix.Translation((0.86 * x, -1.0, 1.0)), 16)
    # The chimney, over the mouth as on Naples' ovens.
    flue = place @ Matrix.Rotation(math.radians(20), 4, "X")
    b.lathe("item", "clay", [(2.5, DOME - 0.6), (2.5, DOME + 0.8),
                             (2.1, DOME + 1.1)], flue, 40)
    b.lathe("item", "steel", [(1.75, DOME), (1.75, DOME + 2.6),
                              (2.3, DOME + 2.8), (2.3, DOME + 3.5),
                              (1.5, DOME + 3.5), (1.4, DOME + 2.4)],
            flue, 40, False)
    b.lathe("item", "soot", [(1.5, DOME + 2.4), (0.05, DOME + 2.4)], flue, 40,
            False)


def slab(b, name, rings, low, high, place):
    """What Building.frame makes, at a place."""
    before = set(b.parts)
    b.frame("item", name, *rings, low, high, 0.2)
    b.parts[(set(b.parts) - before).pop()].matrix_world = in_metres(place)


def hollow(b, dome, south):
    """Cuts the mouth into the dome, sooty inside."""
    before = set(b.parts)
    b.prism("item", "soot", arch(*MOUTH), 0.4, 20, south)
    knife = b.parts.pop((set(b.parts) - before).pop())
    cut = dome.modifiers.new("mouth", "BOOLEAN")
    cut.object, cut.operation, cut.solver = knife, "DIFFERENCE", "EXACT"
    cut.material_mode = "TRANSFER"
    made = bpy.data.meshes.new_from_object(dome.evaluated_get(
        bpy.context.evaluated_depsgraph_get()))
    dome.modifiers.clear()
    dome.data = made
    made.set_sharp_from_angle(angle=math.radians(40))
    bpy.data.objects.remove(knife)


def stoke(studio):
    """The fire at its brightest, and its light on the hearth."""
    for name, strength in (("ember", 2.2), ("flame", 2.6)):
        shader = next(n for n in bpy.data.materials[name].node_tree.nodes
                      if n.type == "BSDF_PRINCIPLED")
        shader.inputs["Emission Strength"].default_value = strength
    fire = bpy.data.lights.new("fire", "POINT")
    fire.energy, fire.color = 13.0, (1.0, 0.36, 0.06)
    fire.shadow_soft_size = 0.15
    ob = bpy.data.objects.new("fire", fire)
    ob.location = (move(0, -0.3, FLOOR + 1.0, 0, BACK)
                   @ Vector((0, -4.2, 4.4))) / METRE
    studio.scene.collection.objects.link(ob)


# --- The pictures.

def studio_of(name, build):
    def load(spec, given):
        model = parts["Building"]({})
        build(model)
        return model.parts

    # The studio empties the scene before it asks for its model.
    vehicle["load_car"] = load
    vehicle["dress"] = lambda *unused: None
    studio = vehicle["Studio"](name, None, 0)
    studio.turn(0)
    return studio


def sheet(cells, across):
    """The cells, left to right and then down."""
    width, height = cells[0][:2]
    rows = [c[2][y * 4 * width:(y + 1) * 4 * width]
            for first in range(0, len(cells), across) for y in range(height)
            for c in cells[first:first + across]]
    return (width * across, height * len(cells) // across, b"".join(rows))


def seen(studio, cell, texels, samples, path):
    # A camera that sees more than the cell makes the item smaller in it.
    return studio.frame((cell / SCALE,) * 2, round(cell * texels), samples,
                        path)


def shadow(studio, samples, path):
    return icons["darken"](vehicle["soften"](seen(
        studio, SHADOW_CELL, vehicle["SHADOW_TEXELS"], samples, path)))


def halo(image, reach=3.7, strength=0.5):
    """A lit lamp, with its glow under it."""
    width, height, data = image
    out = bytearray(data)
    for i in range(width * height):
        x = (i % width + 0.5 - width / 2) / TEXELS
        y = (i // width + 0.5 - height / 2) / TEXELS
        glow = strength * max(0.0, 1.0 - math.hypot(x, y) / reach) ** 1.6
        top = out[4 * i + 3] / 255
        alpha = top + glow * (1 - top)
        if alpha:
            for k, c in enumerate((255, 168, 48)):
                out[4 * i + k] = round((out[4 * i + k] * top
                                        + c * glow * (1 - top)) / alpha)
        out[4 * i + 3] = round(255 * alpha)
    return width, height, bytes(out)


def look_from(studio, tilt):
    """Puts the eye so many degrees from overhead, to the screen's bottom. The
    ground under the item stays at the picture's middle."""
    eye = Matrix.Rotation(math.radians(tilt), 4, "X")
    camera = studio.scene.camera
    camera.matrix_world = eye @ Matrix.Translation((0, 0, 30.0))


def render_pizza(save, samples, path):
    studio = studio_of("pizza", stack)
    home = {ob: ob.matrix_world.copy() for ob in studio.parts.values()}

    def turned(picture):
        for frame in range(SPIN):
            for ob, place in home.items():
                ob.matrix_world = in_metres(spin(frame)) @ place
            yield picture()

    look_from(studio, EYE)
    cells = []
    for row in range(CAMERA):
        # The studio counts its turns the other way.
        studio.turn(-row * vehicle["FRAMES"] // CAMERA)
        cells += turned(lambda: seen(studio, CELL, TEXELS, samples, path))
    save("item_pizza", sheet(cells, SPIN))
    # The shadow lies on the ground, so it is as seen from overhead.
    look_from(studio, 0.0)
    studio.turn(0)
    studio.cast_shadow()
    save("item_pizza_shadow", sheet(list(turned(
        lambda: shadow(studio, samples, path))), 4))


def render_oven(save, samples, path):
    studio = studio_of("oven", oven)
    save("item_oven", seen(studio, CELL, TEXELS, samples, path))
    stoke(studio)
    save("item_oven_lit", seen(studio, CELL, TEXELS, samples, path))
    studio = studio_of("oven", oven)    # its fire out of the shadow
    studio.cast_shadow()
    save("item_oven_shadow", shadow(studio, samples, path))
    studio = studio_of("lamp", lambda b: lamp(b, "bulb", (0, 0), 1.1))
    save("item_oven_lamp", halo(seen(studio, 8, TEXELS, samples, path)))


def main():
    given = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    options = dict(zip(given[::2], given[1::2]))
    folder = os.path.abspath(options.get(
        "--out", os.path.join(HERE, "..", "assets", "icons")))
    samples, only = int(options.get("--samples", 512)), options.get("--only")
    os.makedirs(folder, exist_ok=True)

    def save(name, image):
        vehicle["write_png"](os.path.join(folder, name + ".png"), image)

    with tempfile.TemporaryDirectory() as temp:
        for name, render in (("pizza", render_pizza), ("oven", render_oven)):
            if only in (None, name):
                render(save, samples, os.path.join(temp, "cell.png"))


main()
