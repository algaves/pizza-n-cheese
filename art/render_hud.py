"""Renders the on-screen instrument (DESIGN.md "Instrument").

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_hud.py -- [--out DIR] [--samples N] [--only NAME ...]

DIR is assets/hud/ by default. It writes, for the instrument with the map:
    frame.png     all that stands still, with the map's window open
    pointer.png   the speed's red blade
    north.png     the badge that shows where north is
    player.png    the van's place and heading on the map
for the one with the tachometer, which the game shows:
    dial_frame.png    all that stands still
    dial_pointer.png  the speed's blade, longer
    dial_tach.png     the tachometer's needle
for the signs beside it, one for each power-up that lasts:
    sign_sail.png       the van sails: the sign lit, its bulbs out
    sign_sail_off.png   the same, dark
    sign_cook.png       the pizzas cook: the same
    sign_cook_off.png
    sign_bulb.png       a lit bulb, for any sign
for the player's health, which the game does not show yet:
    player_health.png    its plate, with a heart and an empty window
    player_health_sound.png, player_health_worn.png, player_health_low.png
                         what fills the window
and for both instruments:
    mph.png       the speed's scale in miles, to lay over either frame's
    needle.png    the needle of both small dials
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
from mathutils import Matrix, Vector, noise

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
    # The signs, lit from inside and not.
    "aqua": ((0.01, 0.36, 0.40), 0.0, 0.25, 0.7, 0.35),
    "aqua_off": ((0.006, 0.12, 0.14), 0.0, 0.25, 0.7, 0.0),
    "ivory": ((0.95, 0.86, 0.66), 0.0, 0.3, 0.5, 0.12),
    "ivory_off": ((0.42, 0.38, 0.30), 0.0, 0.3, 0.5, 0.0),
    # The cooking one's: the last three take their colours from their points.
    "coals": ((0.20, 0.018, 0.004), 0.0, 0.3, 0.7, 0.35),
    "coals_off": ((0.055, 0.010, 0.005), 0.0, 0.3, 0.7, 0.0),
    "crisp": ((0.26, 0.010, 0.005), 0.0, 0.35, 0.5, 0.0),
    "salami": ((0.62, 0.030, 0.014), 0.0, 0.42, 0.3, 0.0),
    "basil": ((0.035, 0.24, 0.020), 0.0, 0.5, 0.15, 0.0),
    "crisp_off": ((0.12, 0.006, 0.004), 0.0, 0.3, 0.7, 0.0),
    "salami_off": ((0.24, 0.016, 0.009), 0.0, 0.25, 0.8, 0.0),
    "basil_off": ((0.018, 0.095, 0.012), 0.0, 0.35, 0.5, 0.0),
    "baked": ((0.8, 0.5, 0.1), 0.0, 0.3, 0.5, 0.16),
    "baked_off": ((0.8, 0.5, 0.1), 0.0, 0.28, 0.7, 0.0),
    "flame": ((1.0, 0.4, 0.05), 0.0, 0.3, 0.6, 0.45),
    "flame_off": ((1.0, 0.4, 0.05), 0.0, 0.3, 0.6, 0.0),
    "bulb": ((1.0, 0.72, 0.22), 0.0, 0.15, 0.6, 1.1),
    "bulb_off": ((0.16, 0.10, 0.045), 0.0, 0.08, 1.0, 0.0),
})
parts["CLEAN"] = tuple(MATERIALS)

# --- The layout, in px of the 640 x 480 screen: x right and, unlike on the
# screen, y up. Angles are clockwise from straight up, in degrees.

TEXELS = 4                          # per px
WINDOW, LIP = 52.0, 55.0            # the map's radius, and its brass lip's
FACE, RIM = 76.0, 84.0              # the speed dial's edge, and the bezel's
SWEEP = 110.0                       # the top speed's angle; 0 is at -SWEEP
# A unit's word and its height, top speed, steps of long and short marks and
# of figures, and where the red begins.
KMH, MPH = (("km/h", 7.4, 200, 20, 10, 40, 160),
            ("mph", 8.8, 120, 10, 5, 20, 100))
SMALL = (53.0, -53.0)               # the engine's dial; the fuel's mirrors it
SMALL_FACE, SMALL_SWEEP = 7.4, 100.0    # its height, and its scale
POD = (0.0, -70.5)                  # the van's middle
VAN = (14, 26)                      # its cell
COUNTER = (21.5, -64.0)             # the delivery's window
FRAME = (-84, -86, 84, 84)          # what frame.png covers
POINTER_AT = 73.0                   # its middle's distance from the centre
# The one with the tachometer.
LONG_POINTER_AT, TACH_AT = 69.0, 18.0
GLARE = 0.16
TOP_RPM, RED_RPM, TACH_SWEEP = 6000, 5000, 120.0
# The player's health: its plate, its window's middle and what fills it, and
# its heart's middle and width.
HEALTH_PLATE = (104, 26)
HEALTH, HEART = ((8.5, 0.0), (70, 13)), ((-38.8, 0.0), 15.5)
# A sign.
SIGN = (64, 80)
DISC, DISC_RIM = (0.0, 8.0), 31.5   # its middle, and its radius
BULBS, BULB_AT, BULB_TURN = 12, 25.2, 23.5  # how far out, and degrees apart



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

def speed_dial(b, unit=KMH):
    word, tall, top, long_step, step, figures, red = unit
    ring(b, "satin", [(LIP - 1, -4), (LIP - 1, 0), (FACE + 1, 0),
                      (FACE + 1, -4)])
    for speed in range(0, top + 1, step):
        a = -SWEEP + 2 * SWEEP * speed / top
        long = speed % long_step == 0
        x, y = polar(a, 72.4 if long else 73.5)
        b.prism("hud", "tomato" if speed > red else "ink",
                rounded(2.0 if long else 1.2, 5.0 if long else 2.8, 0.3, 2), 0,
                0.25, move(x, y, 0, -a))
    for speed in range(0, top + 1, figures):
        a = -SWEEP + 2 * SWEEP * speed / top
        if abs(a) > 1:                  # the word is there
            text(b, "ink", str(speed), polar(a, 62.2), 8.6,
                 (5.6, 10.4, 14.6)[len(str(speed)) - 1], 0)
    text(b, "tomato", word, (0, 62.4), tall, 20, 0)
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
    b.frame("hud", "chrome", rounded(23.2, 13.2, 2.4, at=COUNTER),
            rounded(20.6, 10.6, 0.8, at=COUNTER), 0, 3.6, 0.6)
    b.box("hud", "void", *COUNTER, 0, 21.4, 11.4, 1.9, 0.0)


def frame(b):
    speed_dial(b)
    lower_plate(b)
    windows(b)
    fuel_dial(b)
    engine_dial(b)


def quarters(b, at):
    length, height = HEALTH[1]
    for quarter in (-1, 0, 1):
        b.box("hud", "brass", at[0] + quarter * length / 4, at[1], 1.2, 0.9,
              height, 0.8, 0.3)


def filling(b, name):
    """What fills the health's window: coloured glass, as the van's lights,
    with a brass band at each quarter, so that a share can be read."""
    length, height = HEALTH[1]
    b.prism("hud", name, [
        (-length, -height / 2), (length, -height / 2), (length, height / 2),
        (-length, height / 2)], -2, 1.6, bevel=1.5)
    quarters(b, (0.0, 0.0))


def heart(b, at, width):
    points = []
    for i in range(48):
        t = 2 * math.pi * i / 48
        points.append((at[0] + width / 32 * 16 * math.sin(t) ** 3,
                       at[1] + width / 32 * (
                           13 * math.cos(t) - 5 * math.cos(2 * t)
                           - 2 * math.cos(3 * t) - math.cos(4 * t) + 2)))
    b.prism("hud", "blade", points, 0, 1.6, bevel=0.6)


def tachometer(b):
    ring(b, "satin", [(0.05, -4), (0.05, 0), (LIP - 1, 0), (LIP - 1, -4)])
    turn = 2 * TACH_SWEEP / TOP_RPM

    b.prism("hud", "blade", sector(RED_RPM * turn - TACH_SWEEP,
                                   TACH_SWEEP + 1, 46.2, 50.0), 0, 0.15)
    for rpm in range(0, TOP_RPM + 1, 250):
        a = rpm * turn - TACH_SWEEP
        wide, long = ((2.0, 6.0) if rpm % 1000 == 0 else
                      (1.3, 4.0) if rpm % 500 == 0 else (0.8, 2.6))
        b.prism("hud", "ink", rounded(wide, long, 0.2, 2), 0, 0.25,
                move(*polar(a, 50.0 - long / 2), 0, -a))
        if rpm % 1000 == 0:
            text(b, "ink", str(rpm // 1000), polar(a, 37.0), 9.4, 7.0, 0)
    text(b, "tomato", "RPM", (0, -20.0), 9.0, 27, 0)
    text(b, "ink", "x1000", (0, -29.6), 6.0, 21, 0)


def dial_frame(b, unit=KMH):
    speed_dial(b, unit)
    tachometer(b)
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


def long_pointer(b):
    """The same across the whole ring; its middle is at LONG_POINTER_AT."""
    blade(b, [(-0.5, -12.8), (0.5, -12.8), (3.4, 7.4), (3.4, 8.6), (-3.4, 8.6),
              (-3.4, 7.4)], 2.4)
    b.prism("hud", "chrome", rounded(9.2, 4.2, 1.8, at=(0, 10.2)), 0, 3.6,
            bevel=1.2)


def tach_needle(b):
    """Its middle is TACH_AT from the centre, which its hub is on."""
    blade(b, [(-1.9, -TACH_AT - 8.4), (1.9, -TACH_AT - 8.4),
              (0.9, 44.6 - TACH_AT), (-0.9, 44.6 - TACH_AT)], 2.0)
    b.lathe("hud", "ink", [(4.8, 0), (4.8, 2.8), (3.9, 3.8), (0.05, 4.2)],
            move(0, -TACH_AT, 0), 48)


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


# --- The signs.

def bulb(b, name, at):
    b.lathe("hud", name, [(3.1, 2.2), (3.0, 3.4), (2.4, 4.6), (1.3, 5.3),
                          (0.05, 5.5)], move(*at, 0), 40)


def helm(b, name, at):
    """A ship's wheel."""
    ring(b, name, bead(7.4, 10.4, 1, 3.4), at, 96)
    b.lathe("hud", name, [(3.6, 1), (3.6, 3.0), (2.8, 3.8), (0.05, 3.9)],
            move(*at, 0), 48)
    b.lathe("hud", "brass", [(1.7, 3.6), (1.6, 4.4), (0.05, 4.7)],
            move(*at, 0), 32)
    for i in range(8):
        a = 45 * i
        for middle, long, wide in ((6.5, 7.0, 1.8), (12.4, 5.0, 2.5)):
            b.prism("hud", name, rounded(wide, long, 0.8, 4), 1, 3.0,
                    move(*polar(a, middle, at), 0, -a), bevel=0.4)


def mix(a, b, t):
    t = min(max(t, 0.0), 1.0)
    return tuple(p + (q - p) * t for p, q in zip(a, b))


def stain(ob, colours):
    """Gives a part of its own the colours of its points, its light too."""
    layer = ob.data.color_attributes.new("own", "FLOAT_COLOR", "POINT")
    for entry, colour in zip(layer.data, colours):
        entry.color = (*colour, 1.0)
    tree = ob.data.materials[0].node_tree
    if not any(n.type == "VERTEX_COLOR" for n in tree.nodes):
        source = tree.nodes.new("ShaderNodeVertexColor")
        source.layer_name = "own"
        shader = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
        for socket in ("Base Color", "Emission Color"):
            tree.links.new(source.outputs["Color"], shader.inputs[socket])


# A slice: its radius, the cheese's, and half its angle in degrees.
SLICE, HEART, HALF = 22.6, 18.6, 31.0
SALAMI = ((15.0, -17.0, 2.7), (13.6, 15.5, 2.55), (8.0, -3.0, 2.3))
BASIL = ((15.9, 0.5, 35.0), (10.4, -17.5, 70.0))     # radius, angle, turn


def baked(radius, x, y):
    """The height and the colour of a slice, px from its point."""
    def grain(size, seed):
        return noise.noise(Vector((x / size, y / size, seed)))

    edge = (radius - HEART) / (SLICE - HEART)
    if edge > 0:                        # the crust, blistered and browned
        round_back = math.sqrt(max(0.0, 1.0 - (2 * edge - 0.95) ** 2 / 1.12))
        blister = grain(3.4, 3.0) + 0.5 * grain(1.5, 5.0)
        colour = mix((0.82, 0.42, 0.12), (0.50, 0.17, 0.035),
                     0.3 + 0.8 * grain(4.5, 8.0) + 0.45 * edge)
        return (1.9 + 3.3 * round_back + 0.75 * blister,
                mix(colour, (0.12, 0.032, 0.010), 4.0 * (blister - 0.22)))
    # Sauce at the crust, then cheese that has run, browned here and there.
    melted = grain(4.0, 1.0) + 0.4 * grain(1.8, 2.0)
    colour = mix((1.0, 0.80, 0.26), (1.0, 0.60, 0.06), 0.35 + 1.3 * melted)
    colour = mix(colour, (0.55, 0.15, 0.015), 4.0 * (grain(2.8, 11.0) - 0.28))
    bare = (radius - HEART + 1.3 + 2.0 * melted) / 0.8
    return (2.5 + 0.9 * melted - 0.7 * min(max(bare, 0.0), 1.0),
            mix(colour, (0.50, 0.028, 0.008), bare))


def pizza_slice(b, place, dark):
    """Its point down at the place, its crust up."""
    points, colours, across, along = [], [], 80, 120
    for i in range(along + 1):
        radius = max(0.05, SLICE * i / along)
        for j in range(-2, across + 3):
            # The two outermost on each side are its cut flank.
            t = 2 * min(max(j / across, 0.0), 1.0) - 1
            half = HALF + 40.0 / (radius + 6) * noise.noise(
                Vector((radius / 2.6, 9.0 if t < 0 else 4.0, 0.0)))
            a = math.radians(half * t)
            x, y = radius * math.sin(a), radius * math.cos(a)
            height, colour = baked(radius, x, y)
            # Cheese bends over the cuts, and the crust's end is round.
            reach = (1 - abs(t)) * math.radians(half) * radius
            soft = 2.0 if radius > HEART else 0.9
            height -= (0.5 * height * (1 - min(reach / soft, 1.0)) ** 2)
            if j in (-2, across + 2) or i == along:
                height, colour = 0.0, (0.30, 0.09, 0.02)
            elif j in (-1, across + 1):
                height, colour = 0.42 * height, (0.42, 0.15, 0.035)
            points.append((x, y, height))
            colours.append(tuple((0.4 if dark else 1.0) * c for c in colour))
    stain(b.add("hud", "baked" + dark, points, parts["bands"](
        along + 1, across + 5, False), place, 50.0), colours)

    def on(radius, angle, lift, *turned):
        a = math.radians(angle)
        x, y = radius * math.sin(a), radius * math.cos(a)
        return place @ move(x, y, baked(radius, x, y)[0] + lift, *turned)

    for radius, angle, size in SALAMI:
        # A cup, its rim crisp and dark, with its fat shining in it.
        at = on(radius, angle, 0.1, 9 * angle, 5)
        b.lathe("hud", "crisp" + dark, [
            (size * 0.93, -1.2), (size, 0.5), (size * 0.98, 1.0),
            (size * 0.90, 1.12), (size * 0.82, 0.9), (size * 0.78, 0.5)],
            at, 56, False)
        b.lathe("hud", "salami" + dark, [
            (size * 0.84, 0.75), (size * 0.6, 0.45), (0.05, 0.35)], at, 56,
            False)
    for radius, angle, turn in BASIL:
        leaf(b, "basil" + dark, on(radius, angle, 0.5, turn))


def leaf(b, name, place, long=2.5, wide=1.25):
    """A basil leaf, folded along its middle."""
    points = []
    for i in range(17):
        t = i / 16
        half = wide * max(0.0, math.sin(math.pi * t ** 0.8)) ** 0.8 + 0.02
        points += [(long * (2 * t - 1), side * half, 0.2 + 0.5 * abs(side)
                    + 0.7 * math.sin(math.pi * t))
                   for side in (-1.0, -0.5, 0.0, 0.5, 1.0)]
    b.add("hud", name, points, parts["bands"](17, 5, False), place, 25.0)


# The fire's outline, clockwise from its foot; the licks' tips are where one
# curve ends and the next begins.
FIRE = (
    ((-14.6, 9.8), (-12.9, 5.0), (-15.0, -1.0), (-14.4, -7.6), (-10.4, -13.2),
     (-3.6, -16.4), (3.6, -16.4), (10.4, -13.2), (14.6, -7.6), (15.0, -1.6),
     (13.6, 3.6), (15.4, 8.6)),
    ((15.4, 8.6), (12.2, 7.8), (10.0, 5.2), (8.7, 7.8), (9.6, 11.4),
     (7.8, 15.8)),
    ((7.8, 15.8), (6.6, 12.6), (3.9, 10.8), (2.8, 13.0), (2.9, 15.6),
     (0.4, 18.2)),
    ((0.4, 18.2), (0.3, 15.2), (-2.4, 13.0), (-3.6, 10.6), (-5.4, 12.4),
     (-8.6, 15.6)),
    ((-8.6, 15.6), (-7.9, 12.0), (-9.4, 9.0), (-9.4, 6.0), (-11.4, 8.0),
     (-14.6, 9.8)))
# Its layers, from the back: width, height, whether mirrored, how deep, how
# thick, and the colours of its foot and of its tips.
LAYERS = (
    (1.0, 1.0, 1, 0.6, 2.4, (1.0, 0.16, 0.004), (0.60, 0.010, 0.002)),
    (0.85, 0.83, -1, 1.6, 2.4, (1.0, 0.26, 0.008), (1.0, 0.09, 0.003)),
    (0.68, 0.62, 1, 2.6, 2.2, (1.0, 0.44, 0.020), (1.0, 0.22, 0.006)),
)


def curve(points, steps=10):
    """A Catmull-Rom curve from the first point up to the last."""
    points = [Vector(p) for p in points]
    last, path = len(points) - 1, []
    for i in range(last):
        a, b, c, d = (points[max(0, min(last, i + k))] for k in (-1, 0, 1, 2))
        for t in (j / steps for j in range(steps)):
            path.append(0.5 * (2 * b + (c - a) * t
                               + (2 * a - 5 * b + 4 * c - d) * t * t
                               + (3 * b - a - 3 * c + d) * t ** 3))
    return path


def nearest(p, ring):
    """The ring's nearest point, and whether p is inside it."""
    best, found, inside = 1e9, None, False
    for i, a in enumerate(ring):
        b = ring[i - 1]
        way = b - a
        t = min(max((p - a).dot(way) / max(way.length_squared, 1e-9), 0), 1)
        q = a + t * way
        if (p - q).length_squared < best:
            best, found = (p - q).length_squared, q
        if (a.y > p.y) != (b.y > p.y) and (
                p.x < a.x + (p.y - a.y) / (b.y - a.y) * way.x):
            inside = not inside
    return found, inside


def fire(b, place, dark, layer, cell=0.3):
    """One layer of flames, swollen: round at its edge and flat within."""
    wide, tall, way, deep, thick, foot, tip = layer
    low = -16.6
    ring = [Vector((p.x * wide * way, low + (p.y - low) * tall))
            for piece in FIRE for p in curve(piece)]
    seen, points, colours, faces = {}, [], [], []
    left, columns = -16.5, 110
    rows = round((18.6 - low) * tall / cell) + 3
    for row in range(rows):
        for column in range(columns):
            p = Vector((left + column * cell, low - cell + row * cell))
            q, inside = nearest(p, ring)
            away = (p - q).length
            if not inside:
                if away > 1.45 * cell:
                    continue
                p, away = q, 0.0        # its rim lies on the outline
            seen[row, column] = len(points)
            swell = 1.0 - min(away / 2.6, 1.0)
            points.append((p.x, p.y, thick * math.sqrt(1 - swell ** 2)))
            t = (p.y - low) / (tall * 34)
            colour = mix(foot, tip, 1.5 * t - 0.12 + 0.35 * swell)
            colours.append(tuple((0.28 if dark else 1.0) * c for c in colour))
    for row, column in seen:
        corners = [seen.get((row + y, column + x))
                   for x, y in ((0, 0), (1, 0), (1, 1), (0, 1))]
        if None not in corners:
            faces.append(corners)
    stain(b.add("hud", "flame" + dark, points, faces,
                place @ move(0, 0, deep), 80.0), colours)


def hot_slice(b, name, at):
    """A slice of pizza before the fire."""
    dark = "_off" if name.endswith("_off") else ""
    for layer in LAYERS:
        fire(b, move(*at, 0.6), dark, layer)
    pizza_slice(b, move(at[0] + 0.7, at[1] - 13.8, 5.0, 4.0), dark)


def sign(b, colour, symbol, word, dark):
    """A roadside sign of the fifties: a disc with a symbol and bulbs round
    it, which go out one by one, and a plate with a word, on a chrome post."""
    x, y = DISC
    b.tube("hud", "chrome", [Vector((0, -12, -3)), Vector((0, -44, -3))], 3.6,
           32)
    ring(b, "chrome", bead(DISC_RIM - 3, DISC_RIM, -3, 4.4), DISC)
    ring(b, "tomato", [(20, -3), (20, 1), (DISC_RIM - 2, 1),
                       (DISC_RIM - 2, -3)], DISC)
    ring(b, "brass", bead(18.4, 20.8, -3, 3.2), DISC)
    b.lathe("hud", colour + dark, [(19, -3), (19, 0.8), (0.05, 0.8)],
            move(x, y, 0), 96)
    symbol(b, "ivory" + dark, DISC)
    for i in range(BULBS):
        at = polar(BULB_TURN * (i - (BULBS - 1) / 2), BULB_AT, DISC)
        ring(b, "brass", bead(2.9, 3.9, 0, 2.6, 6), at, 40)
        bulb(b, "bulb_off", at)
    at = (0, -22.6)
    b.frame("hud", "chrome", rounded(60, 17, 5.5, at=at),
            rounded(56.6, 13.6, 3.8, at=at), -2, 7.2, 0.8)
    b.prism("hud", "ivory" + dark, rounded(57.4, 14.4, 4.2, at=at), 0, 5.4)
    text(b, "tomato", word, at, 11.0, 46, 5.4)


# --- The player's health.

def health(b):
    (x, y), (width, height) = HEALTH
    wide, tall = HEALTH_PLATE
    b.frame("hud", "chrome", rounded(wide - 0.4, tall - 0.4, 8.0),
            rounded(wide - 5, tall - 5, 5.8), -3, 5.0, 1.2)
    b.prism("hud", "enamel", rounded(wide - 4, tall - 4, 6.2), -3, 0)
    b.frame("hud", "chrome", rounded(width + 5.6, height + 5.6, 3.4,
                                     at=(x, y)),
            rounded(width + 0.8, height + 0.8, 0.8, at=(x, y)), 0, 4.0, 1.0)
    b.box("hud", "void", x, y, 0, width + 1.6, height + 1.6, 1.4, 0.0)
    quarters(b, (x, y))
    heart(b, *HEART)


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


def bump(value, low, high):
    t = min(max((value - low) / (high - low), 0.0), 1.0)
    return t * t * (3 - 2 * t)


def find_glare(x, y):
    """0 to 1: a crescent along the window's upper left edge."""
    r = math.hypot(x, y)
    return (bump((y - x) / (math.sqrt(2) * max(r, 1.0)), 0.35, 0.95)
            * bump(math.hypot(x - 5.0, y + 5.0), 50.0, 50.8)
            * (1 - bump(r, 48.6, 49.4)))


def glazed(image):
    """The frame, with its lip's shadow on the map and the glass's glare."""
    width, height, data = image
    out = bytearray(data)
    cx, cy = -FRAME[0] * TEXELS, FRAME[3] * TEXELS

    for i in range(width * height):
        x = (i % width + 0.5 - cx) / TEXELS
        y = (cy - i // width - 0.5) / TEXELS
        r = math.hypot(x, y)
        if r > WINDOW + 0.5:
            continue
        north_west = (y - x) / (math.sqrt(2) * max(r, 1.0))
        shade = 0.55 * bump(r, WINDOW - 3 - 2.5 * (north_west + 1), WINDOW)
        glare = 0.42 * find_glare(x, y)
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


def glared(image):
    """The other frame, with the glass's glare over the tachometer."""
    width, height, data = image
    out = bytearray(data)
    cx, cy = -FRAME[0] * TEXELS, FRAME[3] * TEXELS
    for i in range(width * height):
        x = (i % width + 0.5 - cx) / TEXELS
        y = (cy - i // width - 0.5) / TEXELS
        if math.hypot(x, y) < WINDOW:
            glare = GLARE * find_glare(x, y)
            for k in range(3):
                out[4 * i + k] += round((255 - out[4 * i + k]) * glare)
    return width, height, bytes(out)


def scale_only(image):
    """All but the speed's scale left out: both frames have the same round
    it."""
    width, height, data = image
    out = bytearray(data)
    for i in range(width * height):
        x = (i % width + 0.5) / TEXELS + FRAME[0]
        y = FRAME[3] - (i // width + 0.5) / TEXELS
        r = math.hypot(x, y)
        clear = (bump(r, LIP + 0.2, LIP + 0.9)
                 * (1 - bump(r, FACE - 1.1, FACE - 0.6))
                 * (1 - bump(abs(math.degrees(math.atan2(x, y))), 116, 118))
                 * bump(math.hypot(abs(x) - SMALL[0], y - SMALL[1]), 22, 24))
        out[4 * i + 3] = round(out[4 * i + 3] * clear)
    return width, height, bytes(out)


# Name: its builder, its size in px, and whether it is opaque, turns, or
# neither.
FINISH = {"frame": glazed, "dial_frame": glared, "mph": scale_only}
PICTURES = {
    "frame": (frame, (FRAME[2] - FRAME[0], FRAME[3] - FRAME[1]), "still"),
    "pointer": (pointer, (10, 18), "turns"),
    "needle": (needle, (8, 30), "turns"),
    "north": (north, (14, 14), "still"),
    "player": (player, (14, 18), "turns"),
    "zones": (zones, (3 * VAN[0], VAN[1]), "opaque"),
    "digits": (digits, (len(DRUMS) * DRUM[0] + 2, DRUM[1]), "opaque"),
    "shutter": (shutter, (20, 10), "opaque"),
    "dial_frame": (dial_frame, (FRAME[2] - FRAME[0], FRAME[3] - FRAME[1]),
                   "still"),
    "dial_pointer": (long_pointer, (10, 28), "turns"),
    "dial_tach": (tach_needle, (10, 54), "turns"),
    "player_health_sound": (lambda b: filling(b, "go"), HEALTH[1],
                            "opaque"),
    "player_health_worn": (lambda b: filling(b, "worn"), HEALTH[1],
                           "opaque"),
    "player_health_low": (lambda b: filling(b, "stop"), HEALTH[1],
                          "opaque"),
    "mph": (lambda b: dial_frame(b, MPH),
            (FRAME[2] - FRAME[0], FRAME[3] - FRAME[1]), "still"),
    "player_health": (health, HEALTH_PLATE, "still"),
    "sign_sail": (lambda b: sign(b, "aqua", helm, "SAIL", ""), SIGN, "still"),
    "sign_sail_off": (lambda b: sign(b, "aqua", helm, "SAIL", "_off"), SIGN,
                      "still"),
    "sign_cook": (lambda b: sign(b, "coals", hot_slice, "COOK", ""), SIGN,
                  "still"),
    "sign_cook_off": (lambda b: sign(b, "coals", hot_slice, "COOK", "_off"),
                      SIGN, "still"),
    "sign_bulb": (lambda b: bulb(b, "bulb", (0.0, 0.0)), (8, 8), "still"),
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
        (FRAME[1] + FRAME[3]) / 2 / METRE if name in FINISH else 0.0)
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
    return spread(FINISH[name](image) if name in FINISH else image)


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
