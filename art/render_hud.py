"""Renders the on-screen instrument (DESIGN.md "Instrument").

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_hud.py -- [--out DIR] [--samples N] [--only NAME ...]

DIR is assets/hud/ by default. It writes:
    frame.png     all that stands still, with the map's window open
    pointer.png   the speed's red blade
    needle.png    the needle of both small dials
    north.png     the badge that shows where north is
    player.png    the van's place and heading on the map
    zones.png     the van's lights: sound, dented and wrecked, side by side
    digits.png    counter drums: 0 to 9, a blank one and a colon
    shutter.png   closes the delivery's window until there is a time to show
Uses the vehicles' studio and the buildings' shapes and materials. Needs
Blender 4.3 and Noto Serif (OFL); no numpy, no downloads.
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


parts = functions_of("building_parts.py")
vehicle, METRE = parts["vehicle"], parts["METRE"]
rounded, move = parts["rounded"], parts["move"]
parts["FONT"] = "/usr/share/fonts/truetype/noto/NotoSerif-CondensedBlack.ttf"
MATERIALS = parts["MATERIALS"]
MATERIALS.update({
    "chrome": ((0.86, 0.87, 0.88), 1.0, 0.10, 0.0, 0.0),
    "brass": ((0.88, 0.58, 0.20), 1.0, 0.16, 0.0, 0.0),
    "satin": ((0.93, 0.85, 0.68), 0.8, 0.36, 0.0, 0.0),
    "enamel": ((0.86, 0.78, 0.60), 0.0, 0.25, 0.8, 0.0),
    "tomato": ((0.44, 0.005, 0.003), 0.0, 0.4, 0.25, 0.0),
    "blade": ((0.74, 0.006, 0.003), 0.0, 0.4, 0.25, 0.25),
    "ink": ((0.010, 0.009, 0.012), 0.0, 0.8, 0.0, 0.0),
    "void": ((0.004, 0.004, 0.005), 0.0, 0.5, 0.0, 0.0),
    "drum": ((0.012, 0.012, 0.014), 0.0, 0.45, 0.2, 0.0),
    "figure": ((0.95, 0.88, 0.70), 0.0, 0.5, 0.0, 0.15),
    "cheese": ((1.0, 0.56, 0.02), 0.0, 0.3, 0.5, 0.35),
    "go": ((0.025, 0.48, 0.07), 0.0, 0.25, 0.6, 0.35),
    "worn": ((1.0, 0.40, 0.01), 0.0, 0.25, 0.6, 0.45),
    "stop": ((0.85, 0.015, 0.01), 0.0, 0.25, 0.6, 0.4),
})
parts["CLEAN"] = tuple(MATERIALS)

# --- The layout, in px of the 640 x 480 screen: x right and, unlike on the
# screen, y up. Angles are clockwise from straight up, in degrees.

TEXELS = 4                          # per px
WINDOW, LIP = 52.0, 55.0            # the map's radius, and its brass lip's
FACE, RIM = 76.0, 84.0              # the speed dial's edge, and the bezel's
TOP_SPEED, SWEEP = 200, 110.0       # km/h, at SWEEP; 0 is at -SWEEP
SMALL = (53.0, -53.0)               # the engine's dial; the fuel's mirrors it
SMALL_FACE, SMALL_SWEEP = 7.4, 100.0    # its height, and its scale
POD = (0.0, -70.5)                  # the van's middle
VAN = (14, 26)                      # its cell
COUNTER = (21.5, -64.0)             # the delivery's; the speed's mirrors it
FRAME = (-84, -86, 84, 84)          # what frame.png covers
POINTER_AT = 73.0                   # its middle's distance from the centre


def polar(angle, radius, centre=(0.0, 0.0)):
    a = math.radians(angle)
    return (centre[0] + radius * math.sin(a), centre[1] + radius * math.cos(a))


def sector(start, end, inner, outer, centre=(0.0, 0.0)):
    """The outline of a piece of a ring."""
    steps = max(2, round(abs(end - start) / 2))
    angles = [start + (end - start) * i / steps for i in range(steps + 1)]
    return ([polar(a, outer, centre) for a in angles]
            + [polar(a, inner, centre) for a in reversed(angles)])


def ring(b, name, profile, at=(0.0, 0.0), sides=180):
    """Turns a closed profile of (radius, height) round a place."""
    b.lathe("hud", name, profile + [profile[0]], move(*at, 0.0), sides, False)


def bead(inner, outer, low, high, steps=12):
    """The profile of a ring with a round back."""
    middle, half = (inner + outer) / 2, (outer - inner) / 2
    return [(inner, low)] + [
        (middle - half * math.cos(math.pi * i / steps),
         low + (high - low) * (0.35 + 0.65 * math.sin(math.pi * i / steps)))
        for i in range(steps + 1)] + [(outer, low)]


def turned(made):
    """Brushes a metal in circles round the middle, as on a lathe."""
    tree = made.node_tree
    shader = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
    tangent = tree.nodes.new("ShaderNodeTangent")
    tangent.direction_type, tangent.axis = "RADIAL", "Z"
    tree.links.new(tangent.outputs["Tangent"], shader.inputs["Tangent"])
    shader.inputs["Anisotropic"].default_value = 0.85


def text(b, name, line, at, height, widest, z):
    # Sunk, so that the letters stand up only a little.
    b.text("hud", name, line, move(*at, z - 0.95), height, widest)


def screw(b, at, z, radius, turn):
    b.lathe("hud", "chrome", [(radius, z), (radius, z + 0.7),
                              (radius * 0.7, z + 1.2), (0.05, z + 1.3)],
            move(*at, 0.0), 32)
    b.prism("hud", "ink", rounded(radius * 1.5, 0.75, 0.1, 2), z + 1.0,
            z + 1.36, move(*at, 0.0, turn))


# --- What stands still.

def speed_dial(b):
    ring(b, "satin", [(LIP - 1, -4), (LIP - 1, 0), (FACE + 1, 0),
                      (FACE + 1, -4)])
    for speed in range(0, TOP_SPEED + 1, 10):
        a = -SWEEP + 2 * SWEEP * speed / TOP_SPEED
        long, half = speed % 20 == 0, 1.0 if speed % 20 == 0 else 0.6
        x, y = polar(a, 72.4 if long else 73.5)
        b.prism("hud", "tomato" if speed > 160 else "ink",
                rounded(2 * half, 5.0 if long else 2.8, 0.3, 2), 0, 0.25,
                move(x, y, 0, -a))
    for speed in range(0, TOP_SPEED + 1, 40):
        a = -SWEEP + 2 * SWEEP * speed / TOP_SPEED
        text(b, "ink", str(speed), polar(a, 62.2), 8.6,
             (5.6, 10.4, 14.6)[len(str(speed)) - 1], 0)
    text(b, "tomato", "km/h", (0, 62.4), 7.4, 20, 0)
    # A broad polished bezel with a step inside it.
    ring(b, "chrome", [(FACE - 0.4, -4), (FACE - 0.2, 1.6), (FACE + 0.5, 2.4),
                       (FACE + 1.2, 2.4), (FACE + 1.6, 3.6)] + [
        (FACE + 4.7 - 3.1 * math.cos(math.radians(t)),
         3.6 + 2.2 * math.sin(math.radians(t))) for t in range(15, 180, 15)]
        + [(RIM - 0.1, 3.4), (RIM - 0.1, -4)])
    ring(b, "brass", bead(WINDOW, LIP, -4, 3.2))


def lower_plate(b):
    b.prism("hud", "tomato", sector(121, 239, LIP - 0.6, FACE + 0.4), -1,
            1.6, bevel=0.7)
    for side in (-1, 1):
        screw(b, polar(side * 117.0, 71.6), 0, 2.5, side * 35)


def small_dial(b, centre):
    ring(b, "chrome", [(20, -4), (20, 9), (19.5, 10.6), (18.6, 11.4),
                       (17.6, 11.0), (16.9, 9.6), (16.7, 7), (16.7, -4)], centre, 120)
    b.lathe("hud", "enamel", [(17.2, 2), (17.2, SMALL_FACE)], move(*centre, 0), 96)


def fuel_dial(b):
    centre = (-SMALL[0], SMALL[1])
    small_dial(b, centre)
    for i in range(5):
        a = -SMALL_SWEEP + 2 * SMALL_SWEEP * i / 4
        b.prism("hud", "ink", rounded(1.8 if i % 2 == 0 else 1.3,
                                      3.6 if i % 2 == 0 else 2.6, 0.2, 2),
                SMALL_FACE,
                SMALL_FACE + 0.2, move(*polar(a, 14.4, centre), 0, -a))
    b.prism("hud", "blade", sector(-94, -62, 13.0, 16.0, centre), SMALL_FACE,
            SMALL_FACE + 0.15)
    x, y = centre
    text(b, "ink", "E", (x - 9.2, y - 9.2), 6.4, 5.4, SMALL_FACE)
    text(b, "ink", "F", (x + 9.2, y - 9.2), 6.4, 5.4, SMALL_FACE)
    # A pump.
    place = move(x - 0.9, y - 11.0, SMALL_FACE)
    b.prism("hud", "tomato", rounded(4.6, 6.4, 0.7), 0, 0.3, place)
    b.prism("hud", "enamel", rounded(2.6, 1.9, 0.3, at=(0, 1.3)), 0.2, 0.45,
            place)
    b.tube("hud", "tomato", [place @ Vector(p) for p in (
        (2, -1.6, 0.1), (3.6, -1.4, 0.1), (3.9, 0.8, 0.1), (3.0, 2.6, 0.1))],
        0.5)


def engine_dial(b):
    small_dial(b, SMALL)
    # As the engine's wear in include/pc/damage.h: weak from 0.3, and near its
    # end from 0.7.
    for name, start, end in (("stop", -100, -41.5), ("worn", -38.5, 38.5),
                             ("go", 41.5, 100)):
        b.prism("hud", name, sector(start, end, 12.8, 16.0, SMALL), SMALL_FACE,
                SMALL_FACE + 0.2)
    x, y = SMALL
    place = move(x, y - 10.2, SMALL_FACE)

    def block(width, height, at, radius=0.4):
        b.prism("hud", "ink", rounded(width, height, radius, at=at), 0, 0.3,
                place)

    block(8.6, 5.4, (0, 0), 0.8)
    block(5.4, 1.4, (-0.2, 3.9), 0.4)
    block(1.5, 2.4, (-0.2, 3.0), 0.2)
    block(1.5, 4.4, (-6.0, 0), 0.4)
    block(2.4, 1.4, (-4.8, 0), 0.2)
    block(2.2, 3.4, (5.2, -0.5), 0.5)


def windows(b):
    outer, hole = (19.0, 31.0), (14.6, 26.6)
    b.frame("hud", "chrome", rounded(*outer, 5.5, at=POD),
            rounded(*hole, 3.0, at=POD), -4, 6.6, 1.3)
    b.box("hud", "void", *POD, -4, hole[0] + 1, hole[1] + 1, 5.0, 0.0)
    for side in (-1, 1):
        at = (side * COUNTER[0], COUNTER[1])
        b.frame("hud", "chrome", rounded(23.2, 13.2, 2.4, at=at),
                rounded(20.6, 10.6, 0.8, at=at), 0, 3.6, 0.6)
        b.box("hud", "void", *at, 0, 21.4, 11.4, 1.9, 0.0)


def frame(b):
    speed_dial(b)
    lower_plate(b)
    windows(b)
    fuel_dial(b)
    engine_dial(b)


# --- What moves or changes, each round its own middle.

def blade(b, outline, high):
    b.prism("hud", "blade", outline, 0, high, bevel=0.45)


def pointer(b):
    """A wedge that hangs from a slider on the bezel, its tip at the figures.
    Its picture's middle is POINTER_AT from the instrument's centre."""
    blade(b, [(-0.8, -8.4), (0.8, -8.4), (3.7, 3.4), (3.7, 4.6), (-3.7, 4.6),
              (-3.7, 3.4)], 2.4)
    b.prism("hud", "chrome", rounded(9.2, 4.2, 1.8, at=(0, 6.2)), 0, 3.6,
            bevel=1.2)


def needle(b):
    blade(b, [(-1.25, -5), (1.25, -5), (0.7, 13.4), (-0.7, 13.4)], 2.0)
    b.lathe("hud", "ink", [(3.2, 0), (3.2, 2.4), (2.5, 3.2), (0.05, 3.5)],
            move(0, 0, 0), 40)


def north(b):
    b.lathe("hud", "ink", [(6.8, 0), (6.8, 1), (6.2, 1.4), (0.05, 1.4)],
            move(0, 0, 0), 64)
    ring(b, "chrome", bead(5.6, 6.8, 0, 2.2), sides=64)
    text(b, "figure", "N", (0, 0), 7.4, 7.6, 1.4)


def player(b):
    def arrow(grow):
        return [(0, 6.6 + 1.5 * grow), (5.0 + 1.25 * grow, -5.4 - grow),
                (0, -2.6 - grow), (-5.0 - 1.25 * grow, -5.4 - grow)]

    b.prism("hud", "ink", arrow(1.0), 0, 0.6)
    b.prism("hud", "cheese", arrow(0.0), 0.6, 2.4, bevel=0.8)


def zones(b):
    """Three vans side by side, nose up: front 7 px long, sides 12, rear 7."""
    b.box("hud", "void", 0, 0, -2, 60, 40, 2, 0.0)
    for i, name in enumerate(("go", "worn", "stop")):
        x = (i - 1) * VAN[0]
        nose = [(x + px, y) for px, y in (
            (-5.9, 6.7), (5.9, 6.7), (5.9, 9.0), (5.2, 11.0), (3.6, 12.3),
            (-3.6, 12.3), (-5.2, 11.0), (-5.9, 9.0))]
        b.prism("hud", name, nose, 0, 1.6, bevel=0.7)
        b.prism("hud", name, rounded(11.8, 5.5, 1.5, at=(x, -9.6)), 0, 1.6,
                bevel=0.7)
        for side in (-1, 1):
            b.prism("hud", name, rounded(4.3, 11.2, 0.8,
                                         at=(x + side * 3.75, 0)), 0, 1.6,
                    bevel=0.7)
        b.prism("hud", "chrome", rounded(1.7, 10.6, 0.8, at=(x, 0)), 0, 1.0,
                bevel=0.4)


DRUMS = "0123456789 "
DRUM = (6, 10)                      # px; the colon after them is 2 wide


def digits(b):
    left = -(len(DRUMS) * DRUM[0] + 2) / 2
    b.box("hud", "void", 0, 0, -6, 90, 30, 2, 0.0)
    for i, figure in enumerate(DRUMS):
        x = left + (i + 0.5) * DRUM[0]
        # A drum on its side: its back is all that shows.
        b.lathe("hud", "drum", [(9.0, -2.75), (9.0, 2.75)],
                Matrix.Translation((x, 0, -9)) @ Matrix.Rotation(
                    math.pi / 2, 4, "Y"), 96)
        if figure != " ":
            text(b, "figure", figure, (x, 0), 8.0, 5.2, 0.0)
    for y in (-2, 2):
        b.box("hud", "figure", left + len(DRUMS) * DRUM[0] + 1, y, 0, 1.4,
              1.5, 0.4, 0.0)


def shutter(b):
    """Roller slats, with a stopwatch on them."""
    b.box("hud", "void", 0, 0, -2, 40, 20, 2, 0.0)
    for i in range(5):
        b.box("hud", "chrome", 0, (i - 2) * 2.0, 0, 19.8, 1.8, 1.0, 0.45)
    place = move(0, -0.4, 1.0)
    b.lathe("hud", "tomato", [(4.1, 0), (4.1, 0.6), (3.5, 1.0), (0.05, 1.0)],
            place, 48)
    b.lathe("hud", "enamel", [(2.9, 1.0), (2.9, 1.2)], place, 48)
    b.box("hud", "tomato", 0, 4.1, 1.0, 2.2, 1.2, 0.8, 0.2)
    b.prism("hud", "ink", rounded(0.8, 2.6, 0.2, 2, at=(0, 0.9)), 1.2, 1.5,
            place)
    b.prism("hud", "ink", rounded(1.9, 0.8, 0.2, 2, at=(0.6, 0)), 1.2, 1.5,
            place)


# --- The pictures.

def build_sky():
    """A photographer's tent: pale and neutral overhead, a dark band low down
    and a white one between them, for chrome, and a soft box round the sun.
    The vehicles' sky is as blue as the chrome would be. Returns the mapping
    node that turns it."""
    world = bpy.data.worlds.new("tent")
    world.use_nodes = True
    tree = world.node_tree
    tree.nodes.clear()
    link = tree.links.new

    def ramp(source, stops):
        made = tree.nodes.new("ShaderNodeValToRGB")
        elements = made.color_ramp.elements
        while len(elements) < len(stops):
            elements.new(0.5)
        for element, (place, value) in zip(elements, stops):
            element.position = place
            element.color = (value, value * 0.985, value * 0.95, 1.0)
        link(source, made.inputs["Fac"])
        return made.outputs["Color"]

    mapping = tree.nodes.new("ShaderNodeMapping")
    link(tree.nodes.new("ShaderNodeTexCoord").outputs["Generated"],
         mapping.inputs["Vector"])
    split = tree.nodes.new("ShaderNodeSeparateXYZ")
    link(mapping.outputs["Vector"], split.inputs["Vector"])
    towards = tree.nodes.new("ShaderNodeVectorMath")
    towards.operation = "DOT_PRODUCT"
    towards.inputs[1].default_value = vehicle["sun_direction"]()
    link(mapping.outputs["Vector"], towards.inputs[0])
    total = tree.nodes.new("ShaderNodeVectorMath")
    total.operation = "ADD"
    link(ramp(split.outputs["Z"], (
        (0.0, 0.10), (0.20, 0.02), (0.42, 0.02), (0.48, 1.0), (0.66, 0.95),
        (0.76, 0.10), (0.90, 0.22), (1.0, 0.62))), total.inputs[0])
    link(ramp(towards.outputs["Value"], (
        (0.0, 0.0), (0.86, 0.0), (0.95, 1.4), (1.0, 2.4))), total.inputs[1])
    background = tree.nodes.new("ShaderNodeBackground")
    link(total.outputs["Vector"], background.inputs["Color"])
    link(background.outputs["Background"],
         tree.nodes.new("ShaderNodeOutputWorld").inputs["Surface"])
    bpy.context.scene.world = world
    return mapping


def flatten(image):
    """Opaque: what little shows through is black."""
    width, height, data = image
    out = bytearray(data)
    for i in range(0, len(out), 4):
        out[i:i + 3] = bytes(c * out[i + 3] // 255 for c in out[i:i + 3])
        out[i + 3] = 255
    return width, height, bytes(out)


def mean(images):
    """The mean of pictures of one shape under different suns."""
    width, height, _ = images[0]
    out = bytearray()
    for texel in zip(*(image[2] for image in images)):
        out.append(round(sum(texel) / len(texel)))
    return width, height, bytes(out)


def spread(image, steps=3):
    """Gives transparent texels beside visible ones their colour, and the rest
    black, which packs better."""
    width, height, data = image
    out = bytearray(data)
    known = [out[4 * i + 3] > 0 for i in range(width * height)]
    for i, seen in enumerate(known):
        if not seen:
            out[4 * i:4 * i + 3] = b"\0\0\0"
    for _ in range(steps):
        found = []
        for i, seen in enumerate(known):
            if seen:
                continue
            x, y = i % width, i // width
            near = [4 * (j * width + k) for j in range(max(y - 1, 0),
                                                       min(y + 2, height))
                    for k in range(max(x - 1, 0), min(x + 2, width))
                    if known[j * width + k]]
            if near:
                found.append((i, [sum(out[n + c] for n in near) // len(near)
                                  for c in range(3)]))
        for i, colour in found:
            out[4 * i:4 * i + 3] = bytes(colour)
            known[i] = True
    return width, height, bytes(out)


def crop(image, left, top, wide, tall):
    width, _, data = image
    return wide, tall, b"".join(
        data[4 * ((top + y) * width + left):4 * ((top + y) * width + left
                                                 + wide)]
        for y in range(tall))


def glazed(image):
    """The frame, with its lip's shadow on the map and the glass's glare: a
    crescent along the window's upper left edge."""
    width, height, data = image
    out = bytearray(data)
    cx, cy = -FRAME[0] * TEXELS, FRAME[3] * TEXELS

    def bump(value, low, high):
        t = min(max((value - low) / (high - low), 0.0), 1.0)
        return t * t * (3 - 2 * t)

    for i in range(width * height):
        x = (i % width + 0.5 - cx) / TEXELS
        y = (cy - i // width - 0.5) / TEXELS
        r = math.hypot(x, y)
        if r > WINDOW + 0.5:
            continue
        north_west = (y - x) / (math.sqrt(2) * max(r, 1.0))
        shade = 0.55 * bump(r, WINDOW - 3 - 2.5 * (north_west + 1), WINDOW)
        inner = math.hypot(x - 5.0, y + 5.0)
        glare = 0.42 * bump(north_west, 0.35, 0.95) * bump(
            inner, 50.0, 50.8) * (1 - bump(r, 48.6, 49.4))
        top = out[4 * i + 3] / 255
        # The glare over the shade, and the metal over both.
        alpha = glare + shade * (1 - glare)
        if not alpha:
            continue
        light = 255 * glare / alpha
        total = top + alpha * (1 - top)
        for k in range(3):
            out[4 * i + k] = round((out[4 * i + k] * top + light * alpha
                                    * (1 - top)) / total)
        out[4 * i + 3] = round(255 * total)
    return width, height, bytes(out)


# Name: its builder, its size in px, and whether it is opaque, turns, or
# neither.
PICTURES = {
    "frame": (frame, (FRAME[2] - FRAME[0], FRAME[3] - FRAME[1]), "still"),
    "pointer": (pointer, (10, 18), "turns"),
    "needle": (needle, (8, 30), "turns"),
    "north": (north, (14, 14), "still"),
    "player": (player, (14, 18), "turns"),
    "zones": (zones, (3 * VAN[0], VAN[1]), "opaque"),
    "digits": (digits, (len(DRUMS) * DRUM[0] + 2, DRUM[1]), "opaque"),
    "shutter": (shutter, (20, 10), "opaque"),
}


def render(name, samples, path):
    build, (wide, tall), kind = PICTURES[name]

    def load(spec, given):
        model = parts["Building"]({})
        build(model)
        return model.parts

    vehicle["build_sky"] = build_sky
    # The studio empties the scene before it asks for its model.
    vehicle["load_car"] = load
    vehicle["dress"] = lambda *unused: None
    studio = vehicle["Studio"](name, None, 0)
    if "satin" in bpy.data.materials:
        turned(bpy.data.materials["satin"])
    studio.sun.data.energy = 2.2
    # The camera looks at the picture's middle.
    studio.scene.camera.location.y = (
        (FRAME[1] + FRAME[3]) / 2 / METRE if name == "frame" else 0.0)
    side = max(wide, tall)          # a square, as the camera fits its longer
    images = []
    # What turns is lit from four sides, so that no light turns with it.
    for heading in range(0, 64, 16) if kind == "turns" else (0,):
        studio.turn(heading)
        images.append(crop(
            studio.frame((side, side), side * TEXELS, samples, path),
            (side - wide) * TEXELS // 2, (side - tall) * TEXELS // 2,
            wide * TEXELS, tall * TEXELS))
    image = mean(images)
    if kind == "opaque":
        return flatten(image)
    return spread(glazed(image) if name == "frame" else image)


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    folder, samples = os.path.join(HERE, "..", "assets", "hud"), 512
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
    folder = os.path.abspath(folder)
    os.makedirs(folder, exist_ok=True)
    with tempfile.TemporaryDirectory() as temp:
        for name in names:
            vehicle["write_png"](os.path.join(folder, name + ".png"),
                                 render(name, samples,
                                        os.path.join(temp, "cell.png")))


main()
