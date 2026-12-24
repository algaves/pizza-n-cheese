"""Renders the realistic-style props: cone, crate, heavy_crate and boulder.

    blender -b --factory-startup -P art/render_props_real.py -- OUT_DIR [name ...]

Writes OUT_DIR/<name>.png, straight alpha, sized like assets/sprites/<name>.png.
Needs Blender 4.3 (Cycles); no numpy, no downloads. One unit is one world px.
The collider spans 15/16 of the canvas, centred (DESIGN.md "Sprites"). The
bodies turn, so four equal suns light them from the four sides.
"""

import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Vector, noise


def lin(h):
    c = [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return tuple(v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4
                 for v in c) + (1,)


class Mat:
    """A Principled material built from noise over the world position."""

    def __init__(s, name, rough=.85, metal=0):
        s.m = bpy.data.materials.new(name)
        s.m.use_nodes = True
        s.nodes = s.m.node_tree.nodes
        s.bsdf = next(n for n in s.nodes if n.type == "BSDF_PRINCIPLED")
        s.bsdf.inputs["Roughness"].default_value = rough
        s.bsdf.inputs["Metallic"].default_value = metal
        s.pos = s.node("ShaderNodeNewGeometry").outputs["Position"]

    def node(s, kind, **props):
        n = s.nodes.new(kind)
        for key, value in props.items():
            setattr(n, key, value)
        return n

    def set(s, socket, value):
        if isinstance(value, bpy.types.NodeSocket):
            s.m.node_tree.links.new(value, socket)
        else:
            socket.default_value = value

    def mapped(s, scale=(1, 1, 1), off=0):
        n = s.node("ShaderNodeMapping")
        s.set(n.inputs["Vector"], s.pos)
        n.inputs["Scale"].default_value = scale
        n.inputs["Location"].default_value = (off, off * .7, off * .3)
        return n.outputs[0]

    def noise(s, size, detail=4, rough=.55, vec=None, off=0, dist=0):
        n = s.node("ShaderNodeTexNoise")
        s.set(n.inputs["Vector"], vec or s.mapped(off=off))
        n.inputs["Scale"].default_value = 1 / size
        n.inputs["Detail"].default_value = detail
        n.inputs["Roughness"].default_value = rough
        n.inputs["Distortion"].default_value = dist
        return n.outputs["Fac"]

    def ramp(s, fac, a, b, va=0, vb=1):
        n = s.node("ShaderNodeMapRange", clamp=True,
                   interpolation_type="SMOOTHSTEP")
        s.set(n.inputs[0], fac)
        for i, v in zip((1, 2, 3, 4), (a, b, va, vb)):
            n.inputs[i].default_value = v
        return n.outputs[0]

    def math(s, op, a, b=0):
        n = s.node("ShaderNodeMath", operation=op)
        s.set(n.inputs[0], a)
        s.set(n.inputs[1], b)
        return n.outputs[0]

    def mix(s, fac, a, b, blend="MIX"):
        n = s.node("ShaderNodeMix", data_type="RGBA", blend_type=blend)
        s.set(n.inputs[0], fac)
        s.set(n.inputs[6], a)
        s.set(n.inputs[7], b)
        return n.outputs[2]

    def edges(s, radius):
        """1 on the edges of the mesh, where paint and wood wear off."""
        bevel = s.node("ShaderNodeBevel", samples=8)
        bevel.inputs["Radius"].default_value = radius
        true = s.node("ShaderNodeNewGeometry").outputs["True Normal"]
        dot = s.node("ShaderNodeVectorMath", operation="DOT_PRODUCT")
        s.set(dot.inputs[0], bevel.outputs[0])
        s.set(dot.inputs[1], true)
        return s.ramp(dot.outputs["Value"], .8, .99, 1, 0)

    def done(s, color, height=None, strength=1, dist=1, shade=0, reach=2):
        """Wires colour and bump; `shade` darkens the colour in crevices."""
        if shade:
            ao = s.node("ShaderNodeAmbientOcclusion", samples=16)
            ao.inputs["Distance"].default_value = reach
            color = s.mix(s.ramp(ao.outputs["AO"], .35, 1, shade, 0),
                          color, lin("120f0c"))
        s.set(s.bsdf.inputs["Base Color"], color)
        if height is not None:
            bump = s.node("ShaderNodeBump")
            bump.inputs["Strength"].default_value = strength
            bump.inputs["Distance"].default_value = dist
            s.set(bump.inputs["Height"], height)
            s.set(s.bsdf.inputs["Normal"], bump.outputs[0])
        return s.m


def add(bm, mat, loc=(0, 0, 0), rot=0, bevel=0, smooth=False):
    mesh = bpy.data.meshes.new("m")
    bm.to_mesh(mesh)
    bm.free()
    o = bpy.data.objects.new("o", mesh)
    bpy.context.scene.collection.objects.link(o)
    mesh.materials.append(mat)
    o.location = loc
    o.rotation_euler.z = rot
    if bevel:
        b = o.modifiers.new("b", "BEVEL")
        b.width = bevel
        b.segments = 2
    if smooth:
        for p in mesh.polygons:
            p.use_smooth = len(p.vertices) <= 4
    return o


def box(mat, x0, y0, x1, y1, z0, z1, bevel=0, rot=0):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1)
    bmesh.ops.scale(bm, vec=(x1 - x0, y1 - y0, z1 - z0), verts=bm.verts)
    return add(bm, mat, ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2),
               rot, bevel)


def cyl(mat, x, y, z0, z1, r0, r1=None, seg=48, bevel=0, smooth=False):
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=seg, radius1=r0,
                          radius2=r0 if r1 is None else r1, depth=z1 - z0)
    return add(bm, mat, (x, y, (z0 + z1) / 2), bevel=bevel, smooth=smooth)


# ---- cone, 10 px ----------------------------------------------------------

def plastic(name, colour, dirt, rough=.55):
    m = Mat(name, rough)
    c = m.mix(m.ramp(m.noise(2.2, 6, .7, off=len(name)), .5, .72, 0, dirt),
              lin(colour), lin("5a4534"))
    c = m.mix(m.ramp(m.noise(.5, 3, off=4), .62, .72, 0, .25), c,
              lin("d8cdbc"))
    return m.done(c, m.noise(.8, 3), .2, .3, shade=.55, reach=1.2)


def cone():
    """Seen from above the bands read by radius: each is 1.3 px or more."""
    base = plastic("base", "7c3216", .5, .75)
    orange = plastic("orange", "f4641a", .22)
    white = plastic("white", "f1eee4", .2, .4)
    box(base, -5, -5, 5, 5, 0, 1, .45)
    for z0, z1, r0, r1, mat in ((1, 4.5, 4.55, 3.25, orange),
                                (4.5, 8, 3.25, 1.85, white),
                                (8, 11, 1.85, .8, orange)):
        cyl(mat, 0, 0, z0, z1, r0, r1, smooth=True)
    cyl(Mat("hole").done(lin("1c120c")), 0, 0, 11, 11.05, .42)


# ---- wooden crate, 32 px --------------------------------------------------

def wood(name, a, b, scale):
    m = Mat(name, .75)
    v = m.mapped(scale)
    grain = m.noise(1, 7, .65, vec=v, dist=1.2)
    c = m.mix(m.ramp(grain, .35, .65), lin(a), lin(b))
    c = m.mix(m.ramp(m.noise(7, 5, .7, off=2), .45, .72, 0, .55), c,
              lin("6b655a"))  # weathering
    c = m.mix(m.ramp(m.noise(1, 3, vec=v, off=8), .6, .68, 0, .6), c,
              lin("2e2014"))
    wear = m.math("MULTIPLY", m.edges(.8), m.ramp(m.noise(3, 4, off=5),
                                                  .35, .65, .25, .8))
    c = m.mix(wear, c, lin("c4a478"))
    return m.done(c, grain, .9, .8, shade=.7, reach=3)


def iron(name="iron", colour="4b4844"):
    m = Mat(name, .5, .6)
    c = m.mix(m.ramp(m.noise(2.5, 6, .7, off=12), .45, .68, 0, .7),
              lin(colour), lin("5a3820"))
    c = m.mix(m.edges(.3), c, lin("a29d94"))
    return m.done(c, m.noise(1, 3), .25, .5, shade=.5, reach=1.5)


def crate():
    wx = wood("wx", "a98153", "6b492a", (.06, .7, .7))
    wy = wood("wy", "a27d51", "644527", (.7, .06, .7))
    wd = wood("wd", "b28b5c", "73512f", (.35, .35, .7))
    nail = iron()
    box(Mat("dark").done(lin("20160e")), -15.5, -15.5, 15.5, 15.5, 0, 15)
    w = 22 / 5
    for i in range(5):
        box(wy, -11 + i * w + .25, -11, -11 + (i + 1) * w - .25, 11, 14,
            16.4 + random.uniform(-.3, .3), .5)
    box(wd, -14, -2.4, 14, 2.4, 16, 18.8, .6, math.pi / 4)
    for s in (-1, 1):
        box(wx, -16, s * 13.5 - 2.5, 16, s * 13.5 + 2.5, 2, 20, .7)
        box(wy, s * 13.5 - 2.5, -10.8, s * 13.5 + 2.5, 10.8, 2, 19.8, .7)
    for x in (-13.5, 13.5):
        for y in (-13.5, 13.5):
            cyl(nail, x, y, 20, 20.5, .9, bevel=.2)
    for x in (-7.5, 0, 7.5):
        cyl(nail, x, x, 18.8, 19.3, .75, bevel=.2)


# ---- heavy crate, 56 px: painted steel ------------------------------------

def steel(name, paint, rust=1.0):
    """Faded paint: rust blooms, and bare metal on the worn edges."""
    m = Mat(name, .55, .25)
    c = m.mix(m.ramp(m.noise(14, 5, .65, off=len(name) * 5), .42, .66, 0, .55),
              lin(paint), lin("77756c"))
    blot = m.noise(9, 9, .72, off=len(name) * 11 + 3)
    c = m.mix(m.ramp(blot, .56, .66, 0, .75 * rust), c, lin("7c4a2a"))
    c = m.mix(m.ramp(blot, .64, .7, 0, rust), c, lin("46281a"))
    c = m.mix(m.ramp(m.noise(.9, 3, off=31), .63, .7, 0, .55), c,
              lin("3a332c"))
    chip = m.math("MULTIPLY", m.edges(1.0),
                  m.ramp(m.noise(3.5, 6, .7, off=17), .4, .6, .2, 1))
    c = m.mix(chip, c, lin("b9b3a6"))
    h = m.math("ADD", m.math("MULTIPLY", m.noise(1.6, 3), .3),
               m.ramp(blot, .56, .66, 0, .35))
    return m.done(c, h, .8, .8, shade=.65, reach=3.5)


def heavy_crate():
    body = steel("body", "465663")
    frame = steel("frame", "7b8487", .8)
    plate = steel("plate", "b58d38", .7)
    bolt = iron("bolt", "8b8780")
    box(body, -27, -27, 27, 27, 0, 12, .8)
    for s in (-1, 1):
        box(frame, -28, s * 24.5 - 3.5, 28, s * 24.5 + 3.5, 2, 20, 1.1)
        box(frame, s * 24.5 - 3.5, -21, s * 24.5 + 3.5, 21, 2, 19.8, 1.1)
    box(frame, -27.5, -3, 27.5, 3, 11, 16, .9, math.pi / 4)
    box(frame, -27.5, -3, 27.5, 3, 11, 15.8, .9, -math.pi / 4)
    box(plate, -7, -7, 7, 7, 11, 18, 1.1, math.pi / 4)
    for sx in (-1, 1):
        for sy in (-1, 1):
            # corner plate: a triangle over the frame
            bm = bmesh.new()
            pts = ((28, 28), (15, 28), (28, 15))
            face = bm.faces.new([bm.verts.new((sx * x, sy * y, 19.5))
                                 for x, y in pts])
            out = bmesh.ops.extrude_face_region(bm, geom=[face])["geom"]
            bmesh.ops.translate(bm, vec=(0, 0, 2), verts=[
                v for v in out if isinstance(v, bmesh.types.BMVert)])
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
            add(bm, plate, bevel=.6)
            for x, y in ((24.5, 24.5), (19, 25), (25, 19)):
                cyl(bolt, sx * x, sy * y, 21.5, 22.8, 1.6, bevel=.5)
    for s in (-1, 1):
        for t in (-8, 8):
            cyl(bolt, t, s * 24.5, 20, 21.4, 1.6, bevel=.5)
            cyl(bolt, s * 24.5, t, 19.8, 21.2, 1.6, bevel=.5)
    for sx, sy in ((1, 1), (1, -1), (-1, 1), (-1, -1)):
        cyl(bolt, sx * 3.6, sy * 3.6, 18, 19.2, 1.3, bevel=.4)


# ---- boulder, 34 px -------------------------------------------------------

def rock():
    m = Mat("rock", .92)
    c = m.mix(m.ramp(m.noise(13, 6, .62, off=71), .36, .64),
              lin("978d7d"), lin("716b62"))
    c = m.mix(m.ramp(m.noise(8, 7, .7, off=41), .52, .66, 0, .7), c,
              lin("8d7356"))  # earth stains
    c = m.mix(m.ramp(m.noise(1.1, 2, off=7), .55, .7, 0, .6), c,
              lin("4c4842"))
    c = m.mix(m.ramp(m.noise(.9, 1, off=19), .58, .72, 0, .55), c,
              lin("ded6c6"))
    c = m.mix(m.ramp(m.noise(6, 8, .75, off=63), .6, .68, 0, .8), c,
              lin("6a6c48"))  # lichen
    # cracks: cell borders of a warped Voronoi, only in places
    warp = m.node("ShaderNodeTexNoise")
    m.set(warp.inputs["Vector"], m.pos)
    warp.inputs["Scale"].default_value = 1 / 6
    warp.inputs["Detail"].default_value = 5
    shifted = m.node("ShaderNodeVectorMath", operation="MULTIPLY_ADD")
    m.set(shifted.inputs[0], warp.outputs["Color"])
    shifted.inputs[1].default_value = (7, 7, 7)
    m.set(shifted.inputs[2], m.pos)
    cells = m.node("ShaderNodeTexVoronoi", feature="DISTANCE_TO_EDGE")
    m.set(cells.inputs["Vector"], shifted.outputs[0])
    cells.inputs["Scale"].default_value = 1 / 14
    crack = m.math("MULTIPLY",
                   m.ramp(cells.outputs["Distance"], 0, .055, 1, 0),
                   m.ramp(m.noise(15, 2, off=59), .42, .55))
    c = m.mix(crack, c, lin("2c2721"))
    # one tone per broken face, and darker steep sides: round from any angle
    tone = m.node("ShaderNodeAttribute", attribute_name="face").outputs["Fac"]
    c = m.mix(m.ramp(tone, .05, .45, 0, .2), c, lin("bfb4a0"))
    c = m.mix(m.ramp(tone, .55, .95, 0, .2), c, lin("4f4a42"))
    true = m.node("ShaderNodeNewGeometry").outputs["True Normal"]
    up = m.node("ShaderNodeSeparateXYZ")
    m.set(up.inputs[0], true)
    c = m.mix(m.ramp(up.outputs["Z"], .1, 1, .7, 0), c, lin("28231d"))
    h = m.math("ADD", m.math("MULTIPLY", m.noise(2.2, 6, .65), 1.1),
               m.math("MULTIPLY", m.noise(7, 4, off=5), 1.6))
    h = m.math("SUBTRACT", h, m.math("MULTIPLY", crack, 1.2))
    return m.done(c, h, .9, 1.1, shade=.7, reach=5)


def boulder():
    """An octagon 34 px across the flats, as the collider, with soft corners."""
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=7, radius=1)
    planes = []
    for i in range(17):  # flat broken faces on the top
        a = i * 2.39996
        z = .45 + .55 * ((i * .618) % 1)
        r = math.sqrt(1 - z * z)
        planes.append((Vector((r * math.cos(a), r * math.sin(a), z)),
                       random.uniform(.72, .9)))
    tones = [random.random() for _ in planes]
    face = []
    for v in bm.verts:
        p = v.co.normalized()
        tone = .5
        for i, (n, d) in enumerate(planes):
            over = p.dot(n) - d
            if over > 0:
                p = p - n * over
                tone = tones[i]
        face.append(tone)
        a = math.atan2(p.y, p.x)
        flat = (a + math.pi / 8) % (math.pi / 4) - math.pi / 8
        reach = 17 * (.45 + .55 / math.cos(flat))
        lump = noise.fractal(v.co * 1.7, .8, 2.0, 5)
        reach = min(reach * (1 + .035 * lump), 18.0)
        v.co = Vector((p.x * reach, p.y * reach,
                       p.z * 13 * (1 + .09 * lump)))
    # the noise must not pull the four flats inside the collider
    for axis in (0, 1):
        for sign in (-1, 1):
            far = max(v.co[axis] * sign for v in bm.verts)
            for v in bm.verts:
                if v.co[axis] * sign > 0:
                    v.co[axis] *= 17.1 / far
    o = add(bm, rock())
    o.data.attributes.new("face", "FLOAT", "POINT").data.foreach_set(
        "value", face)


# name: builder, collider width, picture size
PROPS = {
    "cone": (cone, 10, 64),
    "crate": (crate, 32, 256),
    "heavy_crate": (heavy_crate, 56, 256),
    "boulder": (boulder, 34, 256),
}


def render(name, out):
    build, collider, size = PROPS[name]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    random.seed(7)
    scene = bpy.context.scene
    build()

    camera = bpy.data.cameras.new("c")
    camera.type = "ORTHO"
    camera.ortho_scale = collider * 16 / 15
    scene.camera = bpy.data.objects.new("c", camera)
    scene.camera.location = (0, 0, 200)
    scene.collection.objects.link(scene.camera)
    for i in range(4):
        sun = bpy.data.lights.new("s", "SUN")
        sun.energy = 1.15
        sun.color = (1, .95, .88)
        sun.angle = math.radians(20)
        o = bpy.data.objects.new("s", sun)
        o.rotation_euler = (math.radians(45), 0, i * math.pi / 2)
        scene.collection.objects.link(o)
    world = scene.world = bpy.data.worlds.new("w")
    world.use_nodes = True
    sky = next(n for n in world.node_tree.nodes if n.type == "BACKGROUND")
    sky.inputs[0].default_value = (.5, .6, .82, 1)
    sky.inputs[1].default_value = .7

    scene.render.engine = "CYCLES"
    scene.cycles.samples = 192
    scene.cycles.seed = 7
    scene.cycles.use_denoising = False
    scene.cycles.filter_width = 1.2
    scene.render.resolution_x = scene.render.resolution_y = size
    scene.render.film_transparent = True
    scene.render.dither_intensity = 0
    scene.view_settings.view_transform = "Standard"
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.render.image_settings.color_depth = "8"
    scene.render.filepath = os.path.join(out, name + ".png")
    bpy.ops.render.render(write_still=True)


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if not args:
        sys.exit("usage: ... -P art/render_props_real.py -- OUT_DIR [name ...]")
    out = os.path.abspath(args[0])
    os.makedirs(out, exist_ok=True)
    for name in args[1:] or PROPS:
        render(name, out)


main()
