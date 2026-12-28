"""Renders the pieces of the interface (DESIGN.md "Interface").

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_interface.py -- [--out DIR] [--only NAME ...]

DIR is assets/ui/ by default. The look is that of a render of the mid 90s:
nothing is traced, there is one lamp with Lambert and Phong added in screen
colours, metal reflects a small striped picture of a sky and a ground by its
normal alone, there is no anti-aliasing, and colours are of 16 bits (RGB565)
with a 4 x 4 dither.

PIECES, below, is the only list of them, in px of a 640 x 480 screen. The
pictures are in dots, the interface's own pixels: 480 x 360 on that screen, so
3 dots are 4 px. They are listed in pieces.txt, all in dots, one line for each:

    name width height outset_x outset_y left top right bottom middle frames

width and height are one frame's. The outsets are how far it reaches past the
piece on each side. left to bottom are the slices, the parts at its edges that
never stretch; none at all means that the piece has one size. middle is
"repeat" if what is between them is repeated, "rows" if its rows are spread
instead when it is taller, as it shades from top to bottom, and "-" if there is
none. frames are beside each other: the same thing turned, from -135 to 135
degrees.

Each piece is rendered at 16 texels per 3 dots and then read at the middle of
each dot. Uses the instrument's studio and shapes (art/render_hud.py). Needs
Blender 4.3; no numpy, no downloads.
"""

import math
import os
import random
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))


def functions_of(path):
    """A script's definitions, without running it."""
    scope = {"__file__": path}
    with open(path) as source:
        exec(source.read().rsplit("\nmain()", 1)[0], scope)
    return scope


hud = functions_of(os.path.join(HERE, "render_hud.py"))
parts, vehicle, bpy = hud["parts"], hud["vehicle"], hud["bpy"]
rounded, move, polar, ring, bead, screw = (hud[k] for k in (
    "rounded", "move", "polar", "ring", "bead", "screw"))
TEXELS, bump = hud["TEXELS"], hud["bump"]
KEY = 26          # even, so that 1.5 times it is whole

DOTS = 0.75                         # to a px
STEPS = 22                          # of the environment map
SAMPLES = 16

# Base colour (linear), metallic, roughness, clear coat, emission.
MATERIALS = hud["MATERIALS"]
CREAM, RED = (0.66, 0.53, 0.31), (0.50, 0.004, 0.003)
MATERIALS.update({
    "chrome": ((0.88, 0.89, 0.91), 1.0, 0.07, 0.0, 0.10),
    "satin": ((0.80, 0.80, 0.80), 1.0, 0.24, 0.0, 0.0),
    "tomato": ((0.36, 0.0, 0.0), 0.0, 0.25, 1.0, 0.0),
    "blade": (RED, 0.0, 0.25, 1.0, 0.25),
    "plate": ((0.010, 0.010, 0.014), 0.0, 0.25, 1.0, 0.0),
    "panel": ((0.050, 0.050, 0.060), 0.55, 0.28, 1.0, 0.0),
    "key": (CREAM, 0.0, 0.22, 1.0, 0.0),
    "key_lit": ((0.72, 0.21, 0.004), 0.0, 0.18, 1.0, 0.42),
    "key_off": ((0.17, 0.155, 0.13), 0.0, 0.5, 0.25, 0.0),
    "nameplate": (CREAM, 0.0, 0.25, 1.0, 0.0),
    "ivory": (CREAM, 0.0, 0.25, 1.0, 0.25),
    "drum": ((0.012, 0.012, 0.014), 0.0, 0.25, 1.0, 0.0),
    "cap": ((0.030, 0.030, 0.036), 0.1, 0.22, 1.0, 0.0),
    "cap_side": ((0.012, 0.012, 0.015), 0.1, 0.25, 1.0, 0.0),
    "cap_edge": ((0.24, 0.235, 0.27), 0.0, 0.35, 0.5, 0.0),
    "field": ((0.018, 0.007, 0.003), 0.0, 0.3, 0.3, 0.0),
    "amber": ((0.70, 0.31, 0.035), 0.0, 0.25, 0.0, 0.45),
    "lamp_on": ((0.95, 0.30, 0.008), 0.0, 0.10, 1.0, 0.55),
    "lamp_out": ((0.10, 0.045, 0.012), 0.0, 0.08, 1.0, 0.0),
    "caret": ((1.0, 0.50, 0.05), 0.0, 0.4, 0.0, 0.9),
    "cheese": ((0.80, 0.50, 0.03), 0.0, 0.3, 0.5, 0.15),
    "focus": ((1.0, 1.0, 1.0), 0.0, 0.4, 0.0, 1.0),
    # The pop-up windows.
    "tin": ((0.70, 0.69, 0.67), 1.0, 0.25, 0.0, 0.0),
})
OFF = {"key": "key_off", "chrome": "steel_off"}
MATERIALS["steel_off"] = ((0.22, 0.22, 0.23), 1.0, 0.4, 0.0, 0.0)

# Place along the environment map, colour on the screen. Flat faces see 0.5.
CHROME = ((0.00, (0.10, 0.07, 0.06)), (0.16, (0.34, 0.25, 0.19)),
          (0.30, (0.72, 0.62, 0.50)), (0.38, (0.93, 0.88, 0.78)),
          (0.385, (0.09, 0.09, 0.14)), (0.46, (0.36, 0.38, 0.46)),
          (0.62, (0.74, 0.77, 0.84)), (0.74, (1.0, 1.0, 1.0)),
          (0.82, (0.72, 0.77, 0.88)), (1.00, (0.20, 0.24, 0.40)))
TIN = ((0.00, (0.30, 0.29, 0.30)), (0.22, (0.52, 0.51, 0.50)),
       (0.40, (0.74, 0.73, 0.71)), (0.50, (0.62, 0.62, 0.62)),
       (0.60, (0.76, 0.76, 0.76)), (0.70, (0.95, 0.95, 0.94)),
       (0.80, (0.70, 0.70, 0.72)), (1.00, (0.42, 0.42, 0.46)))


def material(name):
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    base, metallic, roughness, coat, light = MATERIALS[name]
    if metallic < 0.9:
        metallic = 0.0
    base = [min(1.0, c) ** (1 / 2.2) for c in base]
    made = bpy.data.materials.new(name)
    made.use_nodes = True
    tree = made.node_tree
    tree.nodes.clear()

    def node(kind, *given, out=0, **settings):
        n = tree.nodes.new("ShaderNode" + kind)
        for k, v in settings.items():
            setattr(n, k, v)
        for i, v in enumerate(given):
            if isinstance(v, bpy.types.NodeSocket):
                tree.links.new(v, n.inputs[i])
            elif v is not None:
                n.inputs[i].default_value = v
        return n.outputs[out]

    def calc(operation, *given, **k):
        return node("Math", *given, operation=operation, **k)

    def vec(operation, *given):
        at = 1 if operation == "DOT_PRODUCT" else 0
        return node("VectorMath", *given, operation=operation, out=at)

    def scaled(colour, amount):
        n = tree.nodes.new("ShaderNodeVectorMath")
        n.operation = "SCALE"
        for socket, v in ((n.inputs[0], colour), (n.inputs["Scale"], amount)):
            if isinstance(v, bpy.types.NodeSocket):
                tree.links.new(v, socket)
            else:
                socket.default_value = v
        return n.outputs[0]

    geometry = tree.nodes.new("ShaderNodeNewGeometry")
    normal, place = geometry.outputs["Normal"], geometry.outputs["Position"]
    lamp = tuple(vehicle["sun_direction"]())
    mirror = vec("REFLECT", (0.0, 0.0, -1.0), normal)
    dull = name in ("void", "ink", "focus", "ivory", "caret", "amber")
    diffuse = calc("MAXIMUM", vec("DOT_PRODUCT", normal, lamp), 0.0)
    total = scaled(tuple(base), calc(
        "ADD", calc("MULTIPLY", diffuse, 0.78 * (1 - metallic)),
        0.42 * (1 - metallic) + (0.75 if name == "focus" else light)))
    if metallic > 0.9 or name in ("tomato", "plate", "panel"):
        # Lengthwise the map leans, so that the uprights shine too.
        along = vec("DOT_PRODUCT", mirror, (-0.42, 0.90, 0.0))
        along = calc("ADD", calc("MULTIPLY", along, 0.5), 0.5)
        if name == "satin":     # a sheen in two fans, as a turned disc's
            round_ = vec("NORMALIZE", vec(
                "MULTIPLY", place, (1.0, 1.0, 0.0)))
            fan = calc("ABSOLUTE", vec("DOT_PRODUCT", round_, (
                -math.sqrt(0.5), math.sqrt(0.5), 0.0)))
            along = calc("ADD", calc("MULTIPLY", calc(
                "POWER", fan, 5.0), 0.40), 0.33)
        along = calc("DIVIDE", calc("ADD", calc("FLOOR", calc(
            "MULTIPLY", along, float(STEPS))), 0.5), float(STEPS))
        ramp = tree.nodes.new("ShaderNodeValToRGB")
        ramp.color_ramp.interpolation = "LINEAR"
        stops = CHROME if name in ("chrome", "brass", "tomato", "plate",
                                   "panel") else TIN
        elements = ramp.color_ramp.elements
        while len(elements) < len(stops):
            elements.new(0.5)
        for element, (at, colour) in zip(elements, stops):
            element.position, element.color = at, (*colour, 1.0)
        tree.links.new(along, ramp.inputs[0])
        seen = ramp.outputs[0]
        if name == "brass":
            seen = vec("MULTIPLY", seen, tuple(base))
        total = vec("ADD", total, scaled(
            seen, 1.0 if metallic > 0.9 else 0.20 if name == "tomato"
            else 0.16))
    if not dull:
        shine = calc("POWER", calc("MAXIMUM", vec(
            "DOT_PRODUCT", mirror, lamp), 0.0), 24.0 if roughness < 0.3
            else 14.0)
        total = vec("ADD", total, scaled((1.0, 1.0, 1.0), calc(
            "MULTIPLY", shine, 0.95 if roughness < 0.3 else 0.35)))
    total = vec("MINIMUM", total, (1.0, 1.0, 1.0))
    # It was all summed in screen colours: undo what the output will do.
    split = tree.nodes.new("ShaderNodeSeparateXYZ")
    tree.links.new(total, split.inputs[0])
    join = tree.nodes.new("ShaderNodeCombineXYZ")
    for i in range(3):
        v = calc("POWER", calc("DIVIDE", calc("ADD", split.outputs[i], 0.055),
                               1.055), 2.4)
        tree.links.new(v, join.inputs[i])
    glow = node("Emission", join.outputs[0], 1.0)
    end = tree.nodes.new("ShaderNodeOutputMaterial")
    tree.links.new(glow, end.inputs["Surface"])
    return made


parts["material"] = material


def swapped(build, swap):
    """The same shape in other materials."""
    def made(b):
        b.swap = swap
        build(b)
    return made


# --- Curved shapes: a flat one shows a single point of the sky.

def outline(wide, tall, radius, counts):
    """A round rectangle with points along its straight sides too."""
    corners, out, steps = rounded(wide, tall, radius, 12), [], 13
    for side in range(4):
        corner = corners[side * steps:(side + 1) * steps]
        out += corner
        (x0, y0), (x1, y1) = corner[-1], corners[(side + 1) * steps % 52]
        n = counts[side % 2]
        out += [(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n)
                for i in range(1, n)]
    return out


def swept(b, name, wide, tall, radius, profile, lift=None, at=(0, 0),
          least=0.02):
    """A profile of (inset, height) taken round a rectangle; `lift` adds to
    the height by the place. Closed on top if the last inset leaves room."""
    counts = (max(2, round(tall / 2)), max(2, round(wide / 2)))
    points, n = [], 0
    for inset, z in profile:
        ring_ = outline(wide - 2 * inset, tall - 2 * inset,
                        max(least, radius - inset), counts)
        n = len(ring_)
        points += [(at[0] + x, at[1] + y, z + (lift(x, y) if lift else 0.0))
                   for x, y in ring_]
    faces = parts["bands"](len(profile), n)
    last = len(points)
    if min(wide, tall) / 2 - profile[-1][0] > 0.2 and profile[-1][0] >= 0 and (
            lift is None and profile[-1][1] > profile[0][1]):
        faces.append(tuple(range(last - n, last)))
    b.add("hud", name, points, faces, sharp=70.0)


def cushion(b, name, wide, tall, radius, edge, arch, z=0.0, at=(0, 0),
            roll=None):
    """Glossy and domed: its edge rolls over `roll` px, `edge` high, and the
    whole is a barrel, `arch` higher along its middle than at the sides."""
    roll, half = roll or radius, tall / 2
    insets = [roll * (1 - math.cos(math.pi / 2 * i / 12)) for i in range(13)]
    rest = min(wide, tall) / 2 - 0.02 - roll
    insets += [roll + rest * i / 14 for i in range(1, 15)]
    profile = [(d, z + edge * math.sqrt(max(0.0, 1 - (
        1 - min(d / roll, 1.0)) ** 2))) for d in insets]
    swept(b, name, wide, tall, radius, profile,
          lambda x, y: arch * (1 - (y / half) ** 2), at)


def rail(b, name, wide, tall, radius, across, high, z=0.0, at=(0, 0),
         power=2.0, least=0.02):
    """A bar bent round a rectangle; power 2 is half round, more is flatter
    on top."""
    rows = [(1 - math.cos(math.pi * i / 20)) / 2 for i in range(21)]
    swept(b, name, wide, tall, radius, [
        (across * t, z + high * (1 - abs(2 * t - 1) ** power) ** (1 / power))
        for t in rows], at=at, least=least)


# --- Windows.

def window(b):
    """Car body: lacquer between two chrome trims, round a glossy plate."""
    b.prism("hud", "void", rounded(108, 108, 24), -5, -1)
    rail(b, "tomato", 101, 101, 20.5, 20.5, 6.5, -1, power=2.3, least=11.5)
    rail(b, "chrome", 108, 108, 24, 5.0, 5.5, 0)
    rail(b, "chrome", 62, 62, 11.5, 4.6, 5.0, 0)
    cushion(b, "plate", 55, 55, 9.0, 3.0, 0.0, -1.5, roll=9.0)


def well(b, name="void", wide=36, tall=36, radius=4, rim=3.4):
    """A chrome lip round a dark well."""
    rail(b, "chrome", wide + 2 * rim, tall + 2 * rim, radius + rim, rim, 3.4)
    b.prism("hud", name, rounded(wide + 0.6, tall + 0.6, radius), 0, 0.3)


def tin(b):
    """A lid pressed from sheet: a rolled edge, a flat flange for rivets, a
    stamped bead and a face that bulges a little."""
    rail(b, "tin", 108, 108, 15, 4.4, 4.6)
    swept(b, "tin", 100.4, 100.4, 11.4, [(0, 1.0), (1.2, 1.6), (3.0, 1.7), (
        9.6, 1.7), (11.0, 1.4), (12.6, 0.4)], least=8.5)
    rail(b, "tin", 78.4, 78.4, 8.8, 5.0, 3.6, 0.2, least=6)
    cushion(b, "tin", 69.6, 69.6, 6.2, 1.8, 4.6, -1.6, roll=5.0)


def rivet(b, name):
    b.lathe("hud", "void", [(4.0, -1), (4.0, 0.15)], move(0, 0, 0), 64)
    b.lathe("hud", name, [(3.5 * math.cos(math.pi / 2 * i / 12) + 0.02,
                           2.5 * math.sin(math.pi / 2 * i / 12))
                          for i in range(13)], move(0, 0, 0), 64)


def panel(b):
    """A raised plate for a group of controls."""
    b.prism("hud", "void", rounded(40, 40, 7), -1, 0.2)
    cushion(b, "panel", 38.4, 38.4, 6.2, 2.6, 0.8)


def readout(b):
    b.prism("hud", "field", rounded(36, 36, 4), 0, 0.4)


def plate(b):
    b.prism("hud", "void", rounded(62, 30, 7), 0, 0.4)
    rail(b, "chrome", 60, 28, 6.4, 3.6, 3.6)
    cushion(b, "nameplate", 53.6, 21.6, 3.4, 1.2, 1.5, 0.6)
    for side in (-1, 1):
        screw(b, (side * 19, 0), 2.7, 2.6, 40 * side)


def row(b):
    b.prism("hud", "void", rounded(40, 28, 4.5), -1, 0.2)
    cushion(b, "plate", 38.8, 26.8, 4, 1.8, 0.9)


def tag(b):
    """The red plate of what is chosen, in a white line in a dark one."""
    wide, tall = 48, 38
    b.prism("hud", "ink", rounded(wide, tall, 8.5), 0, 0.6)
    b.frame("hud", "focus", rounded(wide - 2.6, tall - 2.6, 7.4),
            rounded(wide - 8.4, tall - 8.4, 5), 0.4, 1.6, 0.4)
    cushion(b, "tomato", wide - 10, tall - 10, 4.4, 2.2, 1.6, 0.6)


def line(b):
    b.prism("hud", "void", rounded(16, 1.6, 0.4, 2), 0, 0.2)
    b.tube("hud", "chrome", [(x, -1.5, 0.2) for x in (-9, 0, 9)], 0.8, 12)


def bar(b):
    b.tube("hud", "chrome", [(x, 0, 0.4) for x in (-15, 0, 15)], 3.0, 32)


def bulb(b, name):
    socket(b, (0, 0), 0)
    if name == "bulb":
        b.lathe("hud", name, [(3.1, 0.6), (3.0, 1.7), (2.4, 2.9), (1.3, 3.6),
                              (0.05, 3.8)], move(0, 0, 0), 40)


def socket(b, at, z):
    ring(b, "brass", [(r, z + h) for r, h in bead(3.0, 4.2, 0, 2.2, 6)], at, 40)
    b.lathe("hud", "bulb_off", [(3.1, z + 0.4), (3.0, z + 1.4), (2.4, z + 2.6),
                                (1.3, z + 3.3), (0.05, z + 3.5)],
            move(*at, 0), 40)


# --- The tuning glass.

def glass(b):
    b.box("hud", "amber", 0, 0, -2, 140, 80, 2, 0.0)


def glazed(image):
    """Darker and redder in its borders, with a band of glare along its top;
    even between them, so that it can stretch."""
    width, height, data = image
    out = bytearray(data)
    for i in range(width * height):
        x, y = (i % width + 0.5) / TEXELS, (i // width + 0.5) / TEXELS
        side = max(0.0, 1 - min(x, width / TEXELS - x) / 40)
        edge = max(0.0, 1 - y / 20, 1 - (height / TEXELS - y) / 24)
        far = min(1.0, 0.10 + (side ** 2.2 + edge ** 1.8) * 0.6)
        glare = 0.22 * bump(14.0 - 6.0 * side ** 2 - y, 0.0, 1.6)
        for k, loss in enumerate((0.22, 0.42, 0.65)):
            v = out[4 * i + k] * (1 - loss * far)
            out[4 * i + k] = round(v + (255 - v) * glare)
    return width, height, bytes(out)


def triangle(b, name, at, size, turn, z=0.0):
    b.prism("hud", name, [polar(a, size) for a in (0, 240, 120)], 0, 0.8,
            move(*at, z, turn), bevel=0.3)


def needle(b, tall):
    b.prism("hud", "blade", rounded(3.6, tall, 0.8, 3), 0.6, 2.2, bevel=0.5)
    triangle(b, "blade", (0, tall / 2 - 4.6), 8, 180, 1.7)
    triangle(b, "blade", (0, -tall / 2 + 4.6), 8, 0, 1.7)


def tick(b, name, wide, tall):
    b.prism("hud", name, rounded(wide, tall, min(0.4, wide / 3), 2), 0, 0.3)


# --- Keys: domed plastic in a chrome bezel.

def key(b, state):
    """The finger's side of it bulges; pressed, it is lower and hollow."""
    b.prism("hud", "void", rounded(46.8, KEY + 6.8, 8.6), -1, 0.2)
    rail(b, "chrome", 46, KEY + 6, 8.4, 3.0, 3.0)
    b.prism("hud", "void", rounded(41, KEY + 1, 5.6), 0, 0.4)
    if state == "down":
        cushion(b, "key", 38.8, KEY - 1.2, 4.6, 1.0, -1.6, 1.8, roll=3.0)
    else:
        cushion(b, "key_lit" if state == "lit" else "key", 40, KEY, 5.4, 3.6,
                2.3, 0.2)


def focus(b):
    """Outside a key's bezel."""
    b.frame("hud", "ink", rounded(55, KEY + 15, 11.5),
            rounded(47, KEY + 7, 8.6), 0, 0.8)
    b.frame("hud", "focus", rounded(53.4, KEY + 13.4, 10.8),
            rounded(48, KEY + 8, 8.6), 0.6, 1.8, 0.4)


def pointer(b):
    b.prism("hud", "ink", [polar(a, 11.4) for a in (0, 240, 120)], 0, 0.6,
            move(-2, 0, 0, -90))
    triangle(b, "cheese", (-2, 0), 8.0, -90, 0.6)


# --- The knob, in its seat.

KNOB = 58.0                         # its radius
DIMPLE = 13.5


def knob(b):
    """Machined on a lathe, with a black grip of small ribs, in its seat."""
    b.prism("hud", "void", rounded(2 * KNOB + 3, 2 * KNOB + 3, KNOB + 1.4,
                                   24), 0, 0.2)
    b.lathe("hud", "drum", [(KNOB, 0), (KNOB, 7), (KNOB - 1.2, 8.4),
                            (KNOB - 7, 8.4)], move(0, 0, 0), 144)
    for i in range(72):
        x, y = polar(i * 5, KNOB - 2.4)
        b.prism("hud", "drum", rounded(1.9, 5.2, 0.6, 2), 7.6, 9.4,
                move(x, y, 0, -i * 5), bevel=0.4)
    ring(b, "chrome", bead(KNOB - 8.2, KNOB - 5.2, 7, 11.6))
    b.lathe("hud", "satin", [(KNOB - 7.4, 7), (KNOB - 7.4, 10.6),
                             (KNOB - 9, 11.0), (0.05, 11.0)],
            move(0, 0, 0), 180)


def dimple(b):
    ring(b, "chrome", bead(DIMPLE - 1.8, DIMPLE, 0, 1.6), sides=96)
    b.lathe("hud", "drum", [(DIMPLE - 1, 0.6), (DIMPLE - 3, 0.1),
                            (DIMPLE - 6, -1.8), (DIMPLE - 9, -2.9),
                            (0.05, -3.4)], move(0, 0, 0), 96, caps=False)


def mark(b):
    b.prism("hud", "blade", rounded(3.4, 9, 1.2, 4), 0, 1.4, bevel=0.5)


# --- Switches.

def lamp(b, name):
    ring(b, "chrome", bead(4.3, 6.2, 0, 2.6, 8), sides=64)
    b.lathe("hud", name, [(4.5, 0.6), (4.2, 2.0), (3.2, 3.3), (1.6, 4.0),
                          (0.05, 4.2)], move(0, 0, 0), 48)


def toggle(b, on):
    """A bat handle in a slot."""
    rail(b, "chrome", 44, 22, 10.9, 3.0, 3.2)
    b.prism("hud", "void", rounded(40, 18, 8.9, 16), 0, 0.3)
    if on:                          # the lit end that the handle uncovers
        b.prism("hud", "lamp_on", rounded(15, 12, 5.8, 12, at=(-9.5, 0)), 0,
                0.7, bevel=0.3)
    s = 1 if on else -1
    ring(b, "satin", bead(3.4, 7.2, 0, 3.0), sides=64)
    b.tube("hud", "chrome", [(s * x, 0, 3 + x * 0.42)
                             for x in (-1, 3, 7, 11)],
           lambda along: 2.3 + 2.4 * along, 32)
    b.ball("hud", "chrome", move(s * 11.2, 0, 7.8), 5.0, 48)


def check(b, on):
    b.prism("hud", "void", rounded(19, 19, 4.4), -1, 0.2)
    rail(b, "chrome", 18, 18, 4.4, 2.8, 3.0)
    if on:
        cushion(b, "key_lit", 13, 13, 2.6, 1.0, 0.7)
    else:
        b.prism("hud", "void", rounded(13.8, 13.8, 2), 0, 0.3)
    if on:
        b.prism("hud", "ink", [(-4.8, 0.2), (-1.5, -4.2), (4.9, 3.1),
                               (3.1, 4.7), (-1.4, -0.7), (-3.0, 1.7)], 1.6,
                2.2)


def groove(b, wide, tall):
    rail(b, "chrome", wide, tall, 4.9, 2.0, 2.2)
    b.prism("hud", "void", rounded(wide - 3.6, tall - 3.6, 3.1, 12), 0, 0.3)


def fill(b):
    cushion(b, "lamp_on", 24, 4, 1.9, 1.6, 0.0)


def handle(b):
    """The slider's: chrome, waisted, with a red line."""
    b.prism("hud", "void", rounded(17, 27, 3.6), -1, 0.2)
    cushion(b, "chrome", 15.6, 25.6, 3.4, 3.4, 1.6)
    for side in (-1, 1):
        for i in (0, 1):
            b.prism("hud", "ink", rounded(0.8, 17, 0.2, 2, at=(
                side * (3.3 + 1.7 * i), 0)), 4.9, 5.2)
    b.prism("hud", "blade", rounded(2.2, 21, 0.6, 3), 4.9, 5.6, bevel=0.3)


def thumb(b):
    cushion(b, "chrome", 7, 24, 3.4, 3.2, 0.0)


# --- Keys of the keyboard and the gamepad, all blank.

def cap(b, state):
    """Black and glossy, so that it is not taken for a button of the menu."""
    wide, tall = 32, 26
    lit = state == "lit"
    b.prism("hud", "void", rounded(wide + 2.6, tall + 2.6, 6), -1, 0.2)
    cushion(b, "key_lit" if lit else "cap_side", wide, tall, 5,
            1.6 if state == "down" else 3.4, 0.0, roll=3.4)
    top = 1.7 if state == "down" else 3.5
    rail(b, "key_lit" if lit else "cap_edge", wide - 4.4, tall - 6, 4.0, 1.4,
         0.9, top - 0.2, (0, 1.0))
    cushion(b, "key_lit" if lit else "cap", wide - 6.4, tall - 8, 3.2, 0.8,
            -0.5 if state == "down" else 1.5, top - 0.3, (0, 1.0))


def pad_button(b, state):
    b.lathe("hud", "void", [(13.6, -1), (13.6, 0.2)], move(0, 0, 0), 64)
    ring(b, "chrome", bead(10.8, 13, 0, 2.4), sides=96)
    top = 1.6 if state == "down" else 3.6
    b.lathe("hud", "key_lit" if state == "lit" else "cap",
            [(10.6 * math.cos(math.pi / 2 * i / 16) + 0.02,
              top * 1.5 * math.sin(math.pi / 2 * i / 16))
             for i in range(17)],
            move(0, 0, 0), 96)


def pad_stick(b):
    b.lathe("hud", "void", [(14.8, -1), (14.8, 0.2)], move(0, 0, 0), 64)
    ring(b, "chrome", bead(12.6, 14.2, 0, 1.8), sides=96)
    b.lathe("hud", "cap_side", [(11.6, 0), (11.6, 3.4), (10.6, 4.4)],
            move(0, 0, 0), 96)
    ring(b, "cap", bead(8.2, 11.2, 3, 6.0), sides=96)
    b.lathe("hud", "cap", [(8.4, 4.4), (5, 3.6), (0.05, 3.3)], move(0, 0, 0),
            96, caps=False)
    for a in range(0, 360, 90):
        b.prism("hud", "cap_edge", rounded(3.2, 1.0, 0.4, 2), 5.6, 6.2,
                move(*polar(a, 9.7), 0, -a))


def pad_cross(b):
    b.lathe("hud", "void", [(14.8, -1), (14.8, 0.2)], move(0, 0, 0), 64)
    ring(b, "chrome", bead(12.8, 14.2, 0, 1.6), sides=96)
    arm = 4.2
    b.prism("hud", "cap", [(arm, -arm), (11.6, -arm), (11.6, arm), (arm, arm),
                           (arm, 11.6), (-arm, 11.6), (-arm, arm),
                           (-11.6, arm), (-11.6, -arm), (-arm, -arm),
                           (-arm, -11.6), (arm, -11.6)], 0, 3.8, bevel=0.9)
    b.lathe("hud", "cap_side", [(2.6, 3.7), (2.4, 3.95), (0.05, 3.9)],
            move(0, 0, 0), 48)


def pad_shoulder(b):
    b.prism("hud", "void", rounded(33.4, 21.4, 8.6, 12), -1, 0.2)
    rail(b, "chrome", 32, 20, 8, 2.6, 2.4)
    cushion(b, "cap", 27.4, 15.4, 5.6, 2.6, 1.4)


def pad_trigger(b):
    """Taller, with a straight foot: it is pulled, not pressed."""
    def shape(grow):
        r = 11 + grow
        top = [(r * math.cos(math.pi * i / 24), 1 + r * math.sin(
            math.pi * i / 24)) for i in range(25)]
        return top + [(-r, -12 - grow), (r, -12 - grow)]
    b.prism("hud", "void", shape(1.4), -1, 0.2)
    b.prism("hud", "chrome", shape(0.6), 0, 1.8, bevel=0.7)
    b.prism("hud", "cap", shape(-1.2), 0, 4.2, bevel=2.6)
    b.prism("hud", "cap_edge", rounded(13, 1.1, 0.4, 2, at=(0, -8.4)), 4.0,
            4.5)


FACE = 8.6                          # from a gamepad's middle to a face button


def pad_face(b):
    """The four buttons by their place, as their names differ."""
    b.lathe("hud", "void", [(15.4, -1), (15.4, 0.2)], move(0, 0, 0), 96)
    b.lathe("hud", "panel", [(14.6, 0), (14.6, 0.8), (14.0, 1.2),
                             (0.05, 1.2)], move(0, 0, 0), 96)
    for a in range(0, 360, 90):
        dome(b, "cap", polar(a, FACE))


def dome(b, name, at=(0, 0)):
    ring(b, "chrome", bead(3.7, 4.8, 1, 2.4), at, 48)
    b.lathe("hud", name, [(3.8, 1), (3.7, 2.4), (2.6, 3.2), (0.05, 3.5)],
            move(*at, 0), 48)


# --- The table: name, builder, picture (w, h), outset, slices, kind, use.
# `outset` may be (sides, above and below). `use` tells a reader what it is.

def P(name, build, size, outset, slices, use, kind="still", turned=(1, 0),
      **more):
    """turned: how many frames, and how far from the middle they are put."""
    return {"name": name, "build": build, "size": size,
            "outset": (outset, outset) if isinstance(outset, (int, float))
            else outset, "slices": slices, "use": use, "kind": kind,
            "turned": turned, **more}


def arrow(name, turn):
    return lambda b: triangle(b, name, (0, 0), 6.6, turn)


NONE = (0, 0, 0, 0)
PIECES = [
    P("window", window, (120, 120), 6,
      (52, 52, 52, 52), "Window: marquee frame and dark plate, bulbs apart"),
    P("tin", tin, (120, 120), 6,
      (34, 34, 34, 34), "Pop-up window: bare tin, rivets apart", dome=True),
    P("rivet", lambda b: rivet(b, "chrome"), (10, 10), 0, NONE,
      "Rivet of a tin window"),
    P("brushed", None, (64, 64), 0, NONE,
      "Brush lines over bare tin, repeated, never stretched", "brushed"),
    P("shadow", None, (120, 120), 24, (56, 56, 56, 56),
      "Soft shadow under a window, 6 px lower", "soft", soft=(24, 24, 0.55)),
    P("bulb_off", lambda b: bulb(b, "bulb_off"), (12, 12), 0, NONE,
      "Bulb, out", state="off"),
    P("bulb_on", lambda b: bulb(b, "bulb"), (12, 12), 0, NONE,
      "Bulb, lit", state="on"),
    P("glow", None, (32, 32), 0, NONE, "Glow under a lit bulb or lamp",
      "glow"),
    P("plate", plate, (64, 32), 2, (24, 0, 24, 0),
      "Blank nameplate in the top rail"),
    P("panel", panel, (44, 44), 2, (14, 14, 14, 14),
      "Raised plate for a group of controls", dome=True),
    P("well", well, (44, 44), 4,
      (14, 14, 14, 14), "Chrome lip round a dark well: glass, list, speaker"),
    P("bar", bar, (24, 8), 0, (8, 0, 8, 0), "Bar of the speaker"),
    P("line", line, (16, 6), 0, (4, 0, 4, 0), "Dividing line"),
    P("screw", lambda b: screw(b, (0, 0), 0, 2.6, 35), (8, 8), 0, NONE,
      "Screw"),
    P("glass", glass, (120, 52), 0, (40, 20, 40, 24),
      "Lit tuning glass, inside a well", "opaque", finish=glazed),
    P("readout", readout, (36, 36), 0, (8, 8, 8, 8),
      "Dark window for a number on the glass"),
    P("tick", lambda b: tick(b, "ink", 1.7, 11), (4, 14), 0, NONE,
      "Long tick of the glass"),
    P("tick_short", lambda b: tick(b, "ink", 0.9, 6.5), (4, 10), 0, NONE,
      "Short tick of the glass"),
    P("needle", lambda b: needle(b, 52), (20, 56), 2,
      (0, 20, 0, 20), "Needle of the glass"),
    P("tag", tag, (52, 42), 2, (16, 16, 16, 16),
      "Red plate behind the entry or list row in focus", dome=True),
    P("knob", knob, (124, 124), 2, NONE, "Knob's body in its seat"),
    P("dimple", dimple, (30, 30), 0, NONE,
      "Finger's dimple, 32 px from the knob's middle"),
    P("mark", mark, (6, 12), 0, NONE,
      "Red mark, 51 px from the knob's middle", turned=(21, 51)),
    P("scale", lambda b: tick(b, "ivory", 2.2, 8), (4, 12), 0, NONE,
      "Long tick round the knob, 67 px out", turned=(11, 67), state="off"),
    P("scale_on", lambda b: tick(b, "lamp_on", 2.2, 8), (4, 12), 0, NONE,
      "The same, up to the value", turned=(11, 67), state="on"),
    P("scale_short", lambda b: tick(b, "ivory", 1.4, 4.6), (4, 8), 0,
      NONE, "Short tick round the knob, 65.4 px out", turned=(11, 65.4),
      state="off"),
    P("scale_short_on", lambda b: tick(b, "lamp_on", 1.4, 4.6), (4, 8), 0,
      NONE, "The same, up to the value", turned=(11, 65.4), state="on"),
]
KEY_ROOM = dict(dome=True, size=(48, KEY + 8), outset=4,
                slices=(12, 12, 12, 12))
for state, build, down in (
        ("normal", lambda b: key(b, ""), -0.5),
        ("pressed", lambda b: key(b, "down"), 0.5),
        ("lit", lambda b: key(b, "lit"), 0),
        ("disabled", swapped(lambda b: key(b, ""), OFF), -0.5)):
    PIECES.append(P("key" + ("" if state == "normal" else "_" + state),
                    build, **KEY_ROOM, use="Push key", state=state,
                    word=down))
PIECES += [
    P("focus", focus, (56, KEY + 16), 8,
      (16, 16, 16, 16), "White ring round whatever has the focus",
      state="focused"),
    P("pointer", pointer, (26, 26), 0, NONE,
      "Yellow pointer: from the key in focus to its knob"),
]
for name, turn in (("left", 90), ("right", -90), ("up", 0), ("down", 180)):
    for colour, end in (("ink", ""), ("ivory", "_ivory")):
        PIECES.append(P(f"arrow_{name}{end}", arrow(colour, turn),
                        (16, 16), 0, NONE, "Arrow, on a square key"
                        if colour == "ink" else "Arrow, on the dark plate",
                        state="ink" if colour == "ink" else "ivory"))
for on in (False, True):
    end, state = ("_on", "on") if on else ("_off", "off")
    PIECES += [
        P("lamp" + end, lambda b, o=on: lamp(
            b, "lamp_on" if o else "lamp_out"), (14, 14), 0, NONE,
          "Pilot lamp", state=state),
        P("toggle" + end, lambda b, o=on: toggle(b, o), (48, 26), 2, NONE,
          "Toggle switch", state=state),
        P("check" + end, lambda b, o=on: check(b, o), (22, 22), 2, NONE,
          "Checkbox", state=state)]
PIECES += [
    P("groove", lambda b: groove(b, 32, 10), (36, 14), 2, (10, 0, 10, 0),
      "Slider's track"),
    P("fill", fill, (28, 8), 2, (8, 0, 8, 0),
      "Lit part of the slider's track"),
    P("handle", handle, (20, 30), 2, NONE, "Slider's handle"),
    P("groove_v", lambda b: groove(b, 10, 32), (14, 36), 2,
      (0, 10, 0, 10), "Scrollbar's track"),
    P("thumb", thumb, (10, 28), 2, (0, 8, 0, 8), "Scrollbar's thumb"),
    P("field", lambda b: well(b, "field", 34, 20, 3, 2.8),
      (42, 28), 4, (12, 12, 12, 12), "Text field"),
    P("caret", lambda b: b.prism("hud", "caret", rounded(
        2, 16, 0.5, 3), 0, 0.5), (4, 20), (1, 2), (0, 6, 0, 6),
      "Caret of the text field; blinks"),
    P("row", row, (44, 32), 2, (10, 10, 10, 10),
      "List row; in focus use tag", state="normal", dome=True),
]
for state in ("normal", "pressed", "lit"):
    end = "" if state == "normal" else "_" + state
    PIECES += [
        P("cap" + end, lambda b, s=state: cap(
            b, {"pressed": "down"}.get(s, s)), (40, 34), 4, (14, 12, 14, 14),
          "Blank keyboard key", state=state, dome=True,
          word=0 if state == "pressed" else -1),
        P("pad_button" + end, lambda b, s=state: pad_button(
            b, {"pressed": "down"}.get(s, s)), (30, 30), 2, NONE,
          "Blank gamepad button", state=state)]
PIECES += [
    P("pad_face", pad_face, (32, 32), 0, NONE,
      "The gamepad's four face buttons, by place"),
    P("pad_face_on", lambda b: dome(b, "lamp_on"), (12, 12), 0, NONE,
      "One of them lit: 8.6 px from the middle", state="on"),
    P("pad_stick", pad_stick, (32, 32), 1, NONE, "Gamepad stick"),
    P("pad_cross", pad_cross, (32, 32), 1, NONE, "Gamepad cross"),
    P("pad_shoulder", pad_shoulder, (36, 24), 2, (12, 0, 12, 0),
      "Blank gamepad shoulder button"),
    P("pad_trigger", pad_trigger, (28, 30), 2, NONE,
      "Blank gamepad trigger"),
]


# --- After the render: 4 texels per px.

def soft_shadow(piece):
    """Black, fading outwards; computed, as it has no light."""
    wide, tall = (v * TEXELS for v in piece["size"])
    outset, radius, dark = piece["soft"]
    half = wide / TEXELS / 2 - outset
    out = bytearray(4 * wide * tall)
    for i in range(wide * tall):
        x = abs((i % wide + 0.5) / TEXELS - wide / TEXELS / 2) - half + radius
        y = abs((i // wide + 0.5) / TEXELS - tall / TEXELS / 2) - half + radius
        far = (math.hypot(max(x, 0), max(y, 0)) + min(max(x, y), 0)) - radius
        out[4 * i + 3] = round(255 * dark * (1 - bump(far, -outset * 0.5,
                                                     outset - 1)))
    return wide, tall, bytes(out)


def glow(piece):
    wide, tall = (v * TEXELS for v in piece["size"])
    out = bytearray()
    for i in range(wide * tall):
        r = math.hypot((i % wide + 0.5) / wide * 2 - 1,
                       (i // wide + 0.5) / tall * 2 - 1)
        out += bytes((255, 176, 52, round(140 * max(0.0, 1 - r) ** 2.4)))
    return wide, tall, bytes(out)


def brushed(piece):
    """Faint level scratches, light and dark, that join at every edge."""
    size, dice = piece["size"][0] * TEXELS, random.Random(7)
    rows = [[0.0] * size for _ in range(size)]
    for _ in range(2600):
        y, x, long = dice.randrange(size), dice.randrange(size), dice.randint(
            30, 200)
        level = dice.uniform(-1, 1) * 0.16
        for i in range(long):
            rows[y][(x + i) % size] += level * math.sin(math.pi * i / long)
    out = bytearray()
    for line_ in rows:
        for v in line_:
            out += bytes((*(3 * (255 if v > 0 else 0,)),
                          min(70, round(150 * abs(v)))))
    return size, size, bytes(out)


def flattened(image, slices, dome=False):
    """The stretching parts, each made its mean along the stretch."""
    width, height, data = image
    left, top, right, bottom = (v * TEXELS for v in slices)
    texels = [data[i:i + 4] for i in range(0, len(data), 4)]

    def mean(places):
        total = [0, 0, 0, 0]
        for i in places:
            r, g, b, a = texels[i]
            total[0] += r * a
            total[1] += g * a
            total[2] += b * a
            total[3] += a
        if total[3] == 0:
            return b"\0\0\0\0"
        return bytes([round(c / total[3]) for c in total[:3]]
                     + [round(total[3] / len(places))])

    columns = range(left, width - right) if left or right else ()
    rows = (range(top, height - bottom)
            if (top or bottom) and not dome else ())
    for y in range(height) if columns else ():
        if y in rows:
            continue
        value = mean([y * width + x for x in columns])
        for x in columns:
            texels[y * width + x] = value
    for x in range(width) if rows else ():
        if x in columns:
            continue
        value = mean([y * width + x for y in rows])
        for y in rows:
            texels[y * width + x] = value
    if columns and rows:
        value = mean([y * width + x for x in columns for y in rows])
        for y in rows:
            for x in columns:
                texels[y * width + x] = value
    return width, height, b"".join(texels)


def picture(piece, path):
    """As render() in render_hud.py, without its sky and sun."""
    (wide, tall), build = piece["size"], piece["build"]

    def load(spec, given):
        model = parts["Building"]({})
        build(model)
        return model.parts

    vehicle["load_car"], vehicle["dress"] = load, lambda *unused: None
    studio = vehicle["Studio"](piece["name"], None, 0)
    studio.scene.camera.location.y = 0.0
    side = max(wide, tall)
    image = hud["crop"](
        studio.frame((side, side), side * TEXELS, SAMPLES, path),
        (side - wide) * TEXELS // 2, (side - tall) * TEXELS // 2,
        wide * TEXELS, tall * TEXELS)
    if piece["kind"] == "opaque":
        return hud["flatten"](image)
    return hud["spread"](image)


def make(piece, path):
    if piece["kind"] == "soft":
        image = soft_shadow(piece)
    elif piece["kind"] == "brushed":
        return brushed(piece)
    elif piece["kind"] == "glow":
        return glow(piece)
    else:
        image = picture(piece, path)
        if "finish" in piece:
            image = piece["finish"](image)
    return flattened(image, piece["slices"], piece.get("dome", False))


# --- To dots.

BAYER = ((0, 8, 2, 10), (12, 4, 14, 6), (3, 11, 1, 9), (15, 7, 13, 5))
TEXEL = TEXELS / DOTS               # texels for a dot


def nearest(v):
    return math.floor(v + 0.5)


def axis(size, outset, low, high, smooth):
    """A side in dots: its length, outset and slices, and the texel that each
    of its dots reads. A middle that repeats is of 4 dots, as the dither."""
    if not low + high:
        length = nearest(size * DOTS)
        return length, 0, 0, 0, [size * TEXELS / 2 + (
            i + 0.5 - length / 2) * TEXEL for i in range(length)]
    out = math.ceil(outset * DOTS)
    low, high = (out + nearest((v - outset) * DOTS) for v in (low, high))
    middle = (max(4, nearest((size - 2 * outset) * DOTS) + 2 * out - low - high)
              if smooth else 4)
    length, start = low + middle + high, outset * TEXELS
    places = [start + (i + 0.5 - out) * TEXEL for i in range(low)]
    end = [size * TEXELS - start - (i + 0.5 - out) * TEXEL
           for i in range(high)][::-1]
    a, b = places[-1], end[0]
    places += [a + (b - a) * (i + 1) / (middle + 1) for i in range(middle)]
    return length, out, low, high, places + end


def read(image, x, y):
    width, height, data = image
    x, y = math.floor(x), math.floor(y)
    if not (0 <= x < width and 0 <= y < height):
        return (0, 0, 0, 0)
    i = 4 * (y * width + x)
    return tuple(data[i:i + 4])


def mean_of(texels):
    weight = sum(t[3] for t in texels)
    if not weight:
        return (0, 0, 0, 0)
    return (*(sum(t[k] * t[3] for t in texels) / weight for k in range(3)),
            weight / len(texels))


def in_16_bits(colour, x, y):
    out = []
    for v, top in zip(colour, (31, 63, 31)):
        level = min(top, math.floor(v / 255 * top
                                    + (BAYER[y % 4][x % 4] + 0.5) / 16))
        out.append(nearest(level * 255 / top))
    return out


def dotted(piece, image):
    """The piece in dots, and its line of the table."""
    (w, h), (ex, ey), (l, t, r, b) = (piece[k] for k in (
        "size", "outset", "slices"))
    smooth, soft = piece.get("dome", False), piece["kind"] in (
        "soft", "glow", "brushed")
    wide, ox, left, right, xs = axis(w, ex, l, r, False)
    tall, oy, top, bottom, ys = axis(h, ey, t, b, smooth)
    frames, far = piece["turned"]
    cells = []
    if frames == 1:
        # What is faint all over keeps its shades of transparency.
        spots = [(i + 0.5) / 4 - 0.5 for i in range(4)] if soft else (0,)
        cells.append([[mean_of([read(image, x + i * TEXEL, y + j * TEXEL)
                                for i in spots for j in spots])
                       for x in xs] for y in ys])
    else:
        # Room for it at any angle; it is where it should be to a part of a
        # dot, as the game puts the cell's middle on a whole one.
        wide = tall = 2 * math.ceil(math.hypot(w, h) * DOTS / 2) + 1
        for frame in range(frames):
            a = math.radians(-135 + 270 * frame / (frames - 1))
            s, c = math.sin(a), math.cos(a)
            dx, dy = far * DOTS * s, -far * DOTS * c
            dx, dy = dx - nearest(dx), dy - nearest(dy)
            cells.append([[mean_of([read(
                image, w * TEXELS / 2 + (c * x + s * y) * TEXEL,
                h * TEXELS / 2 + (c * y - s * x) * TEXEL)
                for x in (i - wide // 2 - dx + u / 4 for u in (-1.5, -0.5, 0.5,
                                                              1.5))
                for y in (j - tall // 2 - dy + u / 4 for u in (-1.5, -0.5, 0.5,
                                                              1.5))])
                for i in range(wide)] for j in range(tall)])
    out = bytearray()
    for y in range(tall):
        for cell in cells:
            for x in range(wide):
                *colour, a = cell[y][x]
                a = nearest(a) if soft else 255 * (a > 127)
                out += bytes((*in_16_bits(colour, x, y), a) if a
                             else (0, 0, 0, 0))
    middle = "rows" if smooth else "repeat" if l + t + r + b else "-"
    line = (piece["name"], wide, tall, ox, oy, left, top, right, bottom,
            middle, frames)
    return (wide * frames, tall, bytes(out)), " ".join(map(str, line))


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    folder = os.path.join(HERE, "..", "assets", "ui")
    names = [p["name"] for p in PIECES]
    while args:
        word = args.pop(0)
        if word == "--out":
            folder = args.pop(0)
        elif word == "--only":
            names, args = args, []
        else:
            sys.exit("unknown argument: " + word)
    folder, table = os.path.abspath(folder), {p["name"]: p for p in PIECES}
    unknown = [name for name in names if name not in table]
    if unknown:
        sys.exit("no such piece: " + " ".join(unknown))
    os.makedirs(folder, exist_ok=True)
    lines = {}
    with tempfile.TemporaryDirectory() as temp:
        for name in names:
            image, lines[name] = dotted(table[name], make(
                table[name], os.path.join(temp, "cell.png")))
            vehicle["write_png"](os.path.join(folder, name + ".png"), image)
            print("wrote", name, flush=True)
    if len(names) == len(PIECES):       # the table is of all of them
        with open(os.path.join(folder, "pieces.txt"), "w") as file:
            file.write("\n".join(lines.values()) + "\n")


main()
