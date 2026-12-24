"""Renders a vehicle of the fleet, modelled in art/vehicles/<name>.sculta and
exported from Sculta to <name>.obj beside it.

    blender -b --factory-startup -P art/render_vehicle.py -- <name>
        [--states intact,dented,wrecked] [--shadow 1] [--frames 0,16]
        [--width 1024] [--preview DIR]

Every vehicle faces +x. Frame i is the world heading i * 5.625 degrees,
clockwise on screen from east, so only the sun and the sky turn, counter
clockwise by that angle. An atlas is 8 x 8 cells by rows, straight alpha.

With all 64 frames, art/atlas/ gets <name>_<state>.png (rendered with black
paint), <name>_<state>_paint.png (what the paint's colour adds, in linear
light) and <name>_shadow.png. The colour of a pixel is, in linear light,
base + colour * paint; see tint(). With --preview only tinted frames are
written, to DIR.

Damage is warped into the model here, by zones: front and rear are beyond
|x| = 0.75 m, left and right are the middle, split at y = 0. It dies out at
those cuts, so a game may take each zone from another state's atlas.

Needs Blender 4.3 or newer (Cycles). No numpy.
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
CUT = 0.338                         # of the half length: the middle zone
SUN_TILT = math.radians(40.0)       # from straight overhead
STATES = ("intact", "dented", "wrecked")

# name: collider (px), cell (px), the model's body (m), default paint (linear)
FLEET = {
    "sedan": {"collider": (40, 15), "cell": (48, 24), "model": (4.46, 1.69),
              "paint": (0.72, 0.006, 0.004), "shadow": (72, 48)},
    "police": {"collider": (42, 16), "cell": (51, 25.5),
               "model": (4.667, 1.778), "paint": (0.006, 0.014, 0.06),
               "shadow": (78, 52),
               "lettering": [("black", "911", -0.6, 0.46),
                             ("white", "POLICE", 1.6, 0.34),
                             ("white", "POLICE", -1.98, 0.27)]},
    "pickup": {"collider": (48, 17), "cell": (57, 28.5),
               "model": (5.333, 1.889), "paint": (0.62, 0.33, 0.004),
               "shadow": (90, 60)},
    "ambulance": {"collider": (50, 19), "cell": (60, 30),
                  "model": (5.556, 2.111), "paint": (0.78, 0.79, 0.8),
                  "shadow": (99, 66), "hood": (0.62, 0.92), "boxy": True,
                  "lettering": [("black", "AMBULANCE", 0.45, 0.2)]},
}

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
}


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


def make(name, damaged, flat=None):
    prefix = name.split("_")[0]
    label = name + ("_hurt" if damaged else "")
    if prefix == "paint":
        return paint(label, damaged, flat)
    if prefix == "glass":
        return glass(label, damaged)
    values = MATERIALS.get(name, MATERIALS.get(prefix))
    if damaged and prefix in ("lamp", "tail", "amber", "beacon"):
        values = ((0.02, 0.02, 0.02), 0.2, 0.7, 0.0, 0.0)   # smashed
    return material(label, *values)


def lettering(parts, items):
    """Lays (material, text, x, height) across the body, read from behind."""
    under = [ob.data for name, ob in parts.items()
             if name.split("_")[0] in ("paint", "white", "orange")]
    points, faces = [], []
    for data in under:
        offset = len(points)
        points += [v.co.copy() for v in data.vertices]
        faces += [[offset + i for i in f.vertices] for f in data.polygons]
    body = BVHTree.FromPolygons(points, faces)
    for index, (colour, text, x, height) in enumerate(items):
        curve = bpy.data.curves.new("text", "FONT")
        curve.body = text
        curve.size = height / 0.72      # the cap height of Blender's font
        curve.offset = height * 0.02    # bolder, to survive at game size
        curve.align_x = curve.align_y = "CENTER"
        flat = bpy.data.objects.new("flat", curve)
        bpy.context.scene.collection.objects.link(flat)
        mesh = bmesh.new()
        mesh.from_mesh(bpy.data.meshes.new_from_object(
            flat.evaluated_get(bpy.context.evaluated_depsgraph_get())))
        bpy.data.objects.remove(flat)
        bmesh.ops.triangulate(mesh, faces=mesh.faces)
        bmesh.ops.subdivide_edges(mesh, edges=mesh.edges, cuts=3,
                                  use_grid_fill=True)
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
         "trim_antenna", "lamp", "beacon", "chrome", "cabin_wheel", "cabin_screen")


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


def pop_hood(mesh, half, span):
    """A wrecked hood springs open and askew over a dark engine bay."""
    faces = [f for f in mesh.faces
             if span[0] * half[0] < f.calc_center_median().x < span[1] * half[0]
             and abs(f.calc_center_median().y) < 0.68 * half[1]]
    if not faces:
        return
    hood = bmesh.ops.duplicate(mesh, geom=faces)["geom"]
    verts = [g for g in hood if isinstance(g, bmesh.types.BMVert)]
    hinge = Vector((span[0] * half[0], 0.0, max(v.co.z for v in verts)))
    lift = (Matrix.Rotation(math.radians(9.0), 3, "Z") @
            Matrix.Rotation(math.radians(-20.0), 3, "Y"))
    for vertex in verts:
        vertex.co = (lift @ (vertex.co - hinge) + hinge +
                     Vector((-0.05, 0.05, 0.05)))
    for face in faces:
        face.material_index = 2


def torn_off(part, centre, half, level):
    """Whether a small piece at a point has been knocked off."""
    if level == 0:
        return False
    weight = zones(centre, half)
    w = max(weight.values())
    if part.startswith(("chrome_projectors", "lamp", "amber", "beacon")):
        chance = 0.35 if level == 1 else 0.8
    elif "mirrors" in part or "handles" in part or "wipers" in part:
        chance = 0.0 if level == 1 else 0.9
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
    for name, ob in parts.items():
        data = ob.data
        data.materials.clear()
        data.materials.append(make(name, False))
        if level:
            # Glass only breaks in a wreck.
            data.materials.append(make(name, name != "glass" or level == 2,
                                       half if spec.get("boxy") else None))
            data.materials.append(material("engine", (0.006, 0.006, 0.007),
                                           0.4, 0.6, 0.0, 0.0))
        mesh = bmesh.new()
        mesh.from_mesh(data)
        if level:
            for _ in range(5):
                long = [e for e in mesh.edges if e.calc_length() > 0.09]
                bmesh.ops.subdivide_edges(mesh, edges=long, cuts=1,
                                          use_grid_fill=True)
            gone = []
            for piece in islands(mesh):
                centre = sum((v.co for v in piece), Vector()) / len(piece)
                if torn_off(name, centre, half, level):
                    gone += piece
            bmesh.ops.delete(mesh, geom=gone, context="VERTS")
            for face in mesh.faces:
                weight = zones(face.calc_center_median(), half)
                hit = max(weight.values())
                face.material_index = 1 if hit > (0.6 if level == 1
                                                  else 0.25) else 0
            if name.startswith(RIGID):
                for piece in islands(mesh):
                    shift(piece, name, half, level)
            else:
                for vertex in mesh.verts:
                    vertex.co = warp(vertex.co.copy(), half, level)
                if name == "paint_body" and level == 2:
                    pop_hood(mesh, half, spec.get("hood", (0.52, 0.88)))
        mesh.to_mesh(data)
        mesh.free()
        if level:
            # A damaged mesh keeps tilted normals, which show as a pattern on
            # flat panels, so build it again from its bare geometry.
            data = rebuilt(ob)
        data.shade_smooth()
        data.set_sharp_from_angle(angle=math.radians(50.0))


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
    out = os.path.abspath(preview or os.path.join(HERE, "atlas"))
    os.makedirs(out, exist_ok=True)
    with tempfile.TemporaryDirectory() as temporary:
        scratch = os.path.join(temporary, "frame.png")
        for state in [s for s in states if s]:
            studio = Studio(name, spec, STATES.index(state))
            bases, layers = [], []
            for frame in frames:
                studio.turn(frame)
                both = []
                for value in ((0.0, 0.0, 0.0), (1.0, 1.0, 1.0)):
                    studio.colour(value)
                    both.append(studio.frame(spec["cell"], width, 160,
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
