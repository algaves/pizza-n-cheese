"""Renders the driver's door of a delivery vehicle, modelled closed in
art/vehicles/<name>_door.sculta and exported to <name>_door.obj beside it.

    blender -b --factory-startup -P art/render_doors.py -- <name>
        [--out assets/sprites] [--states intact,dented,wrecked] [--shadow 1]
        [--headings 0,8] [--openings 3] [--samples 160] [--preview DIR]

An overlay of the vehicle's own picture, with the same sun and sky: the leaf,
and the opening, which covers the closed door painted on the body. Heading h is
frame 2 h of the body. A cell is 12 x 12 px. The openings of a heading are side
by side, four headings a row. The format is in DESIGN.md, "Doors and getting in".

Writes <name>_door.png, _door_dented.png and _door_wrecked.png, tinted, and
_door_shadow.png, or with --preview the asked cells alone, to DIR.

The vehicle is there as a holdout: unseen, it hides what is under it, casts its
shadow on the door and is reflected in it. The damage bends the closed door with
the body, and then it opens.

Everything else is render_vehicle.py's. Needs what that needs.
"""

import contextlib
import io
import math
import os
import sys
import tempfile

import bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
RENDERER = os.path.join(HERE, "render_vehicle.py")

# The renderer's own functions, without running it.
car = {"__file__": RENDERER}
with open(RENDERER) as source:
    exec(source.read().rsplit("\nmain()", 1)[0], car)

METRE = car["METRE"]
HEADINGS = 32
CELL = (12.0, 12.0)                 # px
SHADOW = (40.0, 40.0)
# Vehicle axes, px: the hinge, and the middle of the cell.
DOORS = {"delivery_a": ((8.6, -7.9), (5.0, -11.5)),
         "delivery_b": ((2.6, -6.5), (-1.0, -10.5)),
         "delivery_c": ((12.0, -7.0), (9.0, -10.5)),
         "delivery_d": ((4.4, -6.9), (0.0, -10.5))}
OPENINGS = {"intact": (20, 40, 60, 75), "dented": (20, 40, 60, 75),
            "wrecked": (15, 30, 40, 50)}
HANG = 4.0                          # degrees that a wrecked door droops
SUFFIX = {"intact": "", "dented": "_dented", "wrecked": "_wrecked"}
TEXELS = {"intact": 64, "dented": 32, "wrecked": 32}
# Under this a shadow's difference is the two renders' noise, of 255.
NOISE = 4

# What the opening is laid on: the bodywork, not what stands off it.
BODY = ("paint_body", "paint_shell", "paint_roof", "paint_arches",
        "paint_pillars", "paint_posts", "trim_lines", "chrome_handles",
        "cream_shell", "cream_pillars", "cream_fenders", "black_windows",
        "chrome_belt", "chrome_screen", "trim_seals", "glass", "chrome_lamp")
CLEAR = 0.02                        # m over it


def lay(ob, parts):
    """Lays a flat piece on the bodywork, over the highest point around each
    vertex, so that nothing of the painted door comes through."""
    points, faces = [], []
    for name, part in parts.items():
        if name.startswith(BODY):
            first = len(points)
            points += [v.co.copy() for v in part.data.vertices]
            faces += [[first + i for i in f.vertices]
                      for f in part.data.polygons]
    body = BVHTree.FromPolygons(points, faces)
    down = Vector((0.0, 0.0, -1.0))
    for vertex in ob.data.vertices:
        hits = [body.ray_cast(Vector((vertex.co.x + dx, vertex.co.y + dy, 9.0)),
                              down)[0]
                for dx in (-0.018, 0.0, 0.018)
                for dy in (-0.024, -0.012, 0.0, 0.012, 0.024)]
        beside = body.find_nearest(Vector((*vertex.co.xy, 1.0)))[0]
        vertex.co.z += CLEAR + max([hit.z for hit in hits if hit] or
                                   [beside.z])


def with_door(load):
    """Loads the vehicle and then its door, closed, as more of its parts."""
    def loader(spec, name):
        parts = load(spec, name)
        before = set(bpy.context.scene.objects)
        bpy.ops.wm.obj_import(
            filepath=os.path.join(HERE, "vehicles", name + "_door.obj"),
            forward_axis="Y", up_axis="Z")
        door = {ob.name.split(".")[0]: ob
                for ob in bpy.context.scene.objects if ob not in before}
        for part, ob in door.items():
            if "_gap" in part:
                lay(ob, parts)
        spec["bends"] = tuple(spec.get("bends", ())) + tuple(door)
        parts.update(door)
        return parts
    return loader


car["load_car"] = with_door(car["load_car"])


def on_door(ob):
    """Its chips and cracks turn with the leaf: they are placed by where it is
    when closed."""
    for made in ob.data.materials:
        tree = made.node_tree
        for node in [n for n in tree.nodes if n.type == "NEW_GEOMETRY"]:
            for link in list(node.outputs["Position"].links):
                place = tree.nodes.new("ShaderNodeTexCoord")
                tree.links.new(place.outputs["Object"], link.to_socket)


class Door:
    """The studio with a vehicle and its door."""

    def __init__(self, name, state):
        level = car["STATES"].index(state)
        spec = dict(car["FLEET"][name])
        self.studio = car["Studio"](name, spec, level)
        (x, y), self.middle = DOORS[name]
        self.half = [side / METRE / 2.0 for side in spec["collider"]]
        self.state, self.paint = state, spec["paint"]
        self.hinge = Vector((x / METRE, -y / METRE, 1.0))
        if level:
            self.hinge = car["warp"](self.hinge, self.half, level)
        self.leaf, self.gap = [], []
        for part, ob in self.studio.parts.items():
            if "_leaf" in part:
                self.leaf.append(ob)
                on_door(ob)
            elif "_gap" in part:
                self.gap.append(ob)
        self.car = [ob for ob in self.studio.parts.values()
                    if ob not in self.leaf + self.gap]
        camera = self.studio.scene.camera
        camera.location.x = self.middle[0] / METRE
        camera.location.y = -self.middle[1] / METRE

    def open(self, opening):
        """The driver's side is +y, so opening is clockwise from above."""
        turn = Matrix.Rotation(
            -math.radians(OPENINGS[self.state][opening]), 4, "Z")
        if self.state == "wrecked":
            turn = turn @ Matrix.Rotation(-math.radians(HANG), 4, "Y")
        place = Matrix.Translation(self.hinge)
        for ob in self.leaf:
            ob.matrix_world = place @ turn @ place.inverted()

    def cell(self, heading, width, samples, scratch):
        self.studio.turn(heading * car["FRAMES"] // HEADINGS)
        both = []
        for value in ((0.0, 0.0, 0.0), (1.0, 1.0, 1.0)):
            self.studio.colour(value)
            both.append(self.studio.frame(CELL, width, samples, scratch))
        return clear_rim(car["tint"](both[0], car["split_paint"](*both),
                                     self.paint))

    def shadow(self, heading, samples, scratch):
        """What the open door adds to the vehicle's shadow."""
        self.studio.turn(heading * car["FRAMES"] // HEADINGS)
        size = round(SHADOW[0] * car["SHADOW_TEXELS"])
        both = []
        for hidden in (True, False):
            for ob in self.leaf:
                ob.hide_render = hidden
            image = self.studio.frame(SHADOW, size, samples, scratch)
            # The vehicle's own shadow leaves this cell, and soften() says so.
            with contextlib.redirect_stdout(io.StringIO()):
                both.append(car["soften"](image)[2])
        out = bytearray(len(both[0]))
        for i in range(3, len(out), 4):
            without, added = both[0][i] / 255.0, both[1][i] - both[0][i]
            if added > NOISE:
                out[i] = round(min(added / 255.0 / (1.0 - without), 1.0) *
                               255.0)
        whole = bytes(out)
        for y in range(1, size - 1):
            for x in range(1, size - 1):
                around = [whole[4 * ((y + dy) * size + x + dx) + 3]
                          for dy in (-1, 0, 1) for dx in (-1, 0, 1)]
                if around.count(0) > 4:     # a speck of noise
                    out[4 * (y * size + x) + 3] = 0
        edge = max(out[4 * (y * size + x) + 3] for y in range(size)
                   for x in range(size)
                   if x in (0, size - 1) or y in (0, size - 1))
        if edge > 2:
            print("WARNING door shadow reaches the cell's border: alpha", edge)
        return clear_rim((size, size, bytes(out)))


def clear_rim(image):
    """Empties a cell's rim, a texel of the reduced copy, so that filtering
    takes nothing from the next cell. A wrecked opening reaches it."""
    width, height, data = image
    rim, out = 2 if width == TEXELS["intact"] else 1, bytearray(data)
    for y in range(height):
        for x in range(width):
            if min(x, y) < rim or max(x, y) >= width - rim:
                out[4 * (y * width + x) + 3] = 0
    return width, height, bytes(out)


def sheet(cells, columns):
    width, height = cells[0][:2]
    rows = []
    for first in range(0, len(cells), columns):
        for y in range(height):
            rows += [c[2][y * 4 * width:(y + 1) * 4 * width]
                     for c in cells[first:first + columns]]
    return width * columns, height * len(cells) // columns, b"".join(rows)


def numbers(options, key, count):
    given = options.get(key)
    return [int(n) for n in given.split(",")] if given else list(range(count))


def main():
    name, options = car["arguments"]()
    preview = options.get("--preview")
    headings = numbers(options, "--headings", HEADINGS)
    openings = numbers(options, "--openings", 4)
    if not preview and (len(headings) < HEADINGS or len(openings) < 4):
        sys.exit("a sheet needs every heading and opening; use --preview")
    out = os.path.abspath(preview or options.get("--out", os.path.join(
        HERE, os.pardir, "assets", "sprites")))
    os.makedirs(out, exist_ok=True)
    states = options.get("--states", ",".join(OPENINGS)).split(",")
    write = car["write_png"]
    with tempfile.TemporaryDirectory() as temporary:
        scratch = os.path.join(temporary, "frame.png")
        for state in [s for s in states if s]:
            door = Door(name, state)
            for ob in door.car:
                ob.is_holdout = True
            cells = {}
            for opening in openings:
                door.open(opening)
                for heading in headings:
                    made = door.cell(heading, TEXELS[state],
                                     int(options.get("--samples", 160)),
                                     scratch)
                    cells[heading, opening] = made
                    if preview:
                        write(os.path.join(out, "%s_door%s_%02d_%d.png" % (
                            name, SUFFIX[state], heading, opening)), made)
            if not preview:
                write(os.path.join(out, name + "_door" + SUFFIX[state] +
                                   ".png"),
                      sheet([cells[key] for key in sorted(cells)], 16))
        if options.get("--shadow", "1") == "1":
            door = Door(name, "intact")
            door.open(3)
            door.studio.cast_shadow()
            for ob in door.gap:
                ob.hide_render = True
            cells = []
            for heading in headings:
                cells.append(door.shadow(heading, 128, scratch))
                if preview:
                    write(os.path.join(out, "%s_door_shadow_%02d.png" % (
                        name, heading)), cells[-1])
            if not preview:
                write(os.path.join(out, name + "_door_shadow.png"),
                      sheet(cells, 8))


main()
