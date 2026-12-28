"""Renders the studio's signature, assets/ui/algaves.png, shown under the logo
in the main menu (DESIGN.md "Logo"): ivory lettering with a rounded face, on a
dark rim so that it reads over the game at about 17 px high.

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_signature.py -- [OUT]

Needs Blender 4.3 and the URW C059 bold italic font (fonts-urw-base35).
"""

import math
import os
import sys

import bpy

FONT = "/usr/share/fonts/opentype/urw-base35/C059-BdIta.otf"
WIDE, HIGH = 600, 100
STRETCH = 1.38                          # about six times as wide as high


def material(name, colour, rough):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    shader = mat.node_tree.nodes["Principled BSDF"]
    shader.inputs["Base Color"].default_value = (*colour, 1.0)
    shader.inputs["Roughness"].default_value = rough
    return mat


def word(text, size, at, mat, depth, extrude, bevel):
    curve = bpy.data.curves.new(text, "FONT")
    curve.body, curve.size = text, size
    curve.font = bpy.data.fonts.load(FONT, check_existing=True)
    curve.extrude, curve.bevel_depth = extrude, bevel
    curve.bevel_resolution = 4
    curve.materials.append(mat)
    item = bpy.data.objects.new(text, curve)
    curve.space_character = 1.12          # apart, to read when small
    item.location = (at[0], at[1], depth)
    item.scale.x = STRETCH
    bpy.context.scene.collection.objects.link(item)
    return item


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    out = os.path.abspath(args[0] if args else os.path.join(
        os.path.dirname(os.path.abspath(__file__)), "..", "assets", "ui",
        "algaves.png"))
    for item in list(bpy.data.objects):
        bpy.data.objects.remove(item)
    scene = bpy.context.scene
    ivory = material("ivory", (0.93, 0.80, 0.52), 0.18)
    dark = material("rim", (0.022, 0.008, 0.006), 0.35)
    name = word("Algaves", 1.0, (0, 0), ivory, 0.0, 0.05, 0.010)
    bpy.context.view_layer.update()
    sign = (max(v[0] for v in name.bound_box) * STRETCH + 0.07, 0.27)
    word("\u2122", 0.62, sign, ivory, 0.0, 0.05, 0.006)
    # The rim: dark copies set off all round, as an offset outline folds over.
    for i in range(24):
        a = 2 * math.pi * i / 24
        for text, size, (x, y) in (("Algaves", 1.0, (0, 0)),
                                   ("\u2122", 0.62, sign)):
            word(text, size, (x + 0.05 * math.cos(a), y + 0.05 * math.sin(a)),
                 dark, -0.14 - 0.001 * i, 0.02, 0.0)
    bpy.context.view_layer.update()
    corners = [item.matrix_world @ __import__("mathutils").Vector(v)
               for item in scene.collection.objects for v in item.bound_box]
    left, right = (f(c.x for c in corners) for f in (min, max))
    low, top = (f(c.y for c in corners) for f in (min, max))
    camera = bpy.data.cameras.new("camera")
    camera.type = "ORTHO"
    camera.ortho_scale = max(right - left, (top - low) * WIDE / HIGH) * 1.01
    eye = bpy.data.objects.new("camera", camera)
    eye.location = ((left + right) / 2, (low + top) / 2, 10)
    scene.collection.objects.link(eye)
    scene.camera = eye
    for turn, tilt, power in ((-35, -40, 3.2), (50, 25, 0.8)):  # upper left
        sun = bpy.data.lights.new("sun", "SUN")
        sun.energy = power
        lamp = bpy.data.objects.new("sun", sun)
        lamp.rotation_euler = (math.radians(tilt), math.radians(turn), 0)
        scene.collection.objects.link(lamp)
    scene.world = bpy.data.worlds.new("sky")
    scene.world.use_nodes = True
    back = scene.world.node_tree.nodes["Background"]
    back.inputs["Color"].default_value = (0.55, 0.62, 0.75, 1.0)
    back.inputs["Strength"].default_value = 0.45
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 256
    scene.cycles.use_denoising = False
    scene.render.film_transparent = True
    scene.view_settings.view_transform = "Standard"
    scene.render.resolution_x, scene.render.resolution_y = WIDE, HIGH
    scene.render.image_settings.color_mode = "RGBA"
    scene.render.filepath = out
    bpy.ops.render.render(write_still=True)


main()
