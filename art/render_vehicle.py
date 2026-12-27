"""Renders a vehicle of the fleet, modelled in art/vehicles/<name>.sculta and
exported from Sculta to <name>.obj beside it.

    blender -b --factory-startup -P art/render_vehicle.py -- <name>
        [--states intact,dented,wrecked] [--shadow 1] [--frames 0,16]
        [--width 1024] [--samples 160] [--preview DIR]
        [--lights assets/sprites]

Every vehicle faces +x. Frame i is the world heading i * 5.625 degrees,
clockwise on screen from east, so only the sun and the sky turn, counter
clockwise by that angle. An atlas is 8 x 8 cells by rows, straight alpha.

With all 64 frames, art/atlas/ gets <name>_<state>.png (rendered with black
paint), <name>_<state>_paint.png (what the paint's colour adds, in linear
light) and <name>_shadow.png. The colour of a pixel is, in linear light,
base + colour * paint; see tint(). With --preview only tinted frames are
written, to DIR.

Damage is warped into the model here, by zones: front and rear are beyond
the vehicle's cut (cut_of), left and right are the middle, split at y = 0. It
dies out at those cuts, so a game may take each zone from another state's
atlas. The damaged ones are shown at half size, where 64 samples are enough.

With --lights only <name>_lights_a.png and _b.png are written, to the directory
given: the lamps named in the vehicle's "lights" as if lit, those on its left in
a and on its right in b, each with a glow, and nothing else. They are drawn over
the body, in the same cells.

Of an ornament on the roof, only pieces that lie in one zone are taken away.

Needs Blender 4.3 or newer (Cycles), SIGN_FONT for the delivery fleet and
ROOF_FONT for the ambulance, the police car and the fire engine. No numpy.
"""

import array
import math
import os
import random
import struct
import sys
import tempfile
import zlib

import bmesh
import bpy
from mathutils.bvhtree import BVHTree
from mathutils import Matrix, Vector, noise

HERE = os.path.dirname(os.path.abspath(__file__))
FRAMES = 64
METRE = 9.0                         # world px
TEXELS = 16.0 / 3.0                 # per world px
SHADOW_TEXELS = 2.0
SHADOW_FLOOR = 40.0
SHADOW_STRENGTH = 0.62
GLOW, GLOW_REACH = 0.62, 4.0         # a lit lamp's: opacity, and radii
CUT = 0.338                         # of the half length: the middle zone
SUN_TILT = math.radians(40.0)       # from straight overhead
STATES = ("intact", "dented", "wrecked")

# name: collider (px), cell (px), the model's body (m), default paint (linear)
FLEET = {
    "sedan": {"collider": (40, 15), "cell": (48, 24), "model": (4.46, 1.69),
              "paint": (0.72, 0.006, 0.004), "shadow": (72, 48)},
    # Navy and white; its lamps are unlit (see --lights).
    "police": {"collider": (42, 16), "cell": (51, 25.5),
               "model": (42 / 9.0, 16 / 9.0), "paint": (0.008, 0.02, 0.1),
               "shadow": (90, 60), "worn": True, "boxy": True,
               "wear": (0.02, 0.5), "hood": (0.5, 0.86),
               "hooded": ("trim_lines", "chrome_cuffs"),
               "roof_sign": {"material": "signnavy", "text": "POLICE",
                             "at": (-1.08, 0.0), "height": 0.62,
                             "widest": 1.9, "stretch": 1.8, "bold": 0.018},
               "lights": (("beacon_offred", (1.0, 0.02, 0.012)),
                          ("beacon_offblue", (0.01, 0.12, 1.0)))},
    "fire_engine": {"collider": (62, 22), "cell": (72, 36),
                    "model": (62 / 9.0, 22 / 9.0),
                    "paint": (0.75, 0.01, 0.006),
                    "shadow": (120, 80), "worn": True, "boxy": True,
                    "wear": (0.02, 0.6), "hood": (0.635, 0.9),
                    "hooded": ("trim_lines", "gold_bell", "chrome_bell"),
                    "bends": ("chrome_rails", "steel"),
                    "roof_sign": {"material": "signmatte", "text": "FIRE",
                                  "at": (0.86, 0.0), "height": 0.7,
                                  "widest": 1.5, "stretch": 1.8, "bold": 0.012,
                                  "across": True},
                    "lights": (("beacon_offdome", (1.0, 0.02, 0.012)),)},
    "pickup": {"collider": (48, 17), "cell": (57, 28.5),
               "model": (5.333, 1.889), "paint": (0.62, 0.33, 0.004),
               "shadow": (90, 60)},
    # An old ambulance: fixed colours only, so "paint" tints nothing.
    "ambulance": {"collider": (50, 19), "cell": (60, 30),
                  "model": (50 / 9.0, 19 / 9.0), "paint": (0.86, 0.17, 0.008),
                  "shadow": (99, 66), "worn": True, "boxy": True,
                  "hood": (0.755, 0.93),
                  "hooded": ("trim_lines", "plaster", "sack"),
                  "roof_sign": {"material": "signmatte", "text": "AMBULANCE",
                                "at": (-1.14, 0.0), "height": 0.8,
                                "widest": 2.86, "stretch": 1.85,
                                "bold": 0.014},
                  "lights": (("beacon_dome", (1.0, 0.02, 0.012)),
                             ("amber_domes", (1.0, 0.34, 0.01)))},
    # The pizza delivery fleet: old, chipped paint ("worn") and a roof ornament.
    # A sign also has its greatest width, and how much it may be stretched to
    # reach its height. "bites" are the holes a crash leaves in the ornament:
    # x, y, radius when dented and when wrecked. Keep each inside one zone.
    "delivery_a": {"collider": (41, 16), "cell": (51, 25.5),
                   "model": (41 / 9.0, 16 / 9.0),
                   "paint": (0.85, 0.014, 0.006), "shadow": (90, 60),
                   "worn": True, "hood": (0.73, 0.87),
                   "lettering": [("signred", "PIZZA", 0.62, 0.33, 1.14),
                                 ("signred", "'N' CHEESE", -1.72, 0.2, 1.1)],
                   "bites": [(-1.36, 0.2, 0.17, 0.36), (0.3, 0.38, 0.1, 0.17),
                             (-0.42, 0.74, 0.12, 0.3),
                             (-0.4, -0.74, 0.14, 0.34)]},
    "delivery_b": {"collider": (42, 16), "cell": (51, 25.5),
                   "model": (42 / 9.0, 16 / 9.0),
                   "paint": (0.015, 0.27, 0.07), "shadow": (90, 60),
                   "worn": True, "hood": (0.365, 0.85),
                   "lettering": [("signcream", "PIZZA", 0.94, 0.3, 0.92)],
                   "bites": [(-2.12, -0.12, 0.2, 0.42),
                             (-1.15, 0.38, 0.1, 0.2),
                             (-0.32, 0.86, 0.14, 0.34),
                             (-0.2, -0.68, 0.13, 0.32)]},
    "delivery_c": {"collider": (38, 16), "cell": (48, 24),
                   "model": (38 / 9.0, 16 / 9.0),
                   "paint": (0.008, 0.46, 0.48), "shadow": (90, 60),
                   "worn": True, "hood": (0.8, 0.92), "boxy": True,
                   "lettering": [("print", "PIZZA", -1.03, 0.44, 1.08, 1.8),
                                 ("print", "'N' CHEESE", -1.41, 0.24, 1.08,
                                  1.8)],
                   "bites": [(-0.02, 0.5, 0.12, 0.27),
                             (-0.28, -0.51, 0.12, 0.29)]},
    # No lettering: the roundel on its roof is its sign.
    "delivery_d": {"collider": (40, 15), "cell": (48, 24),
                   "model": (40 / 9.0, 15 / 9.0),
                   "paint": (0.72, 0.006, 0.004), "shadow": (90, 60),
                   "worn": True, "hood": (0.46, 0.86),
                   "hooded": ("trim_lines", "trim_vents", "chrome_vents",
                              "cream_stripes"),
                   "bends": ("chrome_pipes", "chrome_roundel"),
                   "bites": [(-0.56, 0.3, 0.12, 0.27),
                             (-0.02, -0.32, 0.1, 0.25)],
                   "loose": [(("cream_spoiler", "paint_tips"),
                              (-2.0, -0.46, 1.2),
                              ((0.08, 0.0, 0.0), 4.0),
                              ((0.12, 0.05, -0.06), 15.0))]},
    # Citizens' cars, for traffic. "wear": how much rarer the chips are than on
    # the delivery fleet, and how much dust there is. "tints": other colours.
    # "hooded": what a sprung hood takes along. "loose": pieces that a crash
    # shakes or knocks off, all inside one zone: their names, the point they
    # turn about, and for dented and for wrecked the way they go and the angle
    # in degrees, or None when they are gone.
    "hatchback": {"collider": (35, 15), "cell": (48, 24),
                  "model": (35 / 9.0, 15 / 9.0), "paint": (0.3, 0.62, 0.36),
                  "tints": {"ivory": (0.8, 0.77, 0.66),
                            "red": (0.42, 0.035, 0.03),
                            "blue": (0.18, 0.36, 0.6)},
                  "shadow": (90, 60), "worn": True, "boxy": True,
                  "wear": (0.045, 0.6),
                  "hood": (0.53, 0.8), "hooded": ("trim_lines",),
                  "bites": [(-0.3, 0.33, 0.1, 0.27),
                            (-0.12, -0.36, 0.09, 0.24)],
                  "loose": [(("paint_lip",), (-1.55, 0.0, 1.47),
                             ((0.06, 0.0, 0.0), 4.0),
                             ((0.02, 0.12, -0.1), 17.0))]},
    "familiar": {"collider": (41, 16), "cell": (51, 25.5),
                 "model": (41 / 9.0, 16 / 9.0), "paint": (0.03, 0.12, 0.36),
                 "tints": {"silver": (0.5, 0.52, 0.55),
                           "burgundy": (0.2, 0.012, 0.02),
                           "champagne": (0.55, 0.45, 0.28)},
                 "shadow": (90, 60), "worn": True, "boxy": True,
                 "wear": (0.07, 0.35),
                 "hood": (0.5, 0.79), "hooded": ("trim_lines", "chrome_crease")},
    "wagon": {"collider": (42, 16), "cell": (51, 25.5),
              "model": (42 / 9.0, 16 / 9.0), "paint": (0.86, 0.68, 0.36),
              "tints": {"green": (0.02, 0.1, 0.07),
                        "terracotta": (0.42, 0.11, 0.04),
                        "blue": (0.16, 0.28, 0.38)},
              "shadow": (90, 60), "worn": True, "boxy": True,
              "wear": (0.02, 1.0),
              "hood": (0.53, 0.78), "hooded": ("trim_lines",),
              "loose": [(("luggage", "trim_straps"), (-1.42, 0.06, 1.77),
                         ((-0.06, 0.1, 0.0), 13.0), None),
                        (("duffel", "trim_bagstraps"), (-1.0, -0.04, 1.78),
                         ((-0.06, 0.0, 0.0), -8.0),
                         ((-0.42, 0.14, -0.03), 52.0))]},
    "suv": {"collider": (43, 17), "cell": (51, 25.5),
            "model": (43 / 9.0, 17 / 9.0), "paint": (0.42, 0.1, 0.03),
            "tints": {"silver": (0.62, 0.63, 0.64),
                      "black": (0.02, 0.022, 0.026),
                      "olive": (0.11, 0.125, 0.045)},
            "shadow": (90, 60), "worn": True, "boxy": True,
            "wear": (0.04, 1.7),
            "hood": (0.5, 0.79),
            "hooded": ("trim_lines", "chrome_latches", "paint_scoop"),
            "loose": [(("trim_spare", "chrome_spare"), (-2.2, 0.12, 0.98),
                       ((0.09, -0.02, 0.0), 11.0), None)]},
    "minivan": {"collider": (44, 17), "cell": (51, 25.5),
                "model": (44 / 9.0, 17 / 9.0), "paint": (0.2, 0.09, 0.27),
                "tints": {"silver": (0.42, 0.45, 0.48),
                          "teal": (0.02, 0.15, 0.17),
                          "bronze": (0.5, 0.34, 0.14)},
                "shadow": (90, 60), "worn": True, "boxy": True,
                "wear": (0.05, 0.6),
                "hood": (0.74, 0.88), "hooded": ("trim_lines",),
                "bends": ("lamp",),
                "bites": [(-1.5, 0.2, 0.13, 0.34), (-0.3, 0.44, 0.1, 0.24)]},
}

# Signs are set in URW Bookman Demi Italic (AGPL-3 with a font exception; the
# package fonts-urw-base35). Only pictures of the letters are shipped.
SIGN_FONT = "/usr/share/fonts/opentype/urw-base35/URWBookman-DemiItalic.otf"
# The names of the ambulance, the police car and the fire engine are in Noto
# Serif Black Italic (OFL, package fonts-noto-core or fonts-noto-extra).
ROOF_FONT = "/usr/share/fonts/truetype/noto/NotoSerif-BlackItalic.ttf"

# A part's prefix, or its whole name: base colour (linear), metallic,
# roughness, clear coat, emission.
MATERIALS = {
    "trim": ((0.01, 0.01, 0.012), 0.0, 0.3, 0.0, 0.0),
    "chrome": ((0.75, 0.78, 0.82), 1.0, 0.1, 0.0, 0.0),
    "lamp": ((0.05, 0.06, 0.08), 0.8, 0.05, 1.0, 0.0),
    "lamp_lens": ((0.5, 0.58, 0.7), 0.9, 0.06, 1.0, 0.15),
    "lamp_drl": ((0.85, 0.93, 1.0), 0.0, 0.1, 1.0, 1.4),
    "tail": ((0.55, 0.004, 0.004), 0.0, 0.12, 1.0, 0.5),
    "amber": ((0.8, 0.25, 0.004), 0.0, 0.15, 1.0, 0.4),
    "cabin": ((0.05, 0.05, 0.052), 0.0, 0.5, 0.0, 0.08),
    "cabin_interior": ((0.022, 0.021, 0.021), 0.0, 0.8, 0.0, 0.08),
    "cabin_shelf": ((0.16, 0.16, 0.16), 0.0, 0.9, 0.0, 0.05),
    "cabin_dash": ((0.028, 0.028, 0.03), 0.0, 0.45, 0.0, 0.08),
    "cabin_console": ((0.035, 0.035, 0.038), 0.0, 0.3, 0.3, 0.08),
    "cabin_cluster": ((0.11, 0.11, 0.115), 0.0, 0.3, 0.5, 0.1),
    "cabin_wheel": ((0.075, 0.075, 0.08), 0.0, 0.25, 0.5, 0.12),
    "cabin_screen": ((0.008, 0.01, 0.014), 0.0, 0.05, 1.0, 0.0),
    "cabin_doors": ((0.07, 0.068, 0.066), 0.0, 0.6, 0.0, 0.1),
    "cabin_rests": ((0.025, 0.025, 0.027), 0.0, 0.5, 0.0, 0.05),
    "cabin_cushions": ((0.035, 0.034, 0.036), 0.0, 0.7, 0.0, 0.08),
    "cabin_stitches": ((0.3, 0.008, 0.008), 0.0, 0.5, 0.0, 0.1),
    # Fixed liveries and fittings: these are never tinted.
    "white": ((0.72, 0.73, 0.75), 0.15, 0.25, 1.0, 0.0),
    "black": ((0.012, 0.012, 0.015), 0.1, 0.3, 1.0, 0.0),
    "orange": ((0.85, 0.16, 0.004), 0.1, 0.25, 1.0, 0.05),
    "steel": ((0.3, 0.31, 0.33), 0.9, 0.35, 0.0, 0.0),
    "bed": ((0.02, 0.02, 0.022), 0.1, 0.6, 0.0, 0.0),
    "beacon_red": ((0.8, 0.004, 0.004), 0.0, 0.08, 1.0, 0.9),
    "beacon_blue": ((0.004, 0.06, 0.9), 0.0, 0.08, 1.0, 0.9),
    "trim_wheels": ((0.008, 0.008, 0.008), 0.0, 0.85, 0.0, 0.0),
    "lamp_bulb": ((0.62, 0.7, 0.8), 0.7, 0.08, 1.0, 0.45),
    "signred": ((0.5, 0.008, 0.006), 0.0, 0.25, 0.8, 0.0),
    "signcream": ((0.85, 0.7, 0.44), 0.0, 0.25, 0.8, 0.0),
    # Printed on cardboard, so without a gloss.
    "print": ((0.5, 0.008, 0.006), 0.0, 0.8, 0.0, 0.0),
    "check": ((0.55, 0.01, 0.008), 0.0, 0.8, 0.0, 0.0),
    # The slice on delivery_d's roundel, glossy like enamel.
    "badge_cheese": ((0.88, 0.45, 0.03), 0.0, 0.25, 0.8, 0.0),
    "badge_crust": ((0.5, 0.2, 0.045), 0.0, 0.3, 0.8, 0.0),
    "badge_pepperoni": ((0.5, 0.012, 0.008), 0.0, 0.25, 0.8, 0.0),
    # The ambulance and the citizens' cars.
    "signmatte": ((0.55, 0.008, 0.006), 0.0, 0.5, 0.0, 0.0),
    "beacon_dome": ((0.85, 0.004, 0.004), 0.0, 0.08, 1.0, 0.55),
    "signnavy": ((0.006, 0.014, 0.07), 0.0, 0.5, 0.0, 0.0),
    # Lamps that are lit by a second picture.
    "beacon_offred": ((0.34, 0.004, 0.004), 0.0, 0.08, 1.0, 0.05),
    "beacon_offblue": ((0.004, 0.035, 0.34), 0.0, 0.08, 1.0, 0.05),
    "beacon_offdome": ((0.34, 0.004, 0.004), 0.0, 0.08, 1.0, 0.05),
    "gold": ((0.95, 0.56, 0.08), 0.45, 0.3, 0.6, 0.06),
    "plaster": ((0.8, 0.42, 0.24), 0.0, 0.7, 0.0, 0.0),
    "sack": ((0.8, 0.7, 0.52), 0.0, 0.85, 0.0, 0.0),
    "canvas": ((0.05, 0.043, 0.036), 0.0, 0.85, 0.0, 0.0),
    "duffel": ((0.12, 0.115, 0.05), 0.0, 0.85, 0.0, 0.0),
    "flare": ((0.028, 0.029, 0.031), 0.0, 0.55, 0.0, 0.0),
    "roofbox": ((0.06, 0.063, 0.07), 0.0, 0.35, 0.4, 0.0),
    "luggage": ((0.12, 0.135, 0.15), 0.0, 0.45, 0.3, 0.0),
}

# Worn body colours that are never tinted. Primer and cardboard have no gloss.
FIXED = {"cream": (0.95, 0.8, 0.52), "primer": (0.27, 0.28, 0.29),
         "card": (0.72, 0.62, 0.44),
         "enamel": (0.84, 0.83, 0.78), "livery": (0.95, 0.19, 0.006)}
MATTE = ("primer", "card")

# Food: light and dark colour, grain, where the dark begins and ends,
# roughness, clear coat, bump.
FOOD = {
    "crust": ((0.66, 0.32, 0.09), (0.2, 0.06, 0.012),
              6.0, 0.5, 0.74, 0.5, 0.25, 0.05),
    "cheese": ((0.88, 0.5, 0.075), (0.62, 0.17, 0.018),
               6.5, 0.56, 0.7, 0.3, 0.7, 0.05),
    "sauce": ((0.45, 0.022, 0.006), (0.2, 0.008, 0.003),
              9.0, 0.45, 0.65, 0.25, 0.6, 0.03),
    "pepperoni": ((0.42, 0.018, 0.01), (0.2, 0.006, 0.004),
                  16.0, 0.5, 0.62, 0.28, 0.6, 0.012),
    "basil": ((0.035, 0.2, 0.012), (0.012, 0.09, 0.006),
              8.0, 0.4, 0.65, 0.35, 0.4, 0.01),
}
TOPPINGS = ("pepperoni", "basil", "black_olives")
# As FOOD, but it does not break like a pizza.
GRAINED = {"wood": ((0.42, 0.22, 0.09), (0.17, 0.08, 0.035),
                    5.5, 0.38, 0.7, 0.55, 0.15, 0.015)}
# Plastic, which a crash scratches pale, and what it breaks holes in.
PLASTIC = ("flare", "roofbox", "luggage")
# delivery_d's roundel: thin plates that lie on the roof.
PLATES = ("badge", "cream_roundel", "chrome_roundel")
BRITTLE = ("roofbox", "canvas", *PLATES)


def smooth(low, high, value):
    t = min(max((value - low) / (high - low), 0.0), 1.0)
    return t * t * (3.0 - 2.0 * t)


def material(name, colour, metallic, roughness, coat, glow):
    made = bpy.data.materials.new(name)
    made.use_nodes = True
    shader = next(n for n in made.node_tree.nodes
                  if n.type == "BSDF_PRINCIPLED")
    inputs = shader.inputs
    inputs["Base Color"].default_value = (*colour, 1.0)
    inputs["Metallic"].default_value = metallic
    inputs["Roughness"].default_value = roughness
    inputs["Coat Weight"].default_value = coat
    inputs["Coat Roughness"].default_value = 0.03
    inputs["Emission Color"].default_value = (*colour, 1.0)
    inputs["Emission Strength"].default_value = glow
    return made


def math_node(tree, operation, a, b=None):
    made = tree.nodes.new("ShaderNodeMath")
    made.operation = operation
    for slot, value in enumerate((a, b)):
        if isinstance(value, (int, float)):
            made.inputs[slot].default_value = value
        elif value is not None:
            tree.links.new(value, made.inputs[slot])
    return made.outputs["Value"]


def paint(name, scratched, flat=None):
    """Metallic paint under a clear coat. Its colour is set per pass. The
    flanks, which face sideways, and the hollows are darker: that is what
    gives the body volume from above. Scratched paint shows bare primer."""
    made = material(name, (0.0, 0.0, 0.0), 0.55, 0.28, 1.0, 0.0)
    tree = made.node_tree
    shader = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
    colour = tree.nodes.new("ShaderNodeRGB")
    colour.name = "colour"
    geometry = tree.nodes.new("ShaderNodeNewGeometry")
    split = tree.nodes.new("ShaderNodeSeparateXYZ")
    tree.links.new(geometry.outputs["Normal"], split.inputs["Vector"])
    up = math_node(tree, "ABSOLUTE", split.outputs["Z"])
    occlusion = tree.nodes.new("ShaderNodeAmbientOcclusion")
    occlusion.inputs["Distance"].default_value = 0.35
    shade = math_node(tree, "MULTIPLY",
                      math_node(tree, "ADD", 0.3,
                                math_node(tree, "MULTIPLY", up, 0.7)),
                      occlusion.outputs["AO"])
    shaded = tree.nodes.new("ShaderNodeVectorMath")
    shaded.operation = "SCALE"
    tree.links.new(colour.outputs["Color"], shaded.inputs[0])
    tree.links.new(shade, shaded.inputs["Scale"])
    result = shaded.outputs["Vector"]
    if scratched:
        where = tree.nodes.new("ShaderNodeNewGeometry")
        grain = tree.nodes.new("ShaderNodeTexNoise")
        grain.inputs["Scale"].default_value = 4.0
        grain.inputs["Detail"].default_value = 6.0
        grain.inputs["Distortion"].default_value = 2.5
        tree.links.new(where.outputs["Position"], grain.inputs["Vector"])
        bare = math_node(tree, "GREATER_THAN", grain.outputs["Fac"], 0.66)
        mix = tree.nodes.new("ShaderNodeMix")
        mix.data_type = "RGBA"
        tree.links.new(bare, mix.inputs[0])
        tree.links.new(result, mix.inputs[6])
        mix.inputs[7].default_value = (0.09, 0.085, 0.08, 1.0)
        result = mix.outputs[2]
        tree.links.new(math_node(tree, "ADD", 0.28,
                                 math_node(tree, "MULTIPLY", bare, 0.3)),
                       shader.inputs["Roughness"])
        folds = tree.nodes.new("ShaderNodeTexVoronoi")
        folds.inputs["Scale"].default_value = 4.0
        tree.links.new(where.outputs["Position"], folds.inputs["Vector"])
        bump = tree.nodes.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value = 0.7
        if flat:
            # A boxy body creases at its ends and sides, not across its roof.
            split = tree.nodes.new("ShaderNodeSeparateXYZ")
            tree.links.new(where.outputs["Position"], split.inputs[0])
            edge = []
            for axis, reach, start in (("X", flat[0], 0.6),
                                       ("Y", flat[1], 0.7)):
                away = math_node(tree, "ABSOLUTE", split.outputs[axis], 0.0)
                edge.append(math_node(
                    tree, "MULTIPLY",
                    math_node(tree, "SUBTRACT",
                              math_node(tree, "DIVIDE", away, reach), start),
                    3.0))
            worn = math_node(tree, "MAXIMUM", *edge)
            worn = math_node(tree, "MINIMUM",
                             math_node(tree, "MAXIMUM", worn, 0.08), 1.0)
            tree.links.new(math_node(tree, "MULTIPLY", worn, 0.7),
                           bump.inputs["Strength"])
        bump.inputs["Distance"].default_value = 0.12
        tree.links.new(folds.outputs["Distance"], bump.inputs["Height"])
        for socket in ("Normal", "Coat Normal"):
            tree.links.new(bump.outputs["Normal"], shader.inputs[socket])
    tree.links.new(result, shader.inputs["Base Color"])
    return made


def glass(name, cracked):
    """Tinted glass: what is behind shows through, under the reflection of
    the sky. Cracked glass is crazed with white lines."""
    made = bpy.data.materials.new(name)
    made.use_nodes = True
    tree = made.node_tree
    tree.nodes.clear()
    through = tree.nodes.new("ShaderNodeBsdfTransparent")
    through.inputs["Color"].default_value = (0.74, 0.74, 0.74, 1.0)
    mirror = tree.nodes.new("ShaderNodeBsdfGlossy")
    mirror.inputs["Roughness"].default_value = 0.04
    mirror.inputs["Color"].default_value = (0.55, 0.5, 0.45, 1.0)
    fresnel = tree.nodes.new("ShaderNodeFresnel")
    fresnel.inputs["IOR"].default_value = 1.6
    # Capped, or the steep side windows would only mirror the dark horizon.
    mix = tree.nodes.new("ShaderNodeMixShader")
    tree.links.new(math_node(tree, "MINIMUM", fresnel.outputs["Fac"], 0.14),
                   mix.inputs["Fac"])
    tree.links.new(through.outputs["BSDF"], mix.inputs[1])
    tree.links.new(mirror.outputs["BSDF"], mix.inputs[2])
    result = mix.outputs["Shader"]
    if cracked:
        where = tree.nodes.new("ShaderNodeNewGeometry")
        cells = tree.nodes.new("ShaderNodeTexVoronoi")
        cells.feature = "DISTANCE_TO_EDGE"
        cells.inputs["Scale"].default_value = 9.0
        jitter = tree.nodes.new("ShaderNodeTexNoise")
        jitter.inputs["Scale"].default_value = 3.0
        jitter.inputs["Distortion"].default_value = 1.5
        tree.links.new(where.outputs["Position"], jitter.inputs["Vector"])
        shaken = tree.nodes.new("ShaderNodeVectorMath")
        shaken.operation = "MULTIPLY_ADD"
        tree.links.new(jitter.outputs["Color"], shaken.inputs[0])
        shaken.inputs[1].default_value = (0.22, 0.22, 0.22)
        tree.links.new(where.outputs["Position"], shaken.inputs[2])
        tree.links.new(shaken.outputs["Vector"], cells.inputs["Vector"])
        white = tree.nodes.new("ShaderNodeBsdfDiffuse")
        white.inputs["Color"].default_value = (0.55, 0.6, 0.62, 1.0)
        lines = tree.nodes.new("ShaderNodeMixShader")
        line = math_node(tree, "LESS_THAN", cells.outputs["Distance"], 0.016)
        # Only in patches: the rest of the pane is whole.
        patch = math_node(tree, "GREATER_THAN", jitter.outputs["Fac"], 0.47)
        tree.links.new(math_node(tree, "MULTIPLY", line,
                                 math_node(tree, "MULTIPLY", patch, 0.75)),
                       lines.inputs["Fac"])
        tree.links.new(result, lines.inputs[1])
        tree.links.new(white.outputs["BSDF"], lines.inputs[2])
        result = lines.outputs["Shader"]
    output = tree.nodes.new("ShaderNodeOutputMaterial")
    tree.links.new(result, output.inputs["Surface"])
    return made


def grain(tree, where, scale, detail, distortion):
    made = tree.nodes.new("ShaderNodeTexNoise")
    made.inputs["Scale"].default_value = scale
    made.inputs["Detail"].default_value = detail
    made.inputs["Distortion"].default_value = distortion
    tree.links.new(where, made.inputs["Vector"])
    return made.outputs["Fac"]


def rise(tree, value, low, high):
    """0 below low, 1 above high and smooth between them."""
    made = tree.nodes.new("ShaderNodeMapRange")
    made.interpolation_type = "SMOOTHSTEP"
    made.inputs["From Min"].default_value = low
    made.inputs["From Max"].default_value = high
    tree.links.new(value, made.inputs["Value"])
    return made.outputs["Result"]


def blend(tree, factor, a, b):
    """Mixes two colours, each a tuple or a socket."""
    made = tree.nodes.new("ShaderNodeMix")
    made.data_type = "RGBA"
    tree.links.new(factor, made.inputs[0])
    for slot, value in ((6, a), (7, b)):
        if isinstance(value, tuple):
            made.inputs[slot].default_value = (*value, 1.0)
        else:
            tree.links.new(value, made.inputs[slot])
    return made.outputs[2]


def surface_of(made):
    """A material's node tree, its shader and the position on the surface."""
    tree = made.node_tree
    shader = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
    where = tree.nodes.new("ShaderNodeNewGeometry").outputs["Position"]
    return tree, shader, where


def worn(name, damaged, flat, fixed, matte, wear=(0.0, 1.0)):
    """The fleet's paint after years of deliveries: chips down to primer with
    a rusty edge, and road dust low on the flanks. A fixed colour is not
    tinted; a matte one has no lacquer. wear: how much rarer the chips are and
    how much dust there is."""
    rarer, dusty = wear
    made = paint(name, damaged, flat)
    tree, shader, where = surface_of(made)
    if fixed:
        node = tree.nodes["colour"]
        node.name = "fixed"
        node.outputs["Color"].default_value = (*fixed, 1.0)
        shader.inputs["Metallic"].default_value = 0.0
    split = tree.nodes.new("ShaderNodeSeparateXYZ")
    tree.links.new(where, split.inputs[0])
    # Chips gather towards the sides and the ends.
    edge = math_node(
        tree, "MAXIMUM",
        rise(tree, math_node(tree, "ABSOLUTE", split.outputs["Y"], 0.0),
             0.35, 0.85),
        rise(tree, math_node(tree, "ABSOLUTE", split.outputs["X"], 0.0),
             1.2, 2.2))
    field = math_node(tree, "ADD", grain(tree, where, 6.5, 5.0, 0.4),
                      math_node(tree, "MULTIPLY", edge, 0.075))
    rust = rise(tree, field, 0.7 + rarer, 0.715 + rarer)
    colour = blend(tree, rust, shader.inputs["Base Color"].links[0].from_socket,
                   (0.16, 0.05, 0.018))
    colour = blend(tree, rise(tree, field, 0.72 + rarer, 0.73 + rarer), colour,
                   (0.10, 0.095, 0.09))
    low = math_node(tree, "SUBTRACT", 1.0,
                    rise(tree, split.outputs["Z"], 0.45, 1.05))
    dust = math_node(tree, "MULTIPLY",
                     rise(tree, grain(tree, where, 2.2, 6.0, 0.6), 0.36, 0.7),
                     math_node(tree, "ADD", 0.07 * dusty,
                               math_node(tree, "MULTIPLY", low,
                                         min(0.6 * dusty, 0.9))))
    tree.links.new(blend(tree, dust, colour, (0.15, 0.10, 0.06)),
                   shader.inputs["Base Color"])
    if matte:
        for link in list(shader.inputs["Roughness"].links):
            tree.links.remove(link)
        shader.inputs["Roughness"].default_value = 0.75
        shader.inputs["Specular IOR Level"].default_value = 0.2
        shader.inputs["Coat Weight"].default_value = 0.0
        return made
    dull = math_node(tree, "MAXIMUM", dust, rust)
    tree.links.new(math_node(tree, "ADD", 0.26,
                             math_node(tree, "MULTIPLY", dull, 0.45)),
                   shader.inputs["Roughness"])
    tree.links.new(math_node(tree, "SUBTRACT", 1.0, dull),
                   shader.inputs["Coat Weight"])
    return made


def food(name, damaged):
    """Baked, glossy food. After a crash it is smeared with road dirt."""
    light, dark, scale, low, high, rough, coat, height = (
        {**FOOD, **GRAINED}[name.split("_")[0]])
    made = material(name, light, 0.0, rough, coat, 0.0)
    tree, shader, where = surface_of(made)
    spots = grain(tree, where, scale, 5.0, 0.4)
    colour = blend(tree, rise(tree, spots, low, high), light, dark)
    if damaged:
        colour = blend(tree, math_node(tree, "MULTIPLY", 0.75, rise(
            tree, grain(tree, where, 3.5, 6.0, 1.0), 0.5, 0.68)),
            colour, (0.045, 0.03, 0.018))
    tree.links.new(colour, shader.inputs["Base Color"])
    bump = tree.nodes.new("ShaderNodeBump")
    bump.inputs["Distance"].default_value = height
    tree.links.new(spots, bump.inputs["Height"])
    for socket in ("Normal", "Coat Normal"):
        tree.links.new(bump.outputs["Normal"], shader.inputs[socket])
    return made


def scratched_plastic(name, values):
    made = material(name, *values)
    tree, shader, where = surface_of(made)
    marks = rise(tree, grain(tree, where, 5.0, 7.0, 2.5), 0.56, 0.62)
    tree.links.new(blend(tree, marks, values[0], (0.2, 0.2, 0.2)),
                   shader.inputs["Base Color"])
    return made


def make(name, damaged, flat=None, old=False, wear=(0.0, 1.0)):
    prefix = name.split("_")[0]
    label = name + ("_hurt" if damaged else "")
    if prefix in FOOD or prefix in GRAINED:
        return food(label, damaged)
    if prefix in FIXED or (old and prefix == "paint"):
        return worn(label, damaged, flat, FIXED.get(prefix), prefix in MATTE,
                    wear)
    if prefix == "paint":
        return paint(label, damaged, flat)
    if prefix == "glass":
        return glass(label, damaged)
    values = MATERIALS.get(name, MATERIALS.get(prefix))
    if damaged and prefix in PLASTIC:
        return scratched_plastic(label, values)
    if damaged and prefix in ("lamp", "tail", "amber", "beacon"):
        values = ((0.02, 0.02, 0.02), 0.2, 0.7, 0.0, 0.0)   # smashed
    return material(label, *values)


def flat_mesh(curve):
    """A text curve as a mesh in the plane z = 0."""
    flat = bpy.data.objects.new("flat", curve)
    bpy.context.scene.collection.objects.link(flat)
    mesh = bmesh.new()
    mesh.from_mesh(bpy.data.meshes.new_from_object(
        flat.evaluated_get(bpy.context.evaluated_depsgraph_get())))
    bpy.data.objects.remove(flat)
    bmesh.ops.triangulate(mesh, faces=mesh.faces)
    return mesh


def block_text(text, height):
    """A line in Blender's own font, centred."""
    curve = bpy.data.curves.new("text", "FONT")
    curve.body = text
    curve.size = height / 0.72      # the cap height of Blender's font
    curve.offset = height * 0.02    # bolder, to survive at game size
    curve.align_x = curve.align_y = "CENTER"
    mesh = flat_mesh(curve)
    bmesh.ops.subdivide_edges(mesh, edges=mesh.edges, cuts=3,
                              use_grid_fill=True)
    return mesh


def sign(text, height, widest, stretch=1.0):
    """A line in the sign font, centred, as large as the height and the width
    allow. A wide line may be drawn taller by up to stretch."""
    curve = bpy.data.curves.new("text", "FONT")
    curve.font = bpy.data.fonts.load(SIGN_FONT, check_existing=True)
    curve.body = text
    curve.offset = 0.012
    mesh = flat_mesh(curve)
    low, high = ([pick(v.co[axis] for v in mesh.verts) for axis in (0, 1)]
                 for pick in (min, max))
    tall = height / (high[1] - low[1])
    wide = min(tall, widest / (high[0] - low[0]))
    tall = min(tall, wide * stretch)
    for vertex in mesh.verts:
        vertex.co = Vector(((vertex.co.x - (low[0] + high[0]) / 2.0) * wide,
                            (vertex.co.y - (low[1] + high[1]) / 2.0) * tall,
                            0.0))
    for _ in range(4):
        long = [e for e in mesh.edges if e.calc_length() > 0.05]
        bmesh.ops.subdivide_edges(mesh, edges=long, cuts=1)
        bmesh.ops.triangulate(mesh, faces=mesh.faces)
    return mesh


def roof_sign(parts, spec):
    """A line that runs along the vehicle, for a roof too long and narrow for
    letters read from behind, or, with "across", one read so. The font's
    outlines overlap, so a curve offset tears them: bolder letters are eight
    shifted copies."""
    curve = bpy.data.curves.new("text", "FONT")
    curve.font = bpy.data.fonts.load(ROOF_FONT, check_existing=True)
    curve.body = spec["text"]
    curve.space_character = 1.06
    mesh = flat_mesh(curve)
    low, high = ([pick(v.co[axis] for v in mesh.verts) for axis in (0, 1)]
                 for pick in (min, max))
    tall = spec["height"] / (high[1] - low[1])
    wide = min(tall, spec["widest"] / (high[0] - low[0]))
    tall = min(tall, wide * spec["stretch"])
    for vertex in mesh.verts:
        vertex.co = Vector(((vertex.co.x - (low[0] + high[0]) / 2.0) * wide,
                            (vertex.co.y - (low[1] + high[1]) / 2.0) * tall,
                            0.0))
    for _ in range(5):
        long = [e for e in mesh.edges if e.calc_length() > 0.05]
        bmesh.ops.subdivide_edges(mesh, edges=long, cuts=1)
        bmesh.ops.triangulate(mesh, faces=mesh.faces)
    single = mesh.copy()
    data = bpy.data.meshes.new("copy")
    for k in range(8):
        other = single.copy()
        for vertex in other.verts:
            vertex.co += Vector((spec["bold"] * math.cos(k * math.pi / 4.0),
                                 spec["bold"] * math.sin(k * math.pi / 4.0),
                                 0.0003 * (k + 1)))
        other.to_mesh(data)
        other.free()
        mesh.from_mesh(data)
    body = surface_under(parts)
    for vertex in mesh.verts:
        spot = Vector((vertex.co.y, -vertex.co.x) if spec.get("across")
                      else vertex.co.xy)
        spot = (spot + Vector(spec["at"])).to_3d()
        hit = body.ray_cast(spot + Vector((0.0, 0.0, 10.0)),
                            Vector((0.0, 0.0, -1.0)))[0]
        vertex.co = (spot.x, spot.y,
                     (hit.z if hit else 0.0) + 0.012 + vertex.co.z)
    name = spec["material"] + "_roof"
    data = bpy.data.meshes.new(name)
    mesh.to_mesh(data)
    mesh.free()
    parts[name] = bpy.data.objects.new(name, data)
    bpy.context.scene.collection.objects.link(parts[name])


def surface_under(parts):
    """The painted body, for laying letters on it."""
    under = [ob.data for name, ob in parts.items()
             if name.split("_")[0] in ("paint", "white", "orange", "cream",
                                       "card", "enamel")]
    points, faces = [], []
    for data in under:
        offset = len(points)
        points += [v.co.copy() for v in data.vertices]
        faces += [[offset + i for i in f.vertices] for f in data.polygons]
    return BVHTree.FromPolygons(points, faces)


def lettering(parts, items):
    """Lays (material, text, x, height) across the body, read from behind.
    With a greatest width as well, it is set in the sign font."""
    body = surface_under(parts)
    for index, (colour, text, x, height, *fit) in enumerate(items):
        mesh = sign(text, height, *fit) if fit else block_text(text, height)
        for vertex in mesh.verts:
            spot = Vector((x + vertex.co.y, -vertex.co.x, 0.0))
            hit = body.ray_cast(spot + Vector((0.0, 0.0, 10.0)),
                                Vector((0.0, 0.0, -1.0)))[0]
            vertex.co = (spot.x, spot.y, (hit.z if hit else 0.0) + 0.012)
        name = f"{colour}_text{index}"
        data = bpy.data.meshes.new(name)
        mesh.to_mesh(data)
        mesh.free()
        parts[name] = bpy.data.objects.new(name, data)
        bpy.context.scene.collection.objects.link(parts[name])


def load_car(spec, name):
    bpy.ops.wm.obj_import(
        filepath=os.path.join(HERE, "vehicles", name + ".obj"),
        forward_axis="Y", up_axis="Z")
    stretch = (spec["collider"][0] / METRE / spec["model"][0],
               spec["collider"][1] / METRE / spec["model"][1])
    parts = {}
    for ob in list(bpy.context.scene.objects):
        part = ob.name.split(".")[0]
        for vertex in ob.data.vertices:
            vertex.co.x *= stretch[0]
            vertex.co.y *= stretch[1]
        parts[part] = ob
    lettering(parts, spec.get("lettering", ()))
    if "roof_sign" in spec:
        roof_sign(parts, spec["roof_sign"])
    return parts


def cut_of(half):
    """Where the middle zone ends, in metres, on a whole texel."""
    texel = 1.0 / (METRE * TEXELS)
    return round(CUT * half[0] / texel / 4.0) * 4.0 * texel


def zones(point, half):
    """The weight of each zone's damage at a point; zero at the cuts."""
    x, y = point.x, point.y
    cut = cut_of(half)
    middle = 1.0 - smooth(cut - 0.3, cut, abs(x))
    return {"front": smooth(cut, cut + 0.45, x),
            "rear": smooth(cut, cut + 0.45, -x),
            "left": middle * smooth(0.1, 0.45, y),
            "right": middle * smooth(0.1, 0.45, -y)}


def warp(point, half, level):
    """Where a point of the intact body goes. One field for every part, so
    that lines, lamps and glass stay on the sheet metal."""
    weight = zones(point, half)
    strength = 0.45 if level == 1 else 1.0
    # Only broad dents here; the fine folds are in the paint's bump.
    cut = cut_of(half)
    crumple = noise.noise(point * 2.6)
    moved = point.copy()
    for zone, sign in (("front", 1.0), ("rear", -1.0)):
        w = weight[zone] * strength
        if w <= 0.0:
            continue
        # The end is pushed in, more in the middle of one side than evenly.
        reach = smooth(cut + 0.3, half[0], abs(point.x))
        bite = 0.7 + 0.6 * noise.noise(Vector((point.y * 2.3, sign, 0.5)))
        moved.x -= sign * 0.4 * w * reach * bite
        # A buckled ridge across the hood or the boot lid.
        ridge = math.exp(-(((abs(point.x) - 0.65 * half[0]) / 0.16) ** 2))
        moved.z += 0.14 * w * ridge
        moved.z += 0.07 * w * crumple * reach
        moved.y *= 1.0 - 0.05 * w * max(0.0, crumple + 0.3)
    for zone, sign in (("left", 1.0), ("right", -1.0)):
        w = weight[zone] * strength
        if w <= 0.0:
            continue
        flank = smooth(half[1] * 0.45, half[1], abs(point.y))
        moved.y -= sign * 0.12 * w * flank * (0.9 + 0.5 * crumple)
        moved.z -= 0.06 * w * flank * max(0.0, crumple + 0.4)
    return moved


# Pieces bolted on to the body: they move and lean, but do not bend.
RIGID = ("paint_spoiler", "paint_stands", "paint_duct", "paint_mirrors",
         "paint_handles", "trim_vents", "trim_louvres", "trim_ductedge",
         "trim_antenna", "lamp", "beacon", "chrome", "cabin_wheel",
         "cabin_screen", "enamel_mirrors", "flare_mirrors", "black_sockets",
         "paint_lids", "livery_bowls")
# Long pieces that would be rigid by their names, but reach across the zones.
BENDS = ("chrome_belt", "chrome_bumpers", "chrome_boards", "chrome_screen",
         "chrome_arms", "chrome_chest", "chrome_neck", "chrome_frame",
         "chrome_crease", "chrome_spears", "chrome_rack", "chrome_strip")
# What only breaks in a wreck.
STURDY = ("glass", "beacon_off")
# The lid of delivery_c's box, hinged at this x and z and tilted back.
LID = ("card_lid", "check_lid", "print")
LID_HINGE = (-0.766, 1.695)
LID_TILT = math.radians(25.0)


def shift(piece, part, half, level):
    """Carries a rigid piece with the body where it is fixed."""
    centre = sum((v.co for v in piece), Vector()) / len(piece)
    offset = warp(centre.copy(), half, level) - centre
    lean = None
    if part.startswith(("paint_spoiler", "paint_stands")):
        weight = zones(Vector((-half[0], 0.0, 0.0)), half)["rear"]
        centre = Vector((-0.9 * half[0], 0.0, 1.05))
        offset = Vector((0.06 * level * weight, 0.0, 0.0))
        if level == 2:     # hanging by one stand
            lean = Matrix.Rotation(math.radians(17.0), 3, "Z")
            offset += Vector((-0.02, 0.09, -0.08))
    for vertex in piece:
        if lean:
            vertex.co = lean @ (vertex.co - centre) + centre
        vertex.co += offset


def shake(mesh, name, spec, half, level):
    """Moves or removes the loose pieces. Returns whether it did."""
    for names, pivot, *states in spec.get("loose", ()):
        if not name.startswith(names):
            continue
        if not one_zone(mesh.verts, half):
            sys.exit(name + " is loose but reaches over a zone's cut")
        if states[level - 1] is None:
            bmesh.ops.delete(mesh, geom=mesh.verts[:], context="VERTS")
            return True
        way, angle = states[level - 1]
        turn = Matrix.Rotation(math.radians(angle), 3, "Z")
        for vertex in mesh.verts:
            vertex.co = (turn @ (vertex.co - Vector(pivot)) + Vector(pivot) +
                         Vector(way))
        if not one_zone(mesh.verts, half):
            sys.exit(name + " is shaken over a zone's cut")
        return True
    return False


def one_zone(piece, half):
    """Whether a piece lies in a single damage zone, away from its cuts."""
    weights = [zones(v.co, half) for v in piece]
    return any(all(w[zone] > 0.0 for w in weights)
               for zone in ("front", "rear", "left", "right"))


def bitten(point, spec, half, level, scale):
    """Whether a crash has broken the ornament away at a point."""
    ragged = 1.0 + 0.55 * noise.noise(Vector((point.x * 7.0, point.y * 7.0,
                                              1.5)))
    return (any(math.hypot(point.x - x, point.y - y) <
                radii[level - 1] * scale * ragged
                for x, y, *radii in spec.get("bites", ())) and
            max(zones(point, half).values()) > 0.0)


def smash_food(mesh, name, spec, half, level):
    """Bites chunks off the pizza, the sauce less than what lies on it, and
    shakes toppings off."""
    scale = {"sauce": 0.82, "crust": 0.9}.get(name.split("_")[0], 1.0)
    bmesh.ops.delete(mesh, context="FACES", geom=[
        f for f in mesh.faces
        if bitten(f.calc_center_median(), spec, half, level, scale)])
    if name.startswith(TOPPINGS):
        gone = []
        for piece in islands(mesh):
            centre = sum((v.co for v in piece), Vector()) / len(piece)
            if (random.Random("%s%.1f%.1f" % (name, centre.x, centre.y))
                    .random() < 0.3 * level and one_zone(piece, half)):
                gone += piece
        bmesh.ops.delete(mesh, geom=gone, context="VERTS")
    for vertex in mesh.verts:
        w = max(zones(vertex.co, half).values())
        push = 0.05 * level * noise.noise_vector(vertex.co * 3.1)
        if name.startswith(PLATES):     # up only, or the roof shows through
            push.z = 0.025 + abs(push.z)
        vertex.co += w * push


def crush_lid(mesh, level):
    """Folds corners of the cardboard lid over, crumples it and twists it on
    its hinge. Lengths are along the lid, from the hinge."""
    tilt = Matrix.Rotation(LID_TILT, 3, "Y")
    hinge = Vector((LID_HINGE[0], 0.0, LID_HINGE[1]))
    for vertex in mesh.verts:
        vertex.co = tilt.inverted() @ (vertex.co - hinge)
    # A point on each fold and the way to the corner.
    folds = [((-0.9, 0.45), (-0.8, 0.6))]
    if level == 2:
        folds = [((-0.74, 0.36), (-0.8, 0.6)), ((-0.88, -0.45), (-0.5, -0.8))]
    for spot, away in folds:
        spot, away = Vector((*spot, 0.0)), Vector((*away, 0.0)).normalized()
        bmesh.ops.bisect_plane(mesh, geom=mesh.verts[:] + mesh.edges[:] +
                               mesh.faces[:], plane_co=spot, plane_no=away)
        for vertex in mesh.verts:
            far = (vertex.co - spot).dot(away)
            if far > 1e-4:
                vertex.co -= 1.9 * far * away
                vertex.co.z = 0.06 - vertex.co.z + 0.12 * far
    twist = Matrix.Rotation(math.radians(-10.0 if level == 2 else -2.0), 3,
                            "Z")
    for vertex in mesh.verts:
        bent = twist @ vertex.co
        bent.z += 0.08 * level * noise.noise(vertex.co * 3.5)
        vertex.co = (tilt @ vertex.co.lerp(
            bent, smooth(0.0, 0.4, -vertex.co.x)) + hinge)


def pop_hood(mesh, half, span):
    """A wrecked hood springs open and askew over a dark engine bay. Returns
    how it moved."""
    faces = [f for f in mesh.faces
             if span[0] * half[0] < f.calc_center_median().x < span[1] * half[0]
             and abs(f.calc_center_median().y) < 0.68 * half[1]]
    if not faces:
        return None
    hood = bmesh.ops.duplicate(mesh, geom=faces)["geom"]
    verts = [g for g in hood if isinstance(g, bmesh.types.BMVert)]
    hinge = Vector((span[0] * half[0], 0.0, max(v.co.z for v in verts)))
    lift = (Matrix.Rotation(math.radians(9.0), 3, "Z") @
            Matrix.Rotation(math.radians(-20.0), 3, "Y"))

    def move(point):
        return lift @ (point - hinge) + hinge + Vector((-0.05, 0.05, 0.05))

    for vertex in verts:
        vertex.co = move(vertex.co)
    for face in faces:
        face.material_index = 2
    return move


def torn_off(part, centre, half, level):
    """Whether a small piece at a point has been knocked off."""
    if level == 0:
        return False
    weight = zones(centre, half)
    w = max(weight.values())
    if part.startswith(STURDY) and level == 1:
        return False
    if part.startswith(("chrome_projectors", "lamp", "amber", "beacon")):
        chance = 0.35 if level == 1 else 0.8
    elif "mirrors" in part or "handles" in part or "wipers" in part:
        chance = 0.0 if level == 1 else 0.9
    elif part.startswith("flare_arches"):
        chance = 0.0 if level == 1 else 0.5
    else:
        return False
    if "mirrors" in part or "wipers" in part:
        w = max(weight["left"], weight["right"],
                1.0 if level == 2 and centre.y < 0.0 else 0.0)
    return w > 0.3 and random.Random("%s%.1f%.1f" % (
        part, centre.x, centre.y)).random() < chance


def islands(mesh):
    """The vertices of each connected piece of a mesh."""
    seen, pieces = set(), []
    for start in mesh.verts:
        if start in seen:
            continue
        piece, stack = [], [start]
        seen.add(start)
        while stack:
            vertex = stack.pop()
            piece.append(vertex)
            for edge in vertex.link_edges:
                other = edge.other_vert(vertex)
                if other not in seen:
                    seen.add(other)
                    stack.append(other)
        pieces.append(piece)
    return pieces


def rebuilt(ob):
    old = ob.data
    new = bpy.data.meshes.new(old.name)
    new.from_pydata([v.co for v in old.vertices], [],
                    [list(f.vertices) for f in old.polygons])
    for material_ in old.materials:
        new.materials.append(material_)
    new.polygons.foreach_set("material_index",
                             [f.material_index for f in old.polygons])
    ob.data = new
    return new


def dress(parts, spec, level):
    """Gives every part its material, and damages it for level 1 or 2."""
    half = (spec["collider"][0] / METRE / 2.0,
            spec["collider"][1] / METRE / 2.0)
    old = spec.get("worn", False)
    wear = spec.get("wear", (0.0, 1.0))
    hood = None
    for name, ob in parts.items():
        data = ob.data
        data.materials.clear()
        data.materials.append(make(name, False, old=old, wear=wear))
        if level:
            # Glass and lamps that flash only break in a wreck.
            data.materials.append(make(name, level == 2 or
                                       not name.startswith(STURDY),
                                       half if spec.get("boxy") else None,
                                       old, wear))
            data.materials.append(material("engine", (0.006, 0.006, 0.007),
                                           0.4, 0.6, 0.0, 0.0))
        mesh = bmesh.new()
        mesh.from_mesh(data)
        if level:
            edible = name.startswith((*FOOD, *TOPPINGS, *BRITTLE))
            fine = 0.045 if edible or name.startswith(LID) else 0.09
            for _ in range(5):
                if name.startswith(PLATES):     # a disc's face is one polygon
                    bmesh.ops.triangulate(mesh, faces=mesh.faces)
                long = [e for e in mesh.edges if e.calc_length() > fine]
                bmesh.ops.subdivide_edges(mesh, edges=long, cuts=1,
                                          use_grid_fill=True)
            gone = []
            for piece in islands(mesh):
                centre = sum((v.co for v in piece), Vector()) / len(piece)
                if torn_off(name, centre, half, level) and (
                        not name.startswith("flare") or one_zone(piece, half)):
                    gone += piece
            bmesh.ops.delete(mesh, geom=gone, context="VERTS")
            if edible:
                smash_food(mesh, name, spec, half, level)
            elif name.startswith(LID):
                crush_lid(mesh, level)
            for face in mesh.faces:
                weight = zones(face.calc_center_median(), half)
                hit = max(weight.values())
                face.material_index = 1 if hit > (0.6 if level == 1
                                                  else 0.25) else 0
            if shake(mesh, name, spec, half, level):
                pass
            elif (name.startswith(RIGID) and not name.startswith(BENDS) and
                    not name.startswith(spec.get("bends", ()))):
                for piece in islands(mesh):
                    shift(piece, name, half, level)
            else:
                for vertex in mesh.verts:
                    vertex.co = warp(vertex.co.copy(), half, level)
                if name in ("paint_body", "livery_body") and level == 2:
                    hood = pop_hood(mesh, half, spec.get("hood", (0.52, 0.88)))
                # Signs come last in parts, so the hood has moved by now.
                if hood and name.startswith("signcream"):
                    for vertex in mesh.verts:
                        if vertex.co.x > spec["hood"][0] * half[0]:
                            vertex.co = hood(vertex.co)
        mesh.to_mesh(data)
        mesh.free()
        if level:
            # A damaged mesh keeps tilted normals, which show as a pattern on
            # flat panels, so build it again from its bare geometry.
            data = rebuilt(ob)
        data.shade_smooth()
        data.set_sharp_from_angle(angle=math.radians(50.0))
    for name in [n for n in parts if n.startswith(spec.get("hooded", ()))]:
        for vertex in parts[name].data.vertices if hood else ():
            if (spec["hood"][0] * half[0] < vertex.co.x and
                    abs(vertex.co.y) < 0.7 * half[1]):
                vertex.co = hood(vertex.co)


def sun_direction():
    """Towards the sun in frame 0: north west, which is up and left."""
    side = math.sin(SUN_TILT) / math.sqrt(2.0)
    return Vector((-side, side, math.cos(SUN_TILT)))


def build_sky():
    """A sky with a dark horizon, a low bright band, a soft box around the sun
    and a long cloud. The bands are what make the paint read as lacquer.
    Returns the mapping node that turns it."""
    world = bpy.data.worlds.new("sky")
    world.use_nodes = True
    tree = world.node_tree
    tree.nodes.clear()

    def node(kind, **settings):
        made = tree.nodes.new(kind)
        for key, value in settings.items():
            setattr(made, key, value)
        return made

    def ramp(source, stops):
        made = node("ShaderNodeValToRGB")
        elements = made.color_ramp.elements
        while len(elements) < len(stops):
            elements.new(0.5)
        for element, (place, colour) in zip(elements, stops):
            element.position = place
            element.color = (*colour, 1.0)
        tree.links.new(source, made.inputs["Fac"])
        return made.outputs["Color"]

    def dot(vector, towards):
        made = node("ShaderNodeVectorMath", operation="DOT_PRODUCT")
        tree.links.new(vector, made.inputs[0])
        made.inputs[1].default_value = towards
        return made.outputs["Value"]

    def add(a, b):
        made = node("ShaderNodeVectorMath", operation="ADD")
        tree.links.new(a, made.inputs[0])
        tree.links.new(b, made.inputs[1])
        return made.outputs["Vector"]

    coordinates = node("ShaderNodeTexCoord")
    mapping = node("ShaderNodeMapping", vector_type="POINT")
    tree.links.new(coordinates.outputs["Generated"], mapping.inputs["Vector"])
    turned = mapping.outputs["Vector"]
    split = node("ShaderNodeSeparateXYZ")
    tree.links.new(turned, split.inputs["Vector"])
    sky = ramp(split.outputs["Z"], (
        (0.0, (0.02, 0.017, 0.014)), (0.10, (0.035, 0.035, 0.042)),
        (0.18, (0.5, 0.52, 0.56)), (0.42, (0.05, 0.08, 0.16)),
        (0.70, (0.11, 0.17, 0.33)), (1.0, (0.17, 0.24, 0.39))))
    soft = ramp(dot(turned, sun_direction()), (
        (0.0, (0.0, 0.0, 0.0)), (0.88, (0.0, 0.0, 0.0)),
        (0.965, (1.6, 1.5, 1.3)), (1.0, (3.4, 3.1, 2.7))))
    cloud = ramp(dot(turned, Vector((-0.69, 0.69, -0.22)).normalized()), (
        (0.0, (0.0, 0.0, 0.0)), (0.04, (0.55, 0.57, 0.62)),
        (0.12, (0.45, 0.47, 0.52)), (0.2, (0.0, 0.0, 0.0))))
    background = node("ShaderNodeBackground")
    tree.links.new(add(add(sky, cloud), soft), background.inputs["Color"])
    output = node("ShaderNodeOutputWorld")
    tree.links.new(background.outputs["Background"], output.inputs["Surface"])
    bpy.context.scene.world = world
    return mapping


class Studio:
    """The camera, the sun and the sky, around one vehicle in one state."""

    def __init__(self, name, spec, level):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        self.scene = scene = bpy.context.scene
        self.parts = load_car(spec, name)
        dress(self.parts, spec, level)

        camera = bpy.data.cameras.new("top")
        camera.type = "ORTHO"
        self.camera = camera
        top = bpy.data.objects.new("top", camera)
        top.location = (0.0, 0.0, 30.0)
        scene.collection.objects.link(top)
        scene.camera = top

        lamp = bpy.data.lights.new("sun", "SUN")
        lamp.energy = 3.4
        lamp.angle = math.radians(12.0)
        lamp.color = (1.0, 0.95, 0.86)
        self.sun = bpy.data.objects.new("sun", lamp)
        scene.collection.objects.link(self.sun)
        self.sun.rotation_mode = "QUATERNION"

        scene.render.engine = "CYCLES"
        scene.cycles.use_denoising = False
        scene.cycles.seed = 0
        scene.cycles.filter_width = 1.2
        scene.render.film_transparent = True
        scene.render.use_persistent_data = True
        scene.render.image_settings.file_format = "PNG"
        scene.render.image_settings.color_mode = "RGBA"
        scene.view_settings.view_transform = "Standard"
        self.mapping = build_sky()

    def turn(self, frame):
        """Turns the sun and sky counter clockwise by the frame's heading."""
        angle = frame * 2.0 * math.pi / FRAMES
        towards = sun_direction()
        towards.rotate(Matrix.Rotation(angle, 3, "Z"))
        self.sun.rotation_quaternion = towards.to_track_quat("Z", "Y")
        # The mapping turns the lookup direction, so it goes the other way.
        self.mapping.inputs["Rotation"].default_value = (0.0, 0.0, -angle)

    def colour(self, value):
        for ob in self.parts.values():
            for slot in ob.data.materials:
                node = slot.node_tree.nodes.get("colour")
                if node:
                    node.outputs["Color"].default_value = (*value, 1.0)

    def frame(self, cell, width, samples, path):
        """Renders a cell of cell px, width texels across."""
        render = self.scene.render
        self.camera.ortho_scale = cell[0] / METRE
        render.resolution_x = width
        render.resolution_y = round(width * cell[1] / cell[0])
        render.filepath = path
        self.scene.cycles.samples = samples
        bpy.ops.render.render(write_still=True)
        return read_image(path)

    def cast_shadow(self):
        """Keeps only the shadow: the body is unseen over a catching floor."""
        for ob in self.parts.values():
            ob.visible_camera = False
        bpy.ops.mesh.primitive_plane_add(size=60.0)
        bpy.context.object.is_shadow_catcher = True


def read_image(path):
    """A PNG as (width, height, top-down RGBA bytes)."""
    image = bpy.data.images.load(path)
    width, height = image.size
    pixels = array.array("f", bytes(16 * width * height))
    image.pixels.foreach_get(pixels)
    bpy.data.images.remove(image)
    data = bytes(int(v * 255.0 + 0.5) for v in pixels)
    stride = 4 * width
    return width, height, b"".join(
        data[y * stride:(y + 1) * stride] for y in range(height - 1, -1, -1))


def write_png(path, image):
    width, height, data = image

    def chunk(kind, body):
        return (struct.pack(">I", len(body)) + kind + body +
                struct.pack(">I", zlib.crc32(kind + body)))

    header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    raw = b"".join(b"\0" + data[y * 4 * width:(y + 1) * 4 * width]
                   for y in range(height))
    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) +
                  chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


LINEAR = [v / 255.0 / 12.92 if v <= 10 else
          ((v / 255.0 + 0.055) / 1.055) ** 2.4 for v in range(256)]


def encode(value):
    value = min(max(value, 0.0), 1.0)
    value = (value * 12.92 if value <= 0.0031308
             else 1.055 * value ** (1.0 / 2.4) - 0.055)
    return int(value * 255.0 + 0.5)


ENCODE = bytes(encode(i / 4095.0) for i in range(4096))


def split_paint(black, white):
    """What the paint's colour adds: white paint minus black, linear."""
    width, height, base = black
    out = bytearray(white[2])
    for i in range(0, len(out), 4):
        for c in range(i, i + 3):
            added = LINEAR[out[c]] - LINEAR[base[c]]
            out[c] = ENCODE[int(added * 4095.0)] if added > 0.0 else 0
    return width, height, bytes(out)


def tint(base, paint_layer, colour):
    """The picture in a paint colour, given in linear light. A game does the
    same when it loads an atlas."""
    width, height, data = base
    out = bytearray(data)
    added = paint_layer[2]
    for i in range(0, len(out), 4):
        if out[i + 3]:
            for c in range(3):
                light = LINEAR[out[i + c]] + colour[c] * LINEAR[added[i + c]]
                out[i + c] = ENCODE[min(int(light * 4095.0), 4095)]
    return width, height, bytes(out)


def soften(image):
    """A shadow cell, lightened and cleared of the faint sky occlusion that
    would otherwise show the cell's rectangle."""
    width, height, data = image
    out = bytearray(data)
    for i in range(3, len(out), 4):
        out[i - 3:i] = b"\0\0\0"
        out[i] = int(max(0.0, out[i] - SHADOW_FLOOR) * 255.0 /
                     (255.0 - SHADOW_FLOOR) * SHADOW_STRENGTH + 0.5)
    edge = [out[4 * (y * width + x) + 3] for y in range(height)
            for x in range(width)
            if x in (0, width - 1) or y in (0, height - 1)]
    if max(edge) > 2:
        print("WARNING shadow reaches the cell border: alpha", max(edge))
    return width, height, bytes(out)


def atlas(cells):
    width, height = cells[0][0], cells[0][1]
    rows = []
    for first in range(0, FRAMES, 8):
        for y in range(height):
            rows += [c[2][y * 4 * width:(y + 1) * 4 * width]
                     for c in cells[first:first + 8]]
    return width * 8, height * 8, b"".join(rows)


def lit(name, colour):
    """A lamp that shines: white hot in the middle and of its colour around."""
    made = bpy.data.materials.new(name)
    made.use_nodes = True
    tree = made.node_tree
    tree.nodes.clear()
    facing = tree.nodes.new("ShaderNodeLayerWeight")
    facing.inputs["Blend"].default_value = 0.5
    shine = tree.nodes.new("ShaderNodeEmission")
    hot = tuple(0.25 * c + 0.75 for c in colour)
    tree.links.new(blend(tree, rise(tree, facing.outputs["Facing"], 0.08, 0.5),
                         hot, colour), shine.inputs["Color"])
    output = tree.nodes.new("ShaderNodeOutputMaterial")
    tree.links.new(shine.outputs["Emission"], output.inputs["Surface"])
    return made


def glow(image, cell, lamps):
    """Puts a soft glow under the lamps of a cell, which are (x, y, radius,
    colour) in metres. It ends inside the cell."""
    width, height, data = image
    out = bytearray(data)
    scale = cell[0] / METRE / width
    halos = []
    for x, y, radius, colour in lamps:
        room = min(cell[0] / METRE / 2.0 - abs(x),
                   cell[1] / METRE / 2.0 - abs(y)) - 2.0 * scale
        halos.append((x, y, radius, min(GLOW_REACH * radius, room), colour))
    for i in range(width * height):
        x = (i % width + 0.5 - width / 2.0) * scale
        y = (height / 2.0 - 0.5 - i // width) * scale
        rest, light = 1.0, [0.0, 0.0, 0.0]
        for cx, cy, radius, reach, colour in halos:
            away = (math.hypot(x - cx, y - cy) - radius) / (reach - radius)
            if away < 1.0:
                alpha = GLOW * (1.0 - max(away, 0.0)) ** 2
                rest *= 1.0 - alpha
                light = [a + alpha * c for a, c in zip(light, colour)]
        if rest == 1.0:
            continue
        over = data[4 * i + 3] / 255.0
        total = sum(light) and 1.0 - rest
        alpha = over + total * (1.0 - over)
        peak = max(light)
        for c in range(3):
            under = encode(light[c] / peak)
            out[4 * i + c] = int((data[4 * i + c] * over + under * total *
                                  (1.0 - over)) / alpha + 0.5)
        out[4 * i + 3] = int(alpha * 255.0 + 0.5)
    return width, height, bytes(out)


def light_cells(name, spec, width, samples, scratch):
    """The cells with the left lamps lit and with the right ones."""
    studio = Studio(name, spec, 0)
    unseen = bpy.data.materials.new("unseen")
    unseen.use_nodes = True
    tree = unseen.node_tree
    tree.nodes.clear()
    tree.links.new(tree.nodes.new("ShaderNodeHoldout").outputs["Holdout"],
                   tree.nodes.new("ShaderNodeOutputMaterial").inputs["Surface"])
    for ob in studio.parts.values():
        ob.data.materials.clear()
        ob.data.materials.append(unseen)
    for part, colour in spec["lights"]:
        studio.parts[part].data.materials.append(lit(part + "_lit", colour))
    cells = []
    for side in (1.0, -1.0):
        lamps = []
        for part, colour in spec["lights"]:
            data = studio.parts[part].data
            for face in data.polygons:
                face.material_index = 1 if face.center.y * side > 0.0 else 0
            mesh = bmesh.new()
            mesh.from_mesh(data)
            for piece in islands(mesh):
                xs, ys = ([v.co[axis] for v in piece] for axis in (0, 1))
                x, y = (min(xs) + max(xs)) / 2.0, (min(ys) + max(ys)) / 2.0
                if y * side > 0.0:
                    lamps.append((x, y, (max(xs) - min(xs)) / 2.0, colour))
            mesh.free()
        cells.append(glow(studio.frame(spec["cell"], width, samples, scratch),
                          spec["cell"], lamps))
    return cells


def arguments():
    given = sys.argv[sys.argv.index("--") + 1:]
    options = dict(zip(given[1::2], given[2::2]))
    frames = options.get("--frames")
    options["--frames"] = ([int(f) for f in frames.split(",")] if frames
                           else list(range(FRAMES)))
    return given[0], options


def main():
    name, options = arguments()
    spec = FLEET[name]
    frames = options["--frames"]
    preview = options.get("--preview")
    whole = frames == list(range(FRAMES))
    if not preview and not whole:
        sys.exit("an atlas needs all 64 frames; use --preview")
    states = options.get("--states", ",".join(STATES)).split(",")
    width = int(options.get("--width", round(spec["cell"][0] * TEXELS)))
    samples = int(options.get("--samples", 160))
    out = os.path.abspath(preview or os.path.join(HERE, "atlas"))
    os.makedirs(out, exist_ok=True)
    with tempfile.TemporaryDirectory() as temporary:
        scratch = os.path.join(temporary, "frame.png")
        if "--lights" in options:
            # The sun does not reach these, so every heading is the same.
            for side, cell in zip("ab", light_cells(name, spec, width, samples,
                                                    scratch)):
                write_png(os.path.join(options["--lights"], "%s_lights_%s.png" %
                                       (name, side)), atlas([cell] * FRAMES))
            return
        for state in [s for s in states if s]:
            studio = Studio(name, spec, STATES.index(state))
            bases, layers = [], []
            for frame in frames:
                studio.turn(frame)
                both = []
                for value in ((0.0, 0.0, 0.0), (1.0, 1.0, 1.0)):
                    studio.colour(value)
                    both.append(studio.frame(spec["cell"], width, samples,
                                             scratch))
                layer = split_paint(*both)
                if preview:
                    write_png(os.path.join(out, "%s_%s_%02d.png" %
                                           (name, state, frame)),
                              tint(both[0], layer, spec["paint"]))
                bases.append(both[0])
                layers.append(layer)
            if not preview:
                stem = os.path.join(out, "%s_%s" % (name, state))
                write_png(stem + ".png", atlas(bases))
                write_png(stem + "_paint.png", atlas(layers))
        if options.get("--shadow", "1") == "1":
            studio = Studio(name, spec, 0)
            studio.cast_shadow()
            cells = []
            size = round(spec["shadow"][0] * SHADOW_TEXELS)
            for frame in frames:
                studio.turn(frame)
                cells.append(soften(studio.frame(spec["shadow"], size, 64,
                                                 scratch)))
                if preview:
                    write_png(os.path.join(out, "%s_shadow_%02d.png" %
                                           (name, frame)), cells[-1])
            if not preview:
                write_png(os.path.join(out, name + "_shadow.png"),
                          atlas(cells))


main()
