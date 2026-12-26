"""Renders the pedestrians (DESIGN.md "People"), modelled in
art/people/<name>.sculta and exported from Sculta to <name>.obj beside it.

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_people.py -- [NAME ...] [--out DIR] [--samples N]
        [--zoomed DIR]

NAME is any of PEOPLE (default all) and DIR assets/sprites/. Writes
person_<name>.png, and person_shadow.png when no NAME is given. With --zoomed
only heading 45 degrees is written, to DIR, at four times the size.

An atlas is 16 x 16 square cells: a row per heading, i * 22.5 degrees clockwise
on screen from east, and a column per frame (POSES). The figure itself turns;
the sun stays at the top left of every cell. All the figures of an atlas are
posed on a grid and taken in one picture, far enough apart not to shade each
other. Uses the vehicles' sky, sun and paint, from render_vehicle.py. Needs
Blender 4.3; no numpy, no downloads.
"""

import math
import os
import struct
import sys
import tempfile
import zlib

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
HEADINGS = 16
CELL = 24                           # px, square, the feet in the middle
TEXELS = 64                         # of a cell
BIG = 1.15                          # times the model
COLOURS = 255                       # of an atlas
APART = 2                           # cells between figures in the picture
STRIDE = 0.4831                      # m a planted foot goes back from the hip

# Colours in linear light. What nobody changes is in COMMON.
COMMON = {"black": (0.012, 0.010, 0.012), "shine": (0.95, 0.95, 0.95),
          "white": (0.80, 0.80, 0.78), "mouth": (0.20, 0.02, 0.02)}
PEOPLE = {
    "student": {"skin": (0.20, 0.075, 0.032), "blush": (0.33, 0.07, 0.04),
                "hair": (0.040, 0.019, 0.013), "yellow": (0.95, 0.52, 0.02),
                "red": (0.72, 0.018, 0.015), "straps": (0.30, 0.008, 0.01),
                "teal": (0.01, 0.30, 0.33)},
    "sunhat": {"skin": (0.42, 0.18, 0.085), "blush": (0.62, 0.15, 0.09),
               "hair": (0.045, 0.016, 0.009), "coral": (0.90, 0.12, 0.075),
               "cream": (0.90, 0.76, 0.50), "yellow": (0.95, 0.60, 0.04),
               "turquoise": (0.01, 0.46, 0.45)},
    "swimmer": {"skin": (0.12, 0.045, 0.022), "blush": (0.22, 0.05, 0.03),
                "hair": (0.020, 0.013, 0.011), "orange": (0.95, 0.24, 0.01),
                "blue": (0.015, 0.11, 0.55), "red": (0.78, 0.015, 0.015),
                "yellow": (0.95, 0.60, 0.03), "glass": (0.01, 0.10, 0.20)},
    "grower": {"skin": (0.52, 0.25, 0.13), "blush": (0.70, 0.18, 0.12),
               "hair": (0.14, 0.045, 0.014), "orange": (0.95, 0.25, 0.01),
               "green": (0.17, 0.48, 0.05), "blue": (0.03, 0.13, 0.42),
               "wood": (0.62, 0.36, 0.13), "red": (0.80, 0.02, 0.01),
               "leaf": (0.04, 0.26, 0.03), "boot": (0.70, 0.42, 0.05),
               "sole": (0.10, 0.045, 0.02)},
    "parasol": {"skin": (0.76, 0.44, 0.30), "blush": (0.85, 0.27, 0.21),
                "hair": (0.78, 0.78, 0.80), "pink": (0.90, 0.10, 0.24),
                "cream": (0.93, 0.82, 0.60), "yellow": (0.90, 0.50, 0.05),
                "lavender": (0.32, 0.20, 0.68), "plum": (0.42, 0.03, 0.26)},
    "kid": {"skin": (0.70, 0.40, 0.22), "blush": (0.85, 0.27, 0.17),
            "hair": (0.022, 0.014, 0.012), "blue": (0.015, 0.16, 0.70),
            "red": (0.80, 0.02, 0.015), "yellow": (0.95, 0.60, 0.03),
            "green": (0.05, 0.36, 0.08)},
    "shopper": {"skin": (0.66, 0.35, 0.21), "blush": (0.80, 0.22, 0.15),
                "hair": (0.80, 0.80, 0.80), "magenta": (0.70, 0.025, 0.25),
                "navy": (0.025, 0.05, 0.17), "yellow": (0.95, 0.65, 0.08),
                "orange": (0.95, 0.28, 0.01), "teal": (0.01, 0.38, 0.38),
                "bread": (0.72, 0.36, 0.09), "red": (0.80, 0.02, 0.01),
                "leaf": (0.12, 0.45, 0.03), "boot": (0.15, 0.06, 0.025)},
    "scarf": {"skin": (0.50, 0.24, 0.12), "blush": (0.68, 0.18, 0.11),
              "emerald": (0.005, 0.32, 0.15), "coral": (0.90, 0.15, 0.09),
              "mustard": (0.80, 0.42, 0.02), "cream": (0.88, 0.76, 0.54)},
}


def with_bags(pose, frame):
    """Heavy bags hardly swing."""
    left, right = pose["arms"]
    return ((0.3 * left[0], 26.0), (0.3 * right[0], 26.0))


def with_ring(pose, frame):
    left, right = pose["arms"]
    return ((left[0], max(left[1], 50.0)), (right[0], max(right[1], 50.0)))


def with_crate(pose, frame):
    return ((-62.0, 2.0), (-62.0, 2.0))


def with_parasol(pose, frame):
    left, right = pose["arms"]
    return (left, (-78.0, 4.0) if frame < 13 else right)


# How somebody differs from everybody. "scale": of the whole person. "arms":
# the arms in a pose. "prop": where the prop goes in a frame, as m east, north
# and up from its place and degrees about y and x; unlisted, it is upright.
MANNERS = {
    "kid": {"scale": 0.82},
    "shopper": {"arms": with_bags},
    "swimmer": {"arms": with_ring},
    "grower": {"arms": with_crate},
    "parasol": {"arms": with_parasol, "prop": {
        10: (0.10, 0.0, -0.05, 14.0, 0.0), 11: (0.02, 0.0, 0.40, -12.0, 0.0),
        12: (0.02, 0.0, -0.18, 8.0, 0.0),
        13: (0.12, -0.36, -0.75, 20.0, 34.0),
        14: (-0.06, -0.38, -1.25, 0.0, 62.0),
        15: (-0.12, -0.40, -1.35, 0.0, 70.0)}},
}

SHOULDER, SHOULDER_Z = 0.31, 0.88
HIP, HIP_Z = 0.15, 0.46
ANKLE = 0.12
PALM_Z = 0.47
NECK = Vector((0.0, 0.0, 1.0))
PROP = Vector((0.0, 0.0, 1.85))      # what the parasol turns about
X, Y, Z = "X", "Y", "Z"


def walk(i):
    """Frame i of the 8 of a walk. Each foot is planted for half of them, and
    then goes back by the same distance every frame, so that it stands still on
    the ground when the figure advances by STRIDE / 2 m a frame."""
    feet = []
    for start in (0.0, 0.5):
        phase = (i / 8.0 + start) % 1.0
        if phase < 0.5:
            feet.append((STRIDE * (1.0 - 4.0 * phase), 0.0, 0.0))
        else:
            s = (phase - 0.5) * 2.0
            eased = s * s * (3.0 - 2.0 * s)
            feet.append((STRIDE * (2.0 * eased - 1.0),
                         0.17 * math.sin(math.pi * s),
                         34.0 * math.cos(math.pi * s)))
    swing = math.cos(2.0 * math.pi * i / 8.0)
    # The body is lowest with the feet apart, and turns with the arms.
    return dict(z=0.045 * (1.0 - abs(swing)) - 0.03, lean=4.0,
                twist=-9.0 * swing, feet=feet, wide=0.0,
                arms=((66.0 * swing, 26.0), (-66.0 * swing, 26.0)),
                head=(-16.0, 7.0 * swing))


# z: how high the hips are above standing. lean: degrees forward, about the
# hips. feet: left and right (x, height, degrees toe down), from the middle.
# wide: m each foot is further out. arms: left and right degrees (back, out).
# head: degrees (forward, left) from the body.
POSES = [walk(i) for i in range(8)] + [
    # Standing, and looking to one side with a hand up.
    dict(z=0.0, lean=0.0, twist=0.0, wide=0.03,
         feet=((0.06, 0.0, 0.0), (0.0, 0.0, 0.0)),
         arms=((-12.0, 24.0), (-6.0, 24.0)), head=(-8.0, 0.0)),
    dict(z=-0.01, lean=0.0, twist=-6.0, wide=0.03,
         feet=((0.06, 0.0, 0.0), (0.0, 0.0, 0.0)),
         arms=((-10.0, 26.0), (-80.0, 62.0)), head=(-12.0, 38.0)),
    # Leaping aside: pushing off, in the air, landed in a crouch.
    dict(z=-0.02, lean=30.0, twist=0.0, wide=0.02,
         feet=((0.36, 0.22, -10.0), (-0.50, 0.03, 40.0)),
         arms=((-105.0, 34.0), (-105.0, 34.0)), head=(-32.0, 0.0)),
    dict(z=0.36, lean=38.0, twist=0.0, wide=0.1,
         feet=((0.44, 0.52, -20.0), (-0.52, 0.55, 55.0)),
         arms=((-80.0, 82.0), (-80.0, 82.0)), head=(-38.0, 0.0)),
    dict(z=-0.18, lean=34.0, twist=0.0, wide=0.14,
         feet=((0.10, 0.0, 0.0), (-0.10, 0.0, 0.0)),
         arms=((-40.0, 62.0), (-40.0, 62.0)), head=(-30.0, 0.0)),
    # Tumbling head over heels: tripped, on the back with the legs up, sitting
    # up dizzy. The crouch above comes next.
    dict(z=-0.02, lean=68.0, twist=0.0, wide=0.06,
         feet=((-0.30, 0.42, 70.0), (-0.42, 0.30, 70.0)),
         arms=((-150.0, 30.0), (-150.0, 30.0)), head=(-40.0, 0.0)),
    dict(z=-0.18, x=0.18, lean=-86.0, twist=0.0, wide=0.13,
         feet=((0.34, 0.74, -75.0), (0.22, 0.86, -95.0)),
         arms=((-20.0, 96.0), (-20.0, 96.0)), head=(14.0, 0.0)),
    dict(z=-0.20, x=-0.12, lean=-14.0, twist=0.0, wide=0.13,
         feet=((0.50, 0.03, -65.0), (0.46, 0.03, -65.0)),
         arms=((38.0, 40.0), (-118.0, 48.0)), head=(-16.0, 20.0)),
]


def turned(degrees, axis):
    return Matrix.Rotation(math.radians(degrees), 4, axis)


def about(point, rotation):
    return Matrix.Translation(point) @ rotation @ Matrix.Translation(-point)


def joints(frame, manner):
    """The matrix that takes each group of parts to its place in a frame."""
    pose = POSES[frame]
    hips = Vector((0.0, 0.0, HIP_Z))
    body = (Matrix.Translation((pose.get("x", 0.0), 0.0, pose["z"])) @
            about(hips, turned(pose["lean"], Y) @ turned(pose["twist"], Z)))
    nod, look = pose["head"]
    made = {"body": body,
            "head": body @ about(NECK, turned(look, Z) @ turned(nod, Y))}
    arms = pose["arms"]
    if "arms" in manner:
        arms = manner["arms"](pose, frame)
    for side, key, arm, foot in ((1.0, "l", arms[0], pose["feet"][0]),
                                 (-1.0, "r", arms[1], pose["feet"][1])):
        shoulder = Vector((0.0, side * SHOULDER, SHOULDER_Z))
        made["arm" + key] = body @ about(shoulder, turned(arm[0], Y) @
                                         turned(side * arm[1], X))
        # What is held hangs straight down from the hand.
        palm = Vector((0.0, side * SHOULDER, PALM_Z))
        made["hold" + key] = Matrix.Translation(made["arm" + key] @ palm -
                                                palm)
        x, height, toe = foot
        rest = Vector((0.0, side * HIP, ANKLE))
        ankle = Vector((x, side * (HIP + pose["wide"]), ANKLE + height))
        made["shoe" + key] = (Matrix.Translation(ankle) @ turned(toe, Y) @
                              Matrix.Translation(-rest))
        # A toy's leg: it points to the ankle and reaches it by stretching.
        top = Vector((0.0, side * HIP, HIP_Z))
        way = ankle - body @ top
        made["leg" + key] = (
            Matrix.Translation(body @ top) @
            Vector((0.0, 0.0, -1.0)).rotation_difference(way).to_matrix()
            .to_4x4() @ Matrix.Diagonal((1.0, 1.0, way.length /
                                         (HIP_Z - ANKLE), 1.0)) @
            Matrix.Translation(-top))
    x, y, up, over, aside = manner.get("prop", {}).get(
        frame, (0.0, 0.0, pose["z"], -9.0, 0.0))
    made["prop"] = Matrix.Translation((x, y, up)) @ about(
        PROP, turned(over, Y) @ turned(aside, X))
    return made


def vinyl(name, colour):
    """The vehicles' paint without the metal: glossy, and darker where it
    faces sideways, which is what gives volume from above."""
    made = vehicle["paint"](name, False)
    tree = made.node_tree
    tree.nodes["colour"].outputs["Color"].default_value = (*colour, 1.0)
    shader = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
    shader.inputs["Metallic"].default_value = 0.0
    shader.inputs["Roughness"].default_value = (0.6 if name == "hair" else
                                                0.38)
    shader.inputs["Coat Weight"].default_value = (0.15 if name == "hair" else
                                                  0.6)
    shader.inputs["Coat Roughness"].default_value = 0.12
    # A little light of its own, for the feet under the head's shadow.
    shader.inputs["Emission Color"].default_value = (*colour, 1.0)
    shader.inputs["Emission Strength"].default_value = 0.16
    return made


def load(name):
    """The model's parts, as (group, mesh)."""
    bpy.ops.wm.obj_import(
        filepath=os.path.join(HERE, "people", name + ".obj"),
        forward_axis="Y", up_axis="Z")
    colours = {**COMMON, **PEOPLE[name]}
    parts = []
    for ob in list(bpy.context.selected_objects):
        group, part = ob.name.split(".")[0].split("_", 1)
        mesh = ob.data
        mesh.transform(ob.matrix_world)
        key = part if part in colours else part.split("_")[0]
        mesh.materials.clear()
        mesh.materials.append(bpy.data.materials.get(key) or
                              vinyl(key, colours[key]))
        mesh.shade_smooth()
        bpy.data.objects.remove(ob)
        parts.append((group, mesh))
    return parts


def crowd(name, rows, columns):
    """Every pose in every heading, on a grid seen as the atlas is."""
    parts = load(name)
    manner = MANNERS.get(name, {})
    size = Matrix.Scale(BIG * manner.get("scale", 1.0), 4)
    apart = CELL * APART / METRE
    objects = {}
    for column, frame in enumerate(columns):
        places = joints(frame, manner)
        for row, heading in enumerate(rows):
            stand = (Matrix.Translation((
                (column - (len(columns) - 1) / 2.0) * apart,
                ((len(rows) - 1) / 2.0 - row) * apart, 0.0)) @
                turned(-heading * 360.0 / HEADINGS, Z) @ size)
            for group, mesh in parts:
                ob = bpy.data.objects.new("p", mesh)
                bpy.context.scene.collection.objects.link(ob)
                ob.matrix_world = stand @ places[group]
                objects[ob.name] = ob
    return objects


def cut(sheet, rows, columns, texels):
    """The cells out of the picture, joined."""
    width, _, data = sheet
    step, inset = texels * APART, texels * (APART - 1) // 2
    out = bytearray()
    for row in range(rows):
        for y in range(row * step + inset, row * step + inset + texels):
            for column in range(columns):
                first = 4 * (y * width + column * step + inset)
                out += data[first:first + 4 * texels]
    return columns * texels, rows * texels, bytes(out)


def bleed(image, reach=2):
    """Gives the transparent texels beside visible ones their colour, and
    clears the rest."""
    width, height, data = image
    out = bytearray(data)
    known = set()
    for i in range(width * height):
        if out[4 * i + 3] > 2:
            known.add(i)
        else:
            out[4 * i:4 * i + 4] = b"\0\0\0\0"
    edge = known
    for _ in range(reach):
        found = {}
        for i in edge:
            for near in (i - 1, i + 1, i - width, i + width):
                if 0 <= near < width * height and near not in known:
                    found.setdefault(near, []).append(i)
        for i, sources in found.items():
            for c in range(3):
                out[4 * i + c] = sum(out[4 * s + c]
                                     for s in sources) // len(sources)
        known = known | set(found)
        edge = found
    return width, height, bytes(out)


def few_colours(image, most=COLOURS):
    """The picture in the colours that suit it best, by median cut: half the
    file, and nobody sees it at this size. It stays RGBA."""
    width, height, data = image
    counts = {}
    for i in range(0, len(data), 4):
        colour = data[i:i + 4]
        counts[colour] = counts.get(colour, 0) + 1
    clear = counts.pop(bytes(4), 0)

    def measured(box):
        """How much splitting a box gains, and along which channel."""
        spreads = []
        total = sum(counts[c] for c in box)
        for k in range(4):
            mean = sum(c[k] * counts[c] for c in box) / total
            spreads.append(sum((c[k] - mean) ** 2 * counts[c] for c in box))
        gain = max(spreads)
        return gain, spreads.index(gain), box

    boxes = [measured(list(counts))]
    while len(boxes) < most:
        boxes.sort(key=lambda b: b[0])
        gain, k, box = boxes.pop()
        if gain == 0.0:
            boxes.append((gain, k, box))
            break
        total = sum(counts[c] for c in box)
        mean = sum(c[k] * counts[c] for c in box) / total
        boxes += [measured([c for c in box if c[k] <= mean]),
                  measured([c for c in box if c[k] > mean])]
    table = {bytes(4): bytes(4)} if clear else {}
    for _, _, box in boxes:
        total = sum(counts[c] for c in box)
        middle = bytes(round(sum(c[k] * counts[c] for c in box) / total)
                       for k in range(4))
        for c in box:
            table[c] = middle
    return width, height, b"".join(table[data[i:i + 4]]
                                   for i in range(0, len(data), 4))


def write_png(path, image):
    """As render_vehicle.py's, with the best filter for every line."""
    width, height, data = image
    stride = 4 * width
    before = bytes(stride)
    lines = []
    for y in range(height):
        line = data[y * stride:(y + 1) * stride]
        left = bytes(4) + line[:-4]
        corner = bytes(4) + before[:-4]
        tried = [line, bytes((a - b) & 255 for a, b in zip(line, left)),
                 bytes((a - b) & 255 for a, b in zip(line, before))]
        paeth = bytearray(stride)
        for i, (v, a, b, c) in enumerate(zip(line, left, before, corner)):
            pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - c - c)
            paeth[i] = (v - (a if pa <= pb and pa <= pc else
                             b if pb <= pc else c)) & 255
        tried.append(bytes(paeth))
        lines.append([bytes((kind,)) + t
                      for kind, t in zip((0, 1, 2, 4), tried)])
        before = line

    def cost(line):
        return sum(min(v, 256 - v) for v in line[1:])

    choices = [b"".join(options[k] for options in lines) for k in range(4)]
    choices.append(b"".join(min(options, key=cost) for options in lines))
    packed = min((zlib.compress(c, 9) for c in choices), key=len)

    def chunk(kind, body):
        return (struct.pack(">I", len(body)) + kind + body +
                struct.pack(">I", zlib.crc32(kind + body)))

    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(
            ">IIBBBBB", width, height, 8, 6, 0, 0, 0)) +
            chunk(b"IDAT", packed) + chunk(b"IEND", b""))


def check(name, image, rows, columns, texels):
    """Every cell has a figure, and at least 2 clear texels round it."""
    width, _, data = image
    least = texels
    for row in range(rows):
        for column in range(columns):
            alpha = [data[4 * ((row * texels + y) * width + column * texels) +
                          3:][:4 * texels:4] for y in range(texels)]
            full = [y for y in range(texels) if max(alpha[y]) > 8]
            wide = [x for x in range(texels)
                    if max(line[x] for line in alpha) > 8]
            if not full:
                sys.exit(f"{name}: cell {row}, {column} is empty")
            margin = min(full[0], wide[0], texels - 1 - full[-1],
                         texels - 1 - wide[-1])
            if margin < 2:
                print("WARNING", name, "row", row, "column", column,
                      "margin", margin)
            least = min(least, margin)
    print("checked", name, "least margin", least, "texels")


def render(name, samples, out, zoomed):
    rows = [2] if zoomed else list(range(HEADINGS))
    columns = list(range(len(POSES)))
    texels = TEXELS * (4 if zoomed else 1)
    vehicle["load_car"] = lambda *unused: crowd(name, rows, columns)
    vehicle["dress"] = lambda *unused: None
    studio = vehicle["Studio"](name, None, 0)
    studio.turn(0)
    # Softer than on the vehicles: a head must not hide the feet in shadow.
    studio.sun.data.angle = math.radians(50.0)
    with tempfile.TemporaryDirectory() as temp:
        sheet = studio.frame(
            (len(columns) * CELL * APART, len(rows) * CELL * APART),
            len(columns) * texels * APART, samples,
            os.path.join(temp, "sheet.png"))
    image = cut(sheet, len(rows), len(columns), texels)
    check(name, image, len(rows), len(columns), texels)
    if not zoomed:
        image = few_colours(bleed(image))
    write_png(os.path.join(out, f"person_{name}.png"), image)


def shadow(out):
    """A soft round spot, the same from every side, 32 texels for 16 px."""
    data = bytearray()
    for y in range(32):
        for x in range(32):
            away = math.hypot(x - 15.5, y - 15.5) / 14.0
            data += bytes((0, 0, 0, int(
                118.0 * (1.0 - vehicle["smooth"](0.35, 1.0, away)) + 0.5)))
    write_png(os.path.join(out, "person_shadow.png"), (32, 32, bytes(data)))


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    options = {"--out": os.path.join(HERE, "..", "assets", "sprites"),
               "--samples": "256", "--zoomed": ""}
    for option in options:
        if option in args:
            i = args.index(option)
            options[option] = args[i + 1]
            del args[i:i + 2]
    out = os.path.abspath(options["--zoomed"] or options["--out"])
    os.makedirs(out, exist_ok=True)
    if not args and not options["--zoomed"]:
        shadow(out)
    for name in args or PEOPLE:
        render(name, int(options["--samples"]), out, bool(options["--zoomed"]))


main()
