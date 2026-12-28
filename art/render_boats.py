"""Renders the boats, the ships and the port crane, modelled in art/boats/
(DESIGN.md "Boats").

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_boats.py -- NAME [--out DIR] [--samples N]
        [--parts colour,shadow] [--preview 0,8,...]

Writes NAME.png and NAME_shadow.png to DIR (assets/sprites/ by default), and
NAME_<paint>.png at half size for each of its other paints. Every boat faces
+x. As in render_vehicle.py, whose light and materials it uses, only the sun
and the sky turn: cell i is the heading i * 360 / headings degrees clockwise of
east, row by row, 8 to a row. With --preview only those cells are written, as
NAME_<cell>.png.

Needs Blender 4.3 (Cycles) and, for the lettering, render_vehicle.py's
SIGN_FONT. No numpy. Set TMPDIR to choose where the
working pictures go.
"""

import math
import os
import sys
import tempfile
import zlib

import bmesh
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


vehicle = functions_of("render_vehicle.py")
METRE = vehicle["METRE"]
material, math_node = vehicle["material"], vehicle["math_node"]
grain, rise, blend = vehicle["grain"], vehicle["rise"], vehicle["blend"]
surface_of = vehicle["surface_of"]
LINEAR, ENCODE = vehicle["LINEAR"], vehicle["ENCODE"]

# cell and shadow: what a cell covers, world px. texels and shade: texels per
# px of each. headings: 32, or as many as the vehicles' for the player's.
# paint: linear light. paints: other colours. signs: material, text, middle
# (x, y, z in metres), height, widest and turn in degrees.
SMALL = {"cell": (54, 24), "shadow": (72, 56), "texels": 4.0, "shade": 1.0,
         "headings": 32}
BOATS = {
    "boat_speed": {**SMALL, "paint": (0.0, 0.36, 0.42),
                   "paints": {"yellow": (0.9, 0.5, 0.03),
                              "navy": (0.012, 0.035, 0.14)}},
    "boat_launch": {**SMALL},
    "boat_fishing": {**SMALL, "shadow": (96, 80), "paint": (0.02, 0.13, 0.34),
                     "paints": {"red": (0.45, 0.035, 0.015),
                                "green": (0.015, 0.17, 0.08)}},
    "boat_sail": {**SMALL, "shadow": (124, 108),
                  "paint": (0.72, 0.75, 0.7)},
    "boat_ski": {**SMALL, "cell": (36, 16), "shadow": (48, 36),
                 "paint": (0.85, 0.2, 0.006),
                 "paints": {"lime": (0.3, 0.55, 0.015),
                            "blue": (0.01, 0.16, 0.5)}},
    "boat_pizza": {**SMALL, "shadow": (84, 68), "headings": 64,
                   "paint": (0.85, 0.014, 0.006),
                   "signs": [("signred", "PIZZA", (0.62, 0.0, 1.69), 0.24, 1.2,
                              -90),
                             ("signred", "'N' CHEESE", (1.5, 0.0, 0.945), 0.18,
                              0.86, -90)]},
    "boat_trawler": {**SMALL, "cell": (148, 66), "shadow": (264, 184),
                     "texels": 2.0, "shade": 0.5, "paint": (0.012, 0.2, 0.2),
                     "signs": [("signwhite", "LA GAMBA", (3.45, 0, 4.5), 0.5,
                                2.5, -90)]},
    "boat_patrol": {**SMALL, "cell": (92, 36), "shadow": (132, 80),
                    "texels": 3.2,
                    "signs": [("signnavy", "PATROL", (2.35, 0, 1.53), 0.38,
                               1.35, -90)]},
    "boat_cutter": {**SMALL, "cell": (172, 50), "shadow": (252, 144),
                    "texels": 2.0, "shade": 0.5,
                    "signs": [("signnavy", "PATROL", (4.95, 0, 2.55), 0.58,
                               2.45, -90)]},
    # These stand still, turned by the level by 14 degrees at most from east or
    # from west, so two headings are enough.
    "ship_cargo": {"cell": (200, 65), "shadow": (288, 152), "texels": 3.2,
                   "shade": 1.0, "turns": (0, 32),
                   "signs": [("signwhite", "FLOUR", (-3.95, 0, 8.09), 0.75,
                              2.8, 3),
                             ("signwhite", "TOMATO", (1.3, -1.75, 6.34), 0.7,
                              3.0, -2)]},
    "ship_ferry": {"cell": (160, 60), "shadow": (240, 144), "texels": 3.2,
                   "shade": 1.0, "turns": (0, 32),
                   "paint": (0.5, 0.02, 0.012),
                   "signs": [("signred", "EL TIRAMISU", (4.7, 0, 6.3), 0.62,
                              3.1, -90)],
                   "cargo": [("hatchback", -5.0, 1.8, 0, (0.3, 0.62, 0.36)),
                             ("suv", -3.4, -1.8, 0, (0.42, 0.1, 0.03)),
                             ("delivery_a", -1.95, 0.0, 0,
                              (0.85, 0.014, 0.006))]},
    # The same from both ends, so one heading. It stands over the traffic.
    "crane": {"cell": (64, 256), "shadow": (240, 384), "texels": 3.0,
              "shade": 1.0, "turns": (0,)},
}

# base colour (linear), metallic, roughness, clear coat, glow.
MATERIALS = {
    "gel": ((0.86, 0.74, 0.52), 0.0, 0.16, 1.0, 0.0),
    "white": ((0.8, 0.8, 0.77), 0.0, 0.18, 1.0, 0.0),
    "red": ((0.62, 0.012, 0.008), 0.0, 0.18, 1.0, 0.0),
    "chilli": ((0.72, 0.012, 0.004), 0.0, 0.14, 1.0, 0.0),
    "vinyl": ((0.8, 0.68, 0.48), 0.0, 0.45, 0.25, 0.0),
    "vinylred": ((0.42, 0.012, 0.01), 0.0, 0.45, 0.25, 0.0),
    "web": ((0.02, 0.02, 0.024), 0.0, 0.7, 0.0, 0.0),
    "rope": ((0.7, 0.55, 0.32), 0.0, 0.8, 0.0, 0.0),
    "sail": ((0.86, 0.8, 0.66), 0.0, 0.8, 0.0, 0.1),
    "seat": ((0.03, 0.026, 0.024), 0.0, 0.5, 0.2, 0.0),
    "navy": ((0.012, 0.035, 0.13), 0.0, 0.16, 1.0, 0.0),
    "band": ((0.85, 0.19, 0.008), 0.0, 0.18, 1.0, 0.0),
    "tube": ((0.8, 0.17, 0.01), 0.0, 0.4, 0.3, 0.0),
    "signnavy": ((0.012, 0.035, 0.13), 0.0, 0.3, 0.6, 0.0),
    "shrimp": ((0.85, 0.2, 0.09), 0.0, 0.3, 0.7, 0.0),
    "bluelamp": ((0.0, 0.08, 0.9), 0.0, 0.1, 1.0, 0.8),
    "cork": ((0.75, 0.5, 0.2), 0.0, 0.6, 0.2, 0.0),
    "yellow": ((0.85, 0.5, 0.02), 0.0, 0.25, 0.8, 0.0),
    "bluebin": ((0.03, 0.2, 0.42), 0.0, 0.4, 0.3, 0.0),
    "ice": ((0.75, 0.85, 0.9), 0.0, 0.2, 0.8, 0.0),
    "fish": ((0.32, 0.4, 0.48), 0.6, 0.22, 0.8, 0.0),
    "card": ((0.62, 0.42, 0.22), 0.0, 0.75, 0.0, 0.0),
    "redwood": ((0.24, 0.055, 0.014), 0.0, 0.25, 1.0, 0.0),
    # The ships and the crane.
    "redhull": ((0.4, 0.018, 0.02), 0.0, 0.3, 0.6, 0.0),
    "deck": ((0.2, 0.055, 0.035), 0.0, 0.65, 0.0, 0.0),
    "deckgrey": ((0.13, 0.145, 0.16), 0.0, 0.7, 0.0, 0.0),
    "coffee": ((0.17, 0.06, 0.022), 0.0, 0.3, 0.8, 0.0),
    "glasspane": ((0.02, 0.035, 0.05), 0.0, 0.05, 1.0, 0.0),
    "redlamp": ((0.7, 0.01, 0.008), 0.0, 0.1, 1.0, 0.6),
    "walk": ((0.16, 0.17, 0.18), 0.6, 0.6, 0.0, 0.0),
    "signwhite": ((0.86, 0.84, 0.78), 0.0, 0.4, 0.3, 0.0),
    "cast": ((0.66, 0.65, 0.6), 0.0, 0.4, 0.4, 0.0),
    # Containers, in the colours of the "containers" buildings.
    "ctwhite": ((0.8, 0.79, 0.74), 0.0, 0.35, 0.6, 0.0),
    "ctburgundy": ((0.24, 0.012, 0.028), 0.0, 0.35, 0.6, 0.0),
    "ctteal": ((0.0, 0.2, 0.23), 0.0, 0.35, 0.6, 0.0),
    "ctorange": ((0.8, 0.2, 0.012), 0.0, 0.35, 0.6, 0.0),
    "ctgreen": ((0.02, 0.2, 0.07), 0.0, 0.35, 0.6, 0.0),
    "ctbutter": ((0.86, 0.56, 0.17), 0.0, 0.35, 0.6, 0.0),
    "ctnavy": ((0.018, 0.055, 0.2), 0.0, 0.35, 0.6, 0.0),
    "ctcoral": ((0.62, 0.11, 0.055), 0.0, 0.35, 0.6, 0.0),
    "green": ((0.01, 0.45, 0.06), 0.0, 0.12, 1.0, 0.5),
}
# Varnished planks along the boat: two woods, the seam's colour, a plank's
# width in metres, roughness, clear coat.
PLANKS = {
    "mahogany": ((0.36, 0.07, 0.01), (0.2, 0.032, 0.005),
                 (0.7, 0.42, 0.16), 0.2, 0.25, 1.0),
    "teak": ((0.5, 0.29, 0.13), (0.38, 0.2, 0.085),
             (0.06, 0.04, 0.03), 0.17, 0.5, 0.2),
}

# A heap of netting: as the vehicles' GRAINED.
vehicle["GRAINED"]["net"] = ((0.75, 0.17, 0.02), (0.16, 0.03, 0.006),
                             9.0, 0.42, 0.6, 0.8, 0.0, 0.05)


def planks(name, light, dark, seam, width, rough, coat):
    made = material(name, light, 0.0, rough, coat, 0.0)
    tree, shader, where = surface_of(made)
    split = tree.nodes.new("ShaderNodeSeparateXYZ")
    tree.links.new(where, split.inputs[0])
    across = math_node(tree, "ADD", math_node(
        tree, "DIVIDE", split.outputs["Y"], width), 40.5)
    # Each plank has a tone of its own, and the grain runs along it.
    stretch = tree.nodes.new("ShaderNodeCombineXYZ")
    tree.links.new(math_node(tree, "MULTIPLY", split.outputs["X"], 0.35),
                   stretch.inputs["X"])
    tree.links.new(math_node(tree, "MULTIPLY", math_node(
        tree, "FLOOR", across, 0.0), 3.7), stretch.inputs["Y"])
    tone = rise(tree, grain(tree, stretch.outputs[0], 2.0, 3.0, 0.3), 0.3, 0.7)
    colour = blend(tree, tone, light, dark)
    edge = math_node(tree, "ABSOLUTE", math_node(
        tree, "SUBTRACT", math_node(tree, "FRACT", across, 0.0), 0.5), 0.0)
    line = rise(tree, edge, 0.5 - 0.02 / width, 0.5 - 0.008 / width)
    tree.links.new(blend(tree, line, colour, seam),
                   shader.inputs["Base Color"])
    return made


def make(name):
    prefix = name.split("_")[0]
    if prefix == "paint":           # gelcoat: the vehicles' paint, not metallic
        made = vehicle["paint"](name, False)
        _, shader, _ = surface_of(made)
        shader.inputs["Metallic"].default_value = 0.0
        shader.inputs["Roughness"].default_value = 0.16
        return made
    if prefix in PLANKS:
        return planks(name, *PLANKS[prefix])
    if prefix in MATERIALS:
        return material(name, *MATERIALS[prefix])
    return vehicle["make"](name, False)


def load(spec, name):
    parts = {}
    bpy.ops.wm.obj_import(
        filepath=os.path.join(HERE, "boats", name + ".obj"),
        forward_axis="Y", up_axis="Z")
    for ob in list(bpy.context.selected_objects):
        parts[ob.name.split(".")[0]] = ob
    for number, sign in enumerate(spec.get("signs", ())):
        colour, text, at, height, widest, turn = sign
        mesh = vehicle["sign"](text, height, widest, 1.3)
        mesh.transform(Matrix.Translation(at) @ Matrix.Rotation(
            math.radians(turn), 4, "Z"))
        data = bpy.data.meshes.new("sign")
        mesh.to_mesh(data)
        mesh.free()
        ob = bpy.data.objects.new("%s_sign%d" % (colour, number), data)
        bpy.context.scene.collection.objects.link(ob)
        parts[ob.name] = ob
    for number, (file, x, y, turn, colour) in enumerate(
            spec.get("cargo", ())):     # the fleet's own vehicles, on deck
        bpy.ops.wm.obj_import(
            filepath=os.path.join(HERE, "vehicles", file + ".obj"),
            forward_axis="Y", up_axis="Z")
        place = Matrix.Translation((x, y, 1.68)) @ Matrix.Rotation(
            math.radians(turn), 4, "Z")
        for ob in list(bpy.context.selected_objects):
            ob.data.transform(place)
            ob["colour"] = colour
            parts["%s_%d" % (ob.name.split(".")[0], number)] = ob
    return parts


def dress(parts, spec, level):
    for name, ob in parts.items():
        data = ob.data
        data.materials.clear()
        made = make(name)
        if "colour" in ob and name.startswith("paint"):
            node = made.node_tree.nodes["colour"]
            node.name = "fixed"         # so that the ship's paint leaves it
            node.outputs["Color"].default_value = (*ob["colour"], 1.0)
        data.materials.append(made)
        data.shade_smooth()
        data.set_sharp_from_angle(angle=math.radians(50.0))


vehicle["load_car"], vehicle["dress"] = load, dress


def bleed(image, reach=5):
    """Gives the clear texels within reach of visible ones their colour, and
    makes the rest zero, which packs better. The faintest texels, whose own
    colour is mostly rounding, take it too."""
    width, height, data = image
    out = bytearray(data)
    known = bytearray(1 if data[i] > 31 else 0
                      for i in range(3, len(data), 4))
    for i, seen in enumerate(known):
        if not seen:
            out[4 * i:4 * i + 3] = b"\0\0\0"
    for _ in range(reach):
        found = []
        for i, seen in enumerate(known):
            if seen:
                continue
            x, y = i % width, i // width
            near = [j for j, inside in (
                (i - 1, x > 0), (i + 1, x < width - 1), (i - width, y > 0),
                (i + width, y < height - 1)) if inside and known[j]]
            if near:
                found.append((i, [sum(out[4 * j + c] for j in near) //
                                  len(near) for c in range(3)]))
        for i, colour in found:
            out[4 * i:4 * i + 3] = bytes(colour)
            known[i] = 1
    return width, height, bytes(out)


def write_png(path, image):
    """As render_vehicle's, but each row takes the filter that suits it."""
    width, height, data = image
    stride, before = 4 * width, bytes(4 * width)
    rows = []
    for y in range(height):
        row = data[y * stride:(y + 1) * stride]
        left = b"\0\0\0\0" + row[:-4]
        corner = b"\0\0\0\0" + before[:-4]
        tries = [row, bytes((a - b) & 255 for a, b in zip(row, left)),
                 bytes((a - b) & 255 for a, b in zip(row, before)),
                 bytes((a - (b + c >> 1)) & 255
                       for a, b, c in zip(row, left, before)),
                 bytes((a - paeth(b, c, d)) & 255
                       for a, b, c, d in zip(row, left, before, corner))]
        best = min(range(5), key=lambda k: sum(
            v if v < 128 else 256 - v for v in tries[k]))
        rows.append(bytes([best]) + tries[best])
        before = row
    header = (width.to_bytes(4, "big") + height.to_bytes(4, "big") +
              bytes((8, 6, 0, 0, 0)))
    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n")
        for kind, body in ((b"IHDR", header),
                           (b"IDAT", zlib.compress(b"".join(rows), 9)),
                           (b"IEND", b"")):
            out.write(len(body).to_bytes(4, "big") + kind + body +
                      zlib.crc32(kind + body).to_bytes(4, "big"))


def paeth(a, b, c):
    p = b - c
    q = a - c
    d = abs(p + q)
    p, q = abs(p), abs(q)
    return a if p <= q and p <= d else b if q <= d else c


def coarse(image):
    """Colours in steps of 5, off by 2 at most, which does not show and packs
    much better than Cycles' noise."""
    width, height, data = image
    steps = bytes(min(255, (v + 2) // 5 * 5) for v in range(256))
    out = bytearray(data)
    for c in range(3):
        out[c::4] = out[c::4].translate(steps)
    return width, height, bytes(out)


def halved(image):
    """Half the size, the colours weighted by their alpha, in linear light."""
    width, height, data = image
    out = bytearray()
    for y in range(0, height, 2):
        for x in range(0, width, 2):
            four = [4 * ((y + j) * width + x + i)
                    for j in (0, 1) for i in (0, 1)]
            total = sum(data[k + 3] for k in four)
            for c in range(3):
                out.append(ENCODE[int(4095 * sum(
                    LINEAR[data[k + c]] * data[k + 3] for k in four) / total)]
                    if total else 0)
            out.append((total + 2) // 4)
    return width // 2, height // 2, bytes(out)


def atlas(cells):
    width, height = cells[0][:2]
    across = 8 if len(cells) >= 8 else 1
    rows = [c[2][y * 4 * width:(y + 1) * 4 * width]
            for first in range(0, len(cells), across) for y in range(height)
            for c in cells[first:first + across]]
    return width * across, height * (len(cells) // across), b"".join(rows)


def check_margin(name, cell, image):
    width, height, data = image
    edge = max(data[4 * (y * width + x) + 3] for y in range(height)
               for x in range(width)
               if x in (0, width - 1) or y in (0, height - 1))
    if edge > 2:
        sys.exit("%s: cell %d reaches its border, alpha %d" %
                 (name, cell, edge))
    if not any(data[3::4]):
        sys.exit("%s: cell %d is empty" % (name, cell))


def main():
    name, *rest = sys.argv[sys.argv.index("--") + 1:]
    options = dict(zip(rest[::2], rest[1::2]))
    spec = BOATS[name]
    out = os.path.abspath(options.get("--out", os.path.join(
        HERE, "..", "assets", "sprites")))
    samples = int(options.get("--samples", 160))
    wanted = options.get("--parts", "colour,shadow").split(",")
    preview = options.get("--preview")
    turns = spec.get("turns") or [
        i * 64.0 / spec["headings"] for i in range(spec["headings"])]
    cells = ([int(c) for c in preview.split(",")] if preview
             else range(len(turns)))
    os.makedirs(out, exist_ok=True)

    def save(end, images, half=False):
        for cell, image in zip(cells, images):
            check_margin(name + end, cell, image)
        if preview:
            for cell, image in zip(cells, images):
                write_png(os.path.join(out, "%s%s_%02d.png" %
                                       (name, end, cell)), image)
            return
        images = [halved(i) if half else i for i in images]
        write_png(os.path.join(out, name + end + ".png"),
                  atlas([bleed(coarse(i)) for i in images] if end != "_shadow"
                        else images))

    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, "cell.png")
        for part in wanted:
            studio = vehicle["Studio"](name, spec, 0)
            studio.camera.sensor_fit = "HORIZONTAL"
            studio.camera.clip_end = 200.0
            studio.scene.camera.location.z = 100.0
            if part == "shadow":
                studio.cast_shadow()
                images = []
                for cell in cells:
                    studio.turn(turns[cell])
                    images.append(vehicle["soften"](studio.frame(
                        spec["shadow"], round(spec["shadow"][0] *
                                              spec["shade"]), 96, path)))
                save("_shadow", images)
                continue
            paints = {"": spec.get("paint", (0, 0, 0)),
                      **spec.get("paints", {})}
            size = round(spec["cell"][0] * spec["texels"])
            looks = {paint: [] for paint in paints}
            for cell in cells:
                studio.turn(turns[cell])
                if len(paints) == 1:
                    studio.colour(paints[""])
                    looks[""].append(studio.frame(spec["cell"], size, samples,
                                                  path))
                    continue
                both = []
                for value in ((0.0, 0.0, 0.0), (1.0, 1.0, 1.0)):
                    studio.colour(value)
                    both.append(studio.frame(spec["cell"], size, samples,
                                             path))
                layer = vehicle["split_paint"](*both)
                for paint, colour in paints.items():
                    looks[paint].append(vehicle["tint"](both[0], layer,
                                                        colour))
            for paint, images in looks.items():
                save("_" + paint if paint else "", images, bool(paint))


main()
