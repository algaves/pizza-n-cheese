"""Renders the couriers' portraits for the interface (DESIGN.md "Interface").

    blender -b --factory-startup --python-exit-code 1 \
        -P art/render_portraits.py -- [--out DIR]

DIR is assets/ui/ by default. Writes portrait_woman.png and portrait_man.png, in
dots as the pieces are (art/render_interface.py): the head and shoulders of the
pedestrians' own models (art/render_people.py), standing, from the front, the
light from the upper left. No anti-aliasing, 16 bits, clear around the person.
"""

import math
import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))


def functions_of(script):
    """A sibling script's definitions, without running it."""
    path = os.path.join(HERE, script)
    scope = {"__file__": path}
    with open(path) as source:
        exec(source.read().rsplit("\nmain()", 1)[0], scope)
    return scope


people, interface = map(functions_of, ("render_people.py",
                                       "render_interface.py"))
bpy, vehicle, Vector = people["bpy"], people["vehicle"], people["Vector"]
WIDE, TALL = 96, 108                # dots
FINE = 4                            # texels read for one, of FINE x FINE
HIGH = 0.52                         # m from the bottom to the top
STAND = 8                           # the frame of somebody who stands
SAMPLES = 64
# What is in the middle, in m: how high, by whose head it is.
MIDDLE = {"woman": 1.455, "man": 1.545}
TURNED = {"woman": -18.0, "man": 20.0}  # degrees: they look at each other


def render(who, path):
    name = f"courier_{who}_free"
    vehicle["load_car"] = lambda *unused: people["crowd"](name, [0], [STAND])
    vehicle["dress"] = lambda *unused: None
    studio = vehicle["Studio"](name, None, 0)
    studio.turn(0)
    scene, camera = studio.scene, studio.scene.camera
    # They look along x; the camera is there, turned a little to a side.
    a = math.radians(TURNED[who])
    way = Vector((math.cos(a), math.sin(a), 0.06)).normalized()
    middle = Vector((0.0, 0.0, MIDDLE[who]))
    camera.location = middle + way * 10.0
    camera.rotation_mode = "QUATERNION"
    camera.rotation_quaternion = way.to_track_quat("Z", "Y")
    camera.data.ortho_scale = HIGH      # of the longer side
    right = Vector((-way.y, way.x, 0.0)).normalized()
    sun = (way * 1.3 + Vector((0.0, 0.0, 0.6)) - right * 0.8).normalized()
    studio.sun.rotation_quaternion = sun.to_track_quat("Z", "Y")
    studio.sun.data.energy = 4.2
    sky = next(n for n in scene.world.node_tree.nodes
               if n.type == "BACKGROUND")
    sky.inputs["Strength"].default_value = 1.6
    scene.cycles.samples = SAMPLES
    scene.cycles.use_denoising = False
    scene.render.resolution_x = WIDE * FINE
    scene.render.resolution_y = TALL * FINE
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    return vehicle["read_image"](path)


def dotted(image):
    out, half = bytearray(), FINE // 2
    for y in range(TALL):
        for x in range(WIDE):
            r, g, b, a = interface["read"](image, x * FINE + half,
                                           y * FINE + half)
            out += (bytes((*interface["in_16_bits"]((r, g, b), x, y), 255))
                    if a > 127 else b"\0\0\0\0")
    return WIDE, TALL, bytes(out)


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    folder = os.path.abspath(args[1] if args[:1] == ["--out"] else os.path.join(
        HERE, "..", "assets", "ui"))
    os.makedirs(folder, exist_ok=True)
    with tempfile.TemporaryDirectory() as temp:
        for who in MIDDLE:
            image = dotted(render(who, os.path.join(temp, "portrait.png")))
            vehicle["write_png"](os.path.join(
                folder, f"portrait_{who}.png"), image)
            print("wrote", who, flush=True)


main()
