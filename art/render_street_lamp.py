"""Renders the street lamps (DESIGN.md "Sprites").

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_street_lamp.py -- [OUT_DIR]

Default assets/sprites/: street_lamp.png, for the kerb, street_lamp_double.png,
for medians, and their _shadow.png, in 16 headings each. They match the traffic
signal, whose parts, sky and sun they use. Needs Blender 4.3; no numpy, no
downloads.

In the model 1 unit is 1 m, +x the travel of the lane beside the kerb, +y that
driver's left, and the origin the middle of the foot.
"""

import math
import os
import sys
import tempfile

from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))


def functions_of(script):
    """A sibling script's definitions, without running it."""
    path = os.path.join(HERE, script)
    scope = {"__file__": path}
    with open(path) as source:
        exec(source.read().rsplit("\nmain()", 1)[0], scope)
    return scope


signal = functions_of("render_traffic_signal.py")
vehicle = signal["vehicle"]
METRE, TEXELS = signal["METRE"], signal["TEXELS"]
SHADOW_CELL = signal["SHADOW_CELL"]

signal["MATERIALS"]["opal"] = ((0.95, 0.80, 0.52), 0.0, 0.18, 1.0, 0.32)
LEAN = 0.45                         # of the post: m along x per m up
TOP = 3.0
GLOBE = 0.44                        # radius
# Cell and its middle from the foot, px.
LAMPS = {
    "street_lamp": ((27, 30), (8.25, 9.0)),
    "street_lamp_double": ((27, 48), (8.25, 0.0)),
}


class Lamp(signal["Signal"]):
    def lantern(self, at):
        """An opal globe under a teal cap: both show from above."""
        place = Matrix.Translation(at)
        turns = [math.pi * (0.02 + 0.9 * i / 24) for i in range(25)]
        self.lathe("opal", [(GLOBE * math.sin(a), -GLOBE * 0.8 * math.cos(a))
                            for a in turns], place)
        self.lathe("chrome", [(0.29, 0.27), (0.315, 0.29), (0.315, 0.33),
                              (0.28, 0.35)], place)
        self.lathe("teal", [(0.29, 0.32), (0.285, 0.38), (0.24, 0.46),
                            (0.15, 0.52), (0.08, 0.54)], place)
        self.lathe("chrome", [(0.08, 0.53), (0.1, 0.58), (0.075, 0.65),
                              (0.02, 0.68)], place)

    def arm_end(self, end, side):
        self.collar(end - Vector((0.0, side * 0.1, 0.0)), (0.0, 1.0, 0.0),
                    0.17)
        self.lantern(end + Vector((0.0, side * 0.42, 0.02)))

    def single(self):
        self.foot(LEAN)
        path = self.neck(LEAN, TOP, 0.75, 1.75)
        self.bands(path, 0.22, 0.165, 7)
        self.arm_end(path[-1], 1)

    def double(self):
        self.foot(LEAN)
        for side in (1, -1):
            path = [Vector((p.x, side * p.y, p.z))
                    for p in self.neck(LEAN, TOP, 0.6, 1.45)[2:]]
            self.bands(path, 0.19, 0.165, 3, first=1)
            self.arm_end(path[-1], side)
        self.bands([Vector((LEAN * z, 0.0, z)) for z in (0.4, 1.3, TOP - 0.5)],
                   0.22, 0.2, 4)
        self.collar((LEAN * (TOP - 0.55), 0.0, TOP - 0.55), (LEAN, 0.0, 1.0),
                    0.21)

    def build(self, name):
        if name == "street_lamp":
            self.single()
        else:
            self.double()
        return self.parts


def render(name, folder, path):
    """Both atlases of a lamp."""
    cell, middle = LAMPS[name]
    # The studio empties the scene before it asks for its model.
    vehicle["load_car"] = lambda spec, given: Lamp().build(given)
    vehicle["dress"] = lambda *unused: None
    studio = vehicle["Studio"](name, None, 0)
    studio.camera.sensor_fit = "HORIZONTAL"
    studio.scene.camera.location.xy = [v / METRE for v in middle]

    def atlas(size, texels, samples, finish):
        cells = []
        for heading in range(signal["HEADINGS"]):
            studio.turn(heading * vehicle["FRAMES"] // signal["HEADINGS"])
            cells.append(finish(studio.frame(size, round(size[0] * texels),
                                             samples, path)))
        return signal["sheet"](cells, signal["COLUMNS"])

    out = os.path.join(folder, name)
    vehicle["write_png"](out + ".png",
                         atlas(cell, TEXELS, 256, lambda image: image))
    studio.cast_shadow()
    vehicle["write_png"](out + "_shadow.png",
                         atlas(SHADOW_CELL, vehicle["SHADOW_TEXELS"], 192,
                               vehicle["soften"]))


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    folder = os.path.abspath(args[0] if args else os.path.join(
        HERE, "..", "assets", "sprites"))
    with tempfile.TemporaryDirectory() as temp:
        for name in LAMPS:
            render(name, folder, os.path.join(temp, "cell.png"))


main()
