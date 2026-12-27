"""Renders the pedestrians (DESIGN.md "People"), modelled in
art/people/<name>.sculta and exported from Sculta to <name>.obj beside it.

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_people.py -- [NAME ...] [--out DIR] [--samples N]
        [--zoomed DIR] [--frames 0,4]

NAME is any of PEOPLE (default all) and DIR assets/sprites/. Writes
person_<name>.png, and person_shadow.png when no NAME is given. With --zoomed
only heading 45 degrees is written, to DIR, at four times the size.

The model is a real person in metres, with the arms held out. Here it gets its
bones, folds in the cloth, hair and materials, and is bent into POSES.

An atlas is 16 x 16 square cells: a row per heading, i * 22.5 degrees clockwise
on screen from east, and a column per frame. The figure itself turns; the sun
stays at the top left of every cell. All the figures of an atlas are taken in
one picture, far enough apart not to shade each other. Uses the vehicles' sky
and sun, from render_vehicle.py. Needs Blender 4.3; no numpy, no downloads.
"""

import math
import os
import random
import struct
import sys
import tempfile
import zlib

import bmesh
import bpy
from mathutils import Matrix, Vector, noise

HERE = os.path.dirname(os.path.abspath(__file__))
MODELS = os.path.join(HERE, "people")


def functions_of(script):
    """A sibling script's definitions, without running it."""
    path = os.path.join(HERE, script)
    scope = {"__file__": path}
    with open(path) as source:
        exec(source.read().rsplit("\nmain()", 1)[0], scope)
    return scope


vehicle = functions_of("render_vehicle.py")

HEADINGS = 16
CELL = 24                           # px, square, the feet in the middle
TEXELS = 64                         # of a cell
METRE = 17.5                        # px: people are larger than the world's 9
COLOURS = 255                       # of an atlas
APART = 2                           # cells between figures in the picture
STEP = 5.0 / METRE                  # m from the hips to where a foot lands

# The skeleton of common.sculta: joints on the left side, in m.
ARM = math.radians(38.0)            # how far the model holds its arms out
DOWN = Vector((0.0, math.sin(ARM), -math.cos(ARM)))
HIP = Vector((0.0, 0.088, 0.87))
KNEE = Vector((0.0, 0.088, 0.47))
ANKLE = Vector((0.0, 0.088, 0.085))
WAIST = Vector((0.0, 0.0, 1.0))
CHEST = Vector((0.0, 0.0, 1.2))
SHOULDER = Vector((-0.005, 0.165, 1.365))
ELBOW = SHOULDER + DOWN * 0.27
WRIST = SHOULDER + DOWN * 0.51
NECK = Vector((-0.012, 0.0, 1.43))
HEAD = Vector((-0.012, 0.0, 1.5))


def other(point):
    return Vector((point.x, -point.y, point.z))


# name: from, to, and the depth and width of the body round it.
BONES = {"pelvis": (HIP * 1.0, WAIST, (0.115, 0.165)),
         "spine": (WAIST, CHEST, (0.115, 0.165)),
         "chest": (CHEST, Vector((0.0, 0.0, 1.4)), (0.115, 0.172)),
         "neck": (NECK, HEAD, (0.05, 0.05)),
         "head": (HEAD, Vector((0.0, 0.0, 1.66)), (0.1, 0.1)),
         "upperl": (SHOULDER, ELBOW, (0.055, 0.055)),
         "forel": (ELBOW, WRIST, (0.05, 0.05)),
         "handl": (WRIST, SHOULDER + DOWN * 0.68, (0.04, 0.04)),
         "thighl": (HIP, KNEE, (0.08, 0.08)),
         "calfl": (KNEE, ANKLE, (0.058, 0.058)),
         "footl": (ANKLE, ANKLE + Vector((0.15, 0.0, -0.05)), (0.05, 0.05))}
BONES["pelvis"] = (Vector((0.0, 0.0, 0.84)), WAIST, (0.115, 0.165))
for _name in [n for n in BONES if n.endswith("l") and n not in ("pelvis",)]:
    _from, _to, _size = BONES[_name]
    BONES[_name[:-1] + "r"] = (other(_from), other(_to), _size)


def foot(x, lift=0.0, toe=0.0, wide=0.0):
    """An ankle's place (x, out, z) and the foot's degrees toe down, for a foot
    whose flat print would be at x. A tilted one turns on its heel or ball."""
    angle = math.radians(toe)
    px = -0.07 if toe < 0.0 else 0.12
    ax, az = -px, 0.085
    return (x + px + ax * math.cos(angle) + az * math.sin(angle), wide,
            lift + az * math.cos(angle) - ax * math.sin(angle), toe)


# How somebody moves, unless MANNERS says otherwise. step: m from the hips to
# where a foot lands. swing: of the arms, and out and elbow: degrees they are
# held. twist, turn, sway: of the shoulders, the hips and from side to side.
# lift, pitch: of the feet, times the usual; wide: m farther apart.
GAIT = dict(step=STEP, swing=1.0, out=(13.0, 13.0), elbow=(25.0, 25.0),
            twist=11.0, turn=7.0, sway=2.0, roll=0.0, lean=3.0,
            bend=(2.0, 3.0), nod=-6.0, bounce=0.036, lift=1.0, pitch=1.0,
            wide=0.0)


def walk(i, how):
    """Frame i of the 8 of a walk. Each foot is planted for half of them, and
    then goes back by the same distance every frame, so that it stands still on
    the ground when the person advances by STEP / 2 a frame. It lands by the
    heel and leaves by the toes."""
    g = {**GAIT, **how}
    step, up, tip, wide = g["step"], g["lift"], g["pitch"], g["wide"]
    stages = [foot(step, 0.0, -22.0 * tip, wide), foot(step * 0.5, 0.0, 0.0,
                                                       wide),
              foot(0.0, 0.0, 0.0, wide),
              foot(-step * 0.5, 0.0, 12.0 * tip, wide),
              foot(-step, 0.0, 38.0 * tip, wide),
              foot(-0.19 * step / STEP, 0.06 * up, 46.0 * tip, wide),
              foot(0.05, 0.05 * up, 8.0, wide),
              foot(0.24 * step / STEP, 0.035 * up, -16.0 * tip, wide)]
    swing = math.cos(2.0 * math.pi * i / 8.0)
    late = math.cos(2.0 * math.pi * (i - 0.4) / 8.0)

    def arm(forward, k):
        # Forward it bends more, and comes a little inwards.
        return (5.0 - 25.0 * forward * g["swing"], g["out"][k],
                g["elbow"][k] + 9.0 * forward * g["swing"], 14.0)

    return dict(x=0.0, z=-0.012 - g["bounce"] * swing * swing, lean=g["lean"],
                bend=g["bend"], turn=-g["turn"] * swing,
                twist=g["twist"] * swing,
                roll=g["roll"] + g["sway"] * math.sin(2.0 * math.pi * i / 8),
                feet=(stages[i], stages[(i + 4) % 8]),
                arms=(arm(-late, 0), arm(late, 1)),
                head=(g["nod"], -3.0 * swing))


# x, z: m the hips are off standing. lean: degrees the hips tip forward. bend:
# degrees more at the waist and at the chest. turn, roll: of the hips, to the
# left. twist: of the chest against the hips. feet: left and right, foot().
# arms: left and right degrees (back, out, elbow, forearm inwards). head:
# degrees (forward, left) from the chest.
REST = (3.0, 13.0, 18.0, 12.0)
OTHERS = [
    # Standing, and looking to the left with a hand out.
    dict(x=0.0, z=-0.012, lean=0.0, bend=(1.0, 3.0), turn=5.0, twist=-3.0,
         roll=2.0, feet=(foot(0.06, wide=0.03), foot(-0.03, wide=0.01)),
         arms=(REST, (-2.0, 14.0, 24.0, 14.0)), head=(-2.0, 4.0)),
    dict(x=0.0, z=-0.014, lean=0.0, bend=(1.0, 2.0), turn=4.0, twist=9.0,
         roll=-2.0, feet=(foot(0.06, wide=0.03), foot(-0.03, wide=0.01)),
         arms=(REST, (-42.0, 30.0, 88.0, -10.0)), head=(-4.0, 48.0)),
    # Leaping aside: pushing off, in the air, landed in a crouch.
    dict(x=-0.14, z=-0.07, lean=20.0, bend=(8.0, 6.0), turn=-8.0, twist=12.0,
         roll=0.0, feet=(foot(0.16, 0.24, 12.0), foot(-0.46, 0.0, 48.0)),
         arms=((36.0, 24.0, 70.0, 10.0), (-44.0, 24.0, 84.0, 16.0)),
         head=(-22.0, 0.0)),
    dict(x=-0.15, z=0.36, lean=26.0, bend=(6.0, 6.0), turn=-6.0, twist=6.0,
         roll=0.0, feet=(foot(0.15, 0.52, 8.0, 0.03),
                         foot(-0.49, 0.58, 72.0, 0.03)),
         arms=((-30.0, 50.0, 88.0, 10.0), (-4.0, 58.0, 78.0, 10.0)),
         head=(-26.0, 0.0)),
    dict(x=-0.12, z=-0.36, lean=34.0, bend=(14.0, 12.0), turn=6.0, twist=-6.0,
         roll=0.0, feet=(foot(0.10, 0.0, 0.0, 0.06),
                         foot(-0.16, 0.0, 34.0, 0.03)),
         arms=((-22.0, 44.0, 62.0, 10.0), (-40.0, 34.0, 62.0, 10.0)),
         head=(-34.0, 0.0)),
    # Tumbling head over heels: down on the hands and knees with the shins flat
    # behind, on the back with the legs up, sitting dizzy with the legs out, a
    # hand on the ground behind and one on the head. The knees stay in line
    # with the hips: a leg folded double turns its knee out sideways, and
    # nobody lying at full length fits the cell. The crouch above comes next.
    dict(x=-0.08, z=-0.42, lean=46.0, bend=(8.0, 6.0), turn=5.0, twist=-10.0,
         roll=0.0, feet=((-0.375, 0.13, 0.07, 155.0),
                         (-0.415, 0.06, 0.07, 155.0)),
         arms=((-70.0, 36.0, 76.0, 8.0), (-84.0, 30.0, 88.0, 8.0)),
         hands={"l": ((0.42, 0.35, 1.31), (-0.3, 1.0, 0.0)),
                "r": ((0.42, -0.33, 1.27), (-0.3, -1.0, 0.0))},
         head=(-14.0, 24.0)),
    dict(x=0.24, z=-0.62, lean=-82.0, bend=(14.0, 8.0), turn=6.0, twist=-8.0,
         roll=0.0, feet=(foot(0.24, 0.72, -52.0, 0.08),
                         foot(0.40, 0.52, -34.0, 0.10)),
         arms=((-14.0, 58.0, 84.0, -40.0), (-20.0, 38.0, 94.0, -34.0)),
         head=(-6.0, 10.0)),
    dict(x=-0.20, z=-0.74, lean=-14.0, bend=(4.0, 6.0), turn=0.0, twist=8.0,
         roll=0.0, feet=((0.42, 0.09, 0.085, -58.0),
                         (0.39, 0.11, 0.085, -52.0)),
         arms=((24.0, 16.0, 40.0, 0.0), (-104.0, 42.0, 118.0, 10.0)),
         hands={"l": ((-0.22, 0.26, 0.88), (-1.0, 0.2, 0.0)),
                "r": ((0.05, -0.11, 1.68), (0.7, -1.0, -0.3))},
         head=(10.0, 14.0)),
]


def poses_of(name):
    """The 16 frames of somebody."""
    how = {**GAIT, **MANNERS.get(name, {})}
    poses = [walk(i, how) for i in range(8)]
    for frame, usual in enumerate(OTHERS, 8):
        pose = dict(usual)
        # What is bent, or held out, when walking is so in the rest too.
        pose["bend"] = tuple(b + g - u for b, g, u in zip(
            usual["bend"], how["bend"], GAIT["bend"]))
        pose["head"] = (usual["head"][0] + how["nod"] - GAIT["nod"],
                        usual["head"][1])
        pose["roll"] += how["roll"] if frame < 10 else 0.0
        if frame < 10:
            pose["feet"] = tuple((x, out + how["wide"], z, toe)
                                 for x, out, z, toe in usual["feet"])
        pose["arms"] = tuple(
            (back, max(out, how["out"][k]) if frame < 13 else out, elbow, inw)
            for k, (back, out, elbow, inw) in enumerate(usual["arms"]))
        pose.update(how.get("frames", {}).get(frame, {}))
        poses.append(pose)
    return poses


def turned(degrees, axis):
    return Matrix.Rotation(math.radians(degrees), 4, axis)


def moved(place, rotation, rest):
    """Takes what is at rest to a place, turned."""
    return Matrix.Translation(place) @ rotation @ Matrix.Translation(-rest)


def limb(way, forward):
    """The turn of a leg's bone that points along way, with its front towards
    forward."""
    up = -way.normalized()
    front = (forward - up * forward.dot(up)).normalized()
    side = up.cross(front)
    return Matrix((front, side, up)).transposed().to_4x4()


def level(point, degrees):
    """A place for a thing that stays upright, turned as the person."""
    return Matrix.Translation(point) @ turned(degrees, "Z")


def hold_crate(made, pose, frame):
    """On the left hip, the arm round it; on the belly when lying down."""
    offset = {14: (-0.17, 0.0, 0.12), 13: (0.26, 0.30, 0.03),
              15: (0.02, 0.37, -0.12)}.get(
        frame, (0.02, 0.345, 0.035))
    prop = level(made["pelvis"] @ Vector((0.0, 0.0, HIP.z)), pose["turn"]
                 ) @ Matrix.Translation(offset)
    if frame == 14:
        return prop, {"l": (prop @ Vector((0.0, 0.17, 0.08)), (-0.3, 1, -0.5)),
                      "r": (prop @ Vector((0.0, -0.17, 0.08)),
                            (-0.3, -1, -0.5))}
    return prop, {"l": (prop @ Vector((-0.10, 0.125, 0.12)), (-1, 0.2, 0.2))}


def hold_ring(made, pose, frame):
    """Round the waist, a hand on it."""
    tilt = {14: 48.0, 13: -26.0, 15: 14.0}.get(frame, 5.0)
    prop = made["spine"] @ Matrix.Translation(
        (-0.04, 0.0, 1.0 + (0.05 if frame == 15 else 0.0))) @ turned(
            tilt, "Y") @ Matrix.Diagonal((0.84, 0.87, 0.9, 1.0))
    if frame >= 10:
        return prop, {}
    return prop, {"l": (prop @ Vector((0.13, 0.265, 0.095)), (-1, 1, 0.1))}


def hold_parasol(made, pose, frame):
    """Leaning on the right shoulder; held up as a shade when lying down."""
    turn = turned(pose["turn"] + 0.4 * pose["twist"], "Z").to_3x3()
    chest = made["chest"] @ CHEST
    hand, way = {14: ((0.12, -0.10, 0.34), (0.22, -0.10, 0.9)),
                 13: ((0.15, -0.14, 0.0), (-0.26, -0.04, 0.55)),
                 15: ((0.18, -0.15, 0.03), (-0.29, -0.11, 0.54))}.get(
                     frame, ((0.15, -0.15, 0.0), (-0.29, -0.11, 0.54)))
    hand, way = chest + turn @ Vector(hand), turn @ Vector(way).normalized()
    prop = (Matrix.Translation(hand + way * 0.62) @
            limb(-way, turn @ Vector((1.0, 0.0, 0.0))) @
            Matrix.Diagonal((0.86, 0.86, 1.0, 1.0)))
    return prop, {"r": (hand, (-0.4, -1, -0.6))}


def hold_box(made, pose, frame):
    """A pizza box, level in front with both hands: up on the back too."""
    turn = turned(pose["turn"] + 0.4 * pose["twist"], "Z").to_3x3()
    offset = pose.get("box", (0.325, 0.0, -0.07))
    prop = level(made["chest"] @ CHEST + turn @ Vector(offset),
                 pose["turn"] + 0.4 * pose["twist"])
    return prop, {key: (prop @ Vector((0.02, side * 0.185, -0.012)),
                        (-0.7, 0.6 * side, -0.8))
                  for key, side in (("l", 1.0), ("r", -1.0))}


def hold_peel(made, pose, frame):
    """A baker's peel, its shaft on the right shoulder. A pose may say where
    the hand is from the chest, and which way the blade points."""
    turn = turned(pose["turn"] + 0.4 * pose["twist"], "Z").to_3x3()
    hand, way = pose.get("peel", ((0.20, -0.215, 0.03), (-0.68, -0.03, 0.73)))
    hand = made["chest"] @ CHEST + turn @ Vector(hand)
    way = (turn @ Vector(way)).normalized()
    prop = Matrix.Translation(hand) @ limb(
        -way, turn @ Vector((1.0, 0.0, 0.0)))
    return prop, {"r": (hand, (-0.4, -1, -0.6))}


def hold_bag(made, pose, frame):
    """The right hand rests on the front of a bag on the hip."""
    return None, {"r": (made["pelvis"] @ Vector((0.135, -0.29, 0.985)),
                        (-0.7, -1, 0.1))}


def hold_hat(made, pose, frame):
    """A hand on the brim when leaping."""
    if frame not in (10, 11):
        return None, {}
    return None, {"r": (made["head"] @ Vector((-0.025, -0.155, 1.63)),
                        (0.3, -1, 0.2))}


def bent(shoulder, hand, hint):
    """The turns of an arm's two bones that take the hand to a place, with the
    elbow towards hint, and where the elbow is."""
    upper, fore = (ELBOW - SHOULDER).length, (WRIST - ELBOW).length + 0.08
    way = hand - shoulder
    far = min(max(way.length, abs(upper - fore) + 0.03), upper + fore - 0.004)
    way = way.normalized()
    along = (upper ** 2 - fore ** 2 + far ** 2) / (2.0 * far)
    side = Vector(hint)
    side = (side - way * side.dot(way)).normalized()
    elbow = (shoulder + way * along +
             side * math.sqrt(max(upper ** 2 - along ** 2, 0.0)))
    first, second = elbow - shoulder, shoulder + way * far - elbow
    return limb(first, second), limb(second, -first), elbow


def joints(pose, name, frame):
    """Each bone's matrix, from the model to a pose, and that of what the
    person carries."""
    how = MANNERS.get(name, {})
    made = {}
    hips = Vector((0.0, 0.0, HIP.z))
    turn = (turned(pose["turn"], "Z") @ turned(pose["lean"], "Y") @
            turned(pose["roll"], "X"))
    made["pelvis"] = moved(hips + Vector((pose["x"], 0.0, pose["z"])), turn,
                           hips)
    turn = turn @ turned(pose["bend"][0], "Y") @ turned(
        pose["twist"] * 0.4, "Z") @ turned(-0.6 * pose["roll"], "X")
    made["spine"] = moved(made["pelvis"] @ WAIST, turn, WAIST)
    turn = turn @ turned(pose["bend"][1], "Y") @ turned(
        pose["twist"] * 0.6, "Z") @ turned(-0.6 * pose["roll"], "X")
    made["chest"] = moved(made["spine"] @ CHEST, turn, CHEST)
    nod, look = pose["head"]
    half = turn @ turned(look * 0.4, "Z") @ turned(nod * 0.4, "Y")
    made["neck"] = moved(made["chest"] @ NECK, half, NECK)
    made["head"] = moved(made["neck"] @ HEAD, turn @ turned(look, "Z") @
                         turned(nod, "Y") @ Matrix.Scale(
                             how.get("head", 1.0), 4), HEAD)
    prop, grasp = (how["hold"](made, pose, frame) if "hold" in how else
                   (None, {}))
    held = set(grasp)
    grasp = {**{key: (made["chest"] @ Vector(place),
                      made["chest"].to_3x3() @ Vector(hint))
                for key, (place, hint) in pose.get("hands", {}).items()},
             **grasp}
    told = [key for key in grasp if key not in held]
    for side, key, arm, step in ((1.0, "l", pose["arms"][0], pose["feet"][0]),
                                 (-1.0, "r", pose["arms"][1],
                                  pose["feet"][1])):
        def on(point):
            return point if side > 0.0 else other(point)

        back, out, elbow, inwards = arm
        hung = turned(-side * math.degrees(ARM), "X")
        upper = (turn @ turned(back, "Y") @ turned(side * out, "X") @
                 turned(-side * inwards, "Z"))
        fore = upper @ turned(-elbow, "Y")
        if key in grasp:
            yaw = turned(pose["turn"], "Z").to_3x3()
            hint = Vector(grasp[key][1])
            upper, fore, _ = bent(made["chest"] @ on(SHOULDER), grasp[key][0],
                                  hint if key in told else yaw @ hint)
        made["upper" + key] = moved(made["chest"] @ on(SHOULDER),
                                    upper @ hung, on(SHOULDER))
        made["fore" + key] = moved(made["upper" + key] @ on(ELBOW),
                                   fore @ hung, on(ELBOW))
        made["hand" + key] = moved(made["fore" + key] @ on(WRIST), fore @
                                   turned(side * 8.0, "X") @ hung, on(WRIST))
        hip = made["pelvis"] @ on(HIP)
        x, wide, z, toe = step
        ankle = Vector((x, side * (0.078 + wide), z))
        way = ankle - hip
        thigh, calf = (HIP - KNEE).length, (KNEE - ANKLE).length
        reach = min(way.length, thigh + calf - 0.002)
        if way.length > reach + 0.02:
            print("a leg is short by", round(way.length - reach, 3))
        along = (thigh ** 2 - calf ** 2 + reach ** 2) / (2.0 * reach)
        forward = made["pelvis"].to_3x3() @ Vector((1.0, side * 0.12, 0.0))
        forward -= way * forward.dot(way) / way.length_squared
        knee = (hip + way.normalized() * along + forward.normalized() *
                math.sqrt(max(thigh ** 2 - along ** 2, 0.0)))
        made["thigh" + key] = moved(hip, limb(knee - hip, forward), on(HIP))
        made["calf" + key] = moved(knee, limb(ankle - knee, forward), on(KNEE))
        made["foot" + key] = moved(ankle, turned(side * 6.0, "Z") @
                                   turned(toe, "Y"), on(ANKLE))
    things = {"prop": prop, "spin": made["head"] @ Matrix.Translation(
        (-0.018, 0.0, 1.727)) @ turned(35.0 + 45.0 * frame, "Z")}
    # A hat slips back when its owner lies down, a wide one behind the head.
    back = Vector((-0.02, 0.0, 1.58))
    things["hat"] = made["head"] @ (
        moved(back - Vector((0.0, 0.0, 0.001 * how.get("slips", 0.0))),
              turned(-how.get("slips", 0.0), "Y"), back)
        if frame == 14 else Matrix())
    if how.get("slips"):
        things["spin"] = things["hat"] @ made["head"].inverted() @ (
            things["spin"])
    for side, key in ((1.0, "l"), (-1.0, "r")):
        # What hangs from a hand stays upright, over the ground and in the cell.
        grip = SHOULDER + DOWN * 0.60
        at = made["hand" + key] @ (grip if side > 0.0 else other(grip))
        deep = how.get("hangs", 0.3)
        at.z = max(at.z, deep)
        flat = Vector((at.x, at.y, 0.0))
        most = 0.62 / how.get("scale", 1.0) - how.get("bulk", 0.12)
        if flat.length > most:
            flat *= most / flat.length
        things["hold" + key] = level((flat.x, flat.y, at.z),
                                     pose["turn"] + 0.4 * pose["twist"])
    return made, things


# --- cloth, skin and hair ---------------------------------------------------

TORSO = ("pelvis", "spine", "chest")
# Which bones a part may follow, by the start of its name.
FOLLOWS = (("body_yellow_hood", ("chest", "neck")),
           ("body_yellow", TORSO + ("upperl", "forel", "upperr", "forer")),
           ("body_teal", ("pelvis", "spine", "thighl", "calfl", "thighr",
                          "calfr")),
           ("body_straps_grab", ("chest",)), ("body_straps", TORSO[1:]),
           ("body_cord", TORSO[1:]),
           ("body_", ("chest",)), ("arml_", ("forel", "handl")),
           ("legl_", ("thighl", "calfl", "footl")),
           ("legr_", ("thighr", "calfr", "footr")),
           ("armr_", ("forer", "handr")), ("head_skin", ("neck", "head")),
           ("head_", ("head",)), ("shoel_", ("footl",)),
           ("shoer_", ("footr",)))


def along_bone(name, point):
    """How far along a bone, from 0 to 1, and how far out of it in its own
    widths, a point is."""
    start, end, (deep, wide) = BONES[name]
    way = end - start
    t = (point - start).dot(way) / way.length_squared
    off = point - (start + way * min(max(t, 0.0), 1.0))
    return t, math.sqrt((off.x / deep) ** 2 + (off.y / wide) ** 2 +
                        (off.z / max(deep, wide)) ** 2)


def bind(ob, bones):
    """Gives every vertex its share of each bone."""
    groups = {b: ob.vertex_groups.new(name=b) for b in bones}
    for v in ob.data.vertices:
        shares = {}
        for b in bones:
            if b[-1] in "lr" and b not in ("pelvis",) and len(bones) > 2:
                if (v.co.y > 0.0) != (b[-1] == "l") and abs(v.co.y) > 0.02:
                    continue
            _, out = along_bone(b, v.co)
            shares[b] = 1.0 / (out ** 6 + 1e-3)
        total = sum(shares.values())
        for b, share in shares.items():
            if share > 0.004 * total:
                groups[b].add([v.index], share / total, "REPLACE")


def soft(at, start, end):
    """0 before start, 1 after end, and smooth between."""
    t = min(max((at - start) / (end - start), 0.0), 1.0)
    return t * t * (3.0 - 2.0 * t)


def bind_skirt(ob, short=False):
    """A skirt hangs from the hips and swings with both legs; a short one only
    with the thighs."""
    bones = ("pelvis", "thighl", "calfl", "thighr", "calfr")
    groups = {b: ob.vertex_groups.new(name=b) for b in bones}
    for v in ob.data.vertices:
        hips = soft(v.co.z, 0.82, 0.98)
        left = soft(v.co.y, -0.09, 0.09)
        low = 0.0 if short else 0.65 * soft(-v.co.z, -0.47, -0.33)
        for side, share in (("l", left), ("r", 1.0 - left)):
            share *= 1.0 - hips
            groups["thigh" + side].add([v.index], share * (1.0 - low),
                                       "REPLACE")
            groups["calf" + side].add([v.index], share * low, "REPLACE")
        groups["pelvis"].add([v.index], hips, "REPLACE")


def bump(at, spread):
    return math.exp(-(at / spread) ** 2)


def fold(name, point, normal):
    """How far a garment's surface stands out here, and how light it is."""
    grain = noise.noise(point * 9.0)
    rough = noise.noise(point * 23.0 + Vector((4.0, 1.0, 7.0)))
    out, light = 0.0, 1.0 + 0.10 * grain
    # Folds start and end anywhere.
    broken = min(max(0.75 + 1.9 * noise.noise(
        point * 14.0 + Vector((9.0, 3.0, 5.0))), 0.0), 1.6)
    side = "l" if point.y > 0.0 else "r"
    if name == "body_yellow":
        t, off = along_bone("upper" + side, point)
        s, far = along_bone("fore" + side, point)
        round_ = math.atan2(point.x, normal.z + 0.3 * grain)
        if abs(point.y) > 0.19:
            # Sleeves: folds that wind round the elbow and pile on the cuff.
            length = 0.27 * t if t < 1.0 else 0.27 + 0.24 * s
            deep = (0.15 + 0.9 * bump(length - 0.26, 0.05) +
                    0.9 * bump(length - 0.435, 0.035)) * broken
            ridge = math.sin(length * 118.0 + 2.6 * round_ + 9.0 * grain)
            if length < 0.452:
                out += 0.0052 * deep * ridge
                light += 0.07 * deep * ridge
            else:
                light -= 0.10 + 0.12 * math.sin(60.0 * point.x)
        else:
            low = bump(point.z - 0.95, 0.07)
            ridge = broken * math.sin(point.z * 88.0 + 12.0 * grain +
                             3.0 * abs(point.y) / 0.17)
            pit = bump(abs(point.y) - 0.15, 0.05) * bump(point.z - 1.25, 0.09)
            out += 0.006 * (0.25 + low + pit) * ridge
            light += 0.06 * (0.3 + low + pit) * ridge
            if point.z < 0.888:         # the ribbed hem
                light -= 0.12 + 0.10 * math.sin(
                    math.atan2(point.y, point.x) * 40.0)
            if point.x > 0.0:           # the pouch
                edge = max(abs(point.y) - 0.115 + 0.35 *
                           max(point.z - 1.0, 0.0),
                           abs(point.z - 1.0) - 0.085)
                light -= 0.35 * bump(edge, 0.006)
                out += 0.004 if edge < 0.0 else 0.0
        # The seam that joins the sleeve.
        light -= 0.25 * bump(abs(point.y) - 0.185, 0.006)
    elif name == "body_yellow_hood":
        ridge = math.sin(math.atan2(point.y, point.x) * 9.0 + 6.0 * grain)
        out, light = 0.004 * ridge, light + 0.08 * ridge
    elif name == "body_teal":
        at = point.z
        deep = (0.25 + bump(at - 0.47, 0.07) + 1.2 * bump(at - 0.12, 0.06) +
                0.8 * bump(at - 0.83, 0.05))
        round_ = math.atan2(point.x, abs(point.y) - 0.088)
        ridge = broken * math.sin(at * 112.0 + 2.4 * round_ + 9.0 * grain)
        out += 0.0055 * deep * ridge
        light += 0.08 * deep * ridge
        # Worn pale on the thighs and knees, dark along the seams.
        if normal.x > 0.0:
            light += 0.40 * normal.x * (bump(at - 0.70, 0.13) +
                                        0.7 * bump(at - 0.47, 0.06))
        light -= 0.30 * bump(normal.x + 0.05, 0.12) * (
            1.0 if abs(point.y) > 0.1 else 0.4)
    elif name.startswith("body_red"):
        out += 0.0035 * rough
        light += 0.12 * rough - 0.25 * bump(abs(point.y) - 0.128, 0.008)
    elif name == "head_skin":
        light = 1.0 + 0.04 * grain - 0.12 * bump(point.z - 1.43, 0.03)
    elif name.startswith("arm"):
        light = 1.0 + 0.05 * rough
    elif name.startswith("shoe") and name.endswith("white"):
        x = point.x
        # Tongue and laces, and a coloured heel.
        if point.z > 0.05 and 0.03 < x < 0.115 and abs(
                abs(point.y) - 0.09) < 0.02:
            light -= 0.28 * (0.5 + 0.5 * math.sin(x * 330.0))
        light -= 0.30 * bump(x - 0.125, 0.005) + 0.45 * bump(x + 0.08, 0.02)
    return out, max(light, 0.15)


# The bones that a kind of garment follows. Others go by FOLLOWS.
WORN = {"top": TORSO + ("upperl", "forel", "upperr", "forer"),
        "knit": ("chest", "spine", "upperl", "upperr"),
        "trousers": ("pelvis", "spine", "thighl", "calfl", "thighr", "calfr"),
        "belt": ("pelvis", "spine"), "neckwear": ("chest", "neck"),
        "bare": None, "hair": ("head", "neck", "chest"),
        "straps": TORSO[1:], "vest": TORSO[1:], "bib": TORSO[1:],
        "label": TORSO[1:], "kit": TORSO[1:], "gear": ("pelvis",),
        "patch": ("upperl", "upperr"),
        "bag": ("pelvis",), "mail": ("pelvis",)}


def drape(style, part, how, point, normal):
    """fold(), for the garments of everybody but the student."""
    grain = noise.noise(point * 9.0)
    rough = noise.noise(point * 23.0 + Vector((4.0, 1.0, 7.0)))
    broken = min(max(0.75 + 1.9 * noise.noise(
        point * 14.0 + Vector((9.0, 3.0, 5.0))), 0.0), 1.6)
    out, light = 0.0, 1.0 + 0.10 * grain
    side = "l" if point.y > 0.0 else "r"
    around = math.atan2(point.y, point.x)
    if style == "top":
        t, _ = along_bone("upper" + side, point)
        s, _ = along_bone("fore" + side, point)
        end, hem = how.get("cuff", 0.45), how.get("hem", 0.0)
        if abs(point.y) > 0.19 + how.get("stout", 0.0):
            length = 0.27 * t if t < 1.0 else 0.27 + 0.24 * s
            round_ = math.atan2(point.x, normal.z + 0.3 * grain)
            deep = broken * (0.2 + 0.9 * bump(length - 0.26, 0.05) +
                             0.8 * bump(length - end + 0.03, 0.035))
            ridge = math.sin(length * 112.0 + 2.6 * round_ + 9.0 * grain)
            if length < end:
                out += 0.0055 * deep * ridge
                light += 0.09 * deep * ridge
            else:
                light -= 0.12
            light -= 0.35 * bump(length - end + 0.006, 0.005)
        else:
            low = bump(point.z - 0.98, 0.08)
            pit = bump(abs(point.y) - 0.15, 0.05) * bump(point.z - 1.25, 0.09)
            ridge = broken * math.sin(point.z * 82.0 + 12.0 * grain +
                                      3.0 * abs(point.y) / 0.17)
            out += 0.006 * (0.3 + low + pit) * ridge
            light += 0.07 * (0.4 + low + pit) * ridge
            if point.z < how.get("under", 0.0) and (
                    point.z < 1.09 or point.x > 0.0 and abs(point.y) < 0.12):
                out -= 0.012            # under the bib
            if hem:
                light -= 0.3 * bump(point.z - hem, 0.006)
            if point.x > 0.0 and how.get("placket"):
                light -= 0.35 * bump(abs(point.y) - 0.017, 0.004)
        light -= 0.25 * bump(abs(point.y) - 0.185, 0.006)
        # Darker than the cap over it, but not where it is cream.
        light *= 1.0 - how.get("deep", 0.0)
    elif style == "trousers":
        at, hem = point.z, how.get("leg", 0.055)
        round_ = math.atan2(point.x, abs(point.y) - 0.088)
        deep = (0.3 + bump(at - 0.47, 0.07) + bump(at - hem - 0.05, 0.05) +
                0.8 * bump(at - 0.83, 0.05))
        ridge = broken * math.sin(at * 106.0 + 2.4 * round_ + 9.0 * grain)
        out += 0.006 * deep * ridge
        if how.get("tuck"):             # under a long tunic
            out -= 0.024 * soft(at, how["tuck"], how["tuck"] + 0.05)
        light += 0.09 * deep * ridge - 0.3 * bump(at - hem - 0.018, 0.005)
        light -= 0.25 * bump(normal.x + 0.05, 0.12) * (
            1.0 if abs(point.y) > 0.1 else 0.4)
        light += 0.22 * max(normal.x, 0.0) * bump(at - 0.62, 0.17)
    elif style == "skirt":
        fall = soft(-point.z, -0.99, -0.6)
        wave = around * how.get("pleats", 11.0) + 5.0 * grain + 2.0 * point.z
        ridge = math.sin(wave) + 0.4 * math.sin(2.3 * wave + 1.0)
        out += how.get("full", 0.014) * fall * ridge
        light += 0.16 * (0.3 + fall) * ridge
        hem = how.get("leg", 0.5)
        light -= 0.3 * bump(point.z - hem - 0.025, 0.006)
        if how.get("open") and point.x > 0.0:
            light -= 0.6 * bump(point.y + 0.03, 0.006)
    elif style == "apron":
        fall = soft(-point.z, -0.95, -0.55)
        ridge = math.sin(around * 9.0 + 5.0 * grain + 2.0 * point.z)
        out += 0.009 * fall * ridge
        light += 0.13 * (0.3 + fall) * ridge + 0.05 * rough
    elif style == "bag":
        out, light = 0.003 * rough, light + 0.14 * rough + 0.06 * grain
        light -= 0.3 * bump(point.z - 0.885, 0.004)
    elif style == "vest":
        # Stiff, with panels, and pouches in front.
        out += 0.0025 * rough
        light += 0.10 * rough - 0.4 * bump(abs(point.y) - 0.012, 0.003) * (
            1.0 if point.x > 0.0 else 0.0)
        if point.x > 0.05 and 1.02 < point.z < 1.11:
            out += 0.010 * soft(math.sin(abs(point.y) * 60.0), 0.1, 0.5)
            light -= 0.3 * bump(point.z - 1.085, 0.004)
    elif style == "toque":
        ridge = math.sin(around * 20.0 + 1.5 * grain)
        full = soft(point.z, 1.685, 1.72)
        out += 0.0045 * full * ridge
        light += 0.13 * full * ridge - 0.25 * bump(point.z - 1.69, 0.006)
    elif style == "worn":
        # Trainers that have walked: grey at the toe and along the sole.
        light -= 0.30 * soft(rough, -0.1, 0.5) + 0.25 * soft(
            -point.z, -0.055, -0.03) + 0.2 * soft(point.x, 0.14, 0.19)
        if point.z > 0.05 and 0.03 < point.x < 0.11 and abs(
                abs(point.y) - 0.09) < 0.02:
            light -= 0.3 * (0.5 + 0.5 * math.sin(point.x * 330.0))
    elif style == "beard":
        light += 0.5 * noise.noise(point * 120.0) + 0.3 * rough
        out = 0.0025 * noise.noise(point * 150.0)
    elif style == "neckwear":
        ridge = math.sin(36.0 * math.hypot(point.x, point.y) + 9.0 * grain +
                         60.0 * point.z + 1.2 * around)
        out, light = 0.004 * ridge, light + 0.13 * ridge
    elif style == "wrap":
        # Folds from the forehead back to the knot, or down to the neck.
        way = Vector((point.x + 0.13, point.y, point.z - 1.53))
        fan = math.atan2(way.z, abs(way.y) + 0.01)
        ridge = broken * math.sin(fan * 15.0 + 5.0 * grain)
        out, light = 0.0032 * ridge, light + 0.12 * ridge
    elif style == "straw":
        away = Vector((point.x + 0.015, point.y))
        far, turn = away.length, math.atan2(away.y, away.x)
        brim = soft(far, 0.12, 0.25)
        out += (0.011 * math.sin(3.0 * turn + 0.6) + 0.006 *
                math.sin(5.0 * turn)) * brim * (1.0 if normal.z > 0.0 else -1.0)
        plait = math.sin(far * 433.0)
        light += 0.13 * plait * (0.6 + 0.4 * math.sin(
            turn * 70.0 + 3.1 * math.floor(far * 69.0)))
        light += 0.10 * math.sin(far * 108.0) + 0.10 * rough
        light -= 0.35 * bump(far - 0.244, 0.006)
    elif style == "knit":
        # Lace: rows of holes, more of them to the scalloped edge.
        rows = math.sin(point.z * 190.0) * math.sin(around * 26.0)
        low = soft(-point.z, -1.36, -1.2)
        light += -0.30 * max(rows, 0.0) * (0.35 + 0.65 * low)
        out += 0.004 * rows + 0.008 * low * math.sin(around * 13.0)
    elif style == "wood":
        along = point.x if abs(normal.y) + abs(normal.z) > 0.5 else point.y
        light += 0.22 * noise.noise(Vector((along * 6.0, point.y * 90.0,
                                            point.z * 90.0)))
        light += 0.15 * noise.noise(Vector((round(point.z * 18.0), point.y * 7,
                                            along * 1.5)))
    elif style == "fruit":
        light += 0.25 * noise.noise(Vector((point.x * 9, point.y * 9, 3.0)))
    elif style == "leafy":
        light += 0.55 * noise.noise(point * 26.0) + 3.0 * (point.z + 0.12)
    elif style == "crust":
        cuts = math.sin(point.x * 82.0 + 30.0 * point.y)
        light += 0.45 * soft(cuts, 0.3, 0.9) + 0.3 * grain
    elif style == "canvas":
        ridge = broken * math.sin(point.x * 34.0 + point.z * 30.0 +
                                  14.0 * grain)
        out, light = 0.005 * ridge, light + 0.10 * ridge
        light -= 0.25 * bump(point.z + 0.205, 0.004)
    elif style == "leather":
        out, light = 0.002 * rough, light + 0.12 * rough
        edge = how.get("flap")
        if edge:
            light -= 0.4 * bump(point.z - edge, 0.006)
    elif style == "cap":
        turn = math.atan2(point.y, point.x + 0.018)
        light -= 0.35 * bump(math.sin(3.0 * turn), 0.09) * (
            1.0 if point.z < 1.688 else 0.0)
    elif style == "ring":
        far = math.hypot(point.x, point.y / 1.06)
        light -= 0.35 * bump(far - 0.262, 0.003)
        out += 0.0025 * math.sin(around * 60.0) * bump(far - 0.2, 0.02)
        light += 0.12 * math.sin(around * 60.0) * bump(far - 0.2, 0.02)
    elif style == "cloth":              # a parasol's
        far = math.hypot(point.x, point.y)
        light -= 0.20 * bump(far - 0.355, 0.004) + 0.10 * (1.0 - far / 0.4)
    elif part == "head_skin":
        light = 1.0 + 0.04 * grain - 0.12 * bump(point.z - 1.43, 0.03)
        if how.get("lines"):            # an old face
            light -= 0.10 * how["lines"] * (0.5 + 0.5 * math.sin(
                point.z * 520.0)) * soft(point.z, 1.585, 1.6) * soft(
                    -point.z, -1.63, -1.615)
    elif part.endswith("skin"):
        light = 1.0 + 0.05 * rough
    return out, max(light, 0.15)


DOTS = [Vector((math.sqrt(1.0 - (0.03 + 0.97 * (k + 0.5) / 22) ** 2) *
                math.cos(k * 2.39996), math.sqrt(1.0 - (
                    0.03 + 0.97 * (k + 0.5) / 22) ** 2) *
                math.sin(k * 2.39996), 0.03 + 0.97 * (k + 0.5) / 22))
        for k in range(22)]


def printed(name, part, point):
    """How much of a garment's second colour there is here: stripes and
    dots."""
    if (name, part) == ("kid", "body_red"):
        t, _ = along_bone("upper" + ("l" if point.y > 0.0 else "r"), point)
        at = (0.045 + 0.27 * t if abs(point.y) > 0.185 else
              1.405 - point.z)
        return soft(math.sin(at * 2.0 * math.pi / 0.092 - 1.9), -0.12, 0.12)
    if name.startswith("courier") and part == "head_red":
        # The front of the cap.
        way = math.atan2(point.y, point.x + 0.018)
        return soft(-abs(way), -0.98, -0.94) * soft(point.x, 0.0, 0.004)
    if (name, part) == ("courier_man", "body_red"):
        # The sleeves, from the shoulder seam to the cuffs.
        t, _ = along_bone("fore" + ("l" if point.y > 0.0 else "r"), point)
        return soft(abs(point.y), 0.196, 0.202) * soft(-t, -0.80, -0.78)
    if (name, part) == ("courier_woman", "body_red"):
        # Hems of the sleeves, and piping along the shoulders.
        t, _ = along_bone("upper" + ("l" if point.y > 0.0 else "r"), point)
        hem = soft(0.27 * t, 0.128, 0.132) if abs(point.y) > 0.19 else 0.0
        pipe = soft(-abs(point.x + 0.008), -0.017, -0.013) * soft(
            point.z, 1.27, 1.28) * soft(abs(point.y), 0.05, 0.055)
        return max(hem, pipe)
    if part == "body_check":
        # Small checks, one tone over another where the bands cross.
        round_ = math.atan2(point.x, abs(point.y) - 0.088) * 0.065
        at = [soft(math.sin(k * 2.0 * math.pi / 0.044), -0.2, 0.2)
              for k in (point.z, round_)]
        return 0.5 * (at[0] + at[1])
    if (name, part) == ("medic_man", "body_orange"):
        # A navy yoke over the shoulders, waistband and cuffs.
        t, _ = along_bone("fore" + ("l" if point.y > 0.0 else "r"), point)
        if abs(point.y) > 0.3:
            return soft(t, 0.72, 0.74)
        yoke = soft(point.z + 0.12 * abs(point.y), 1.306, 1.312)
        return max(yoke, soft(-point.z, -0.975, -0.968))
    if (name, part) == ("medic_woman", "body_orange"):
        # The cuffs.
        t, _ = along_bone("fore" + ("l" if point.y > 0.0 else "r"), point)
        return soft(t, 0.60, 0.62) if abs(point.y) > 0.21 else 0.0
    if part == "body_vest":
        return max(soft(-abs(point.z - at), -0.021, -0.017)
                   for at in (1.005, 1.155))
    if (name, part) == ("chef_man", "body_white"):
        # Red piping: the cuffs and the edge of the front.
        t, _ = along_bone("fore" + ("l" if point.y > 0.0 else "r"), point)
        cuff = soft(t, 0.56, 0.58) if abs(point.y) > 0.3 else 0.0
        edge = soft(-abs(point.y + 0.083), -0.006, -0.003) * (
            1.0 if point.x > 0.03 else 0.0)
        return max(cuff, edge)
    if (name, part) == ("swimmer", "prop_ring"):
        return soft(math.sin(4.0 * math.atan2(point.y, point.x) + 0.8),
                    -0.06, 0.06)
    if (name, part) == ("swimmer", "body_blue"):
        away = abs(point.x + 0.004)
        return (soft(-away, -0.022, -0.017) if abs(point.y) > 0.11 else 0.0)
    if (name, part) == ("grower", "head_orange"):
        way = Vector(((point.x + 0.02) / 0.115, point.y / 0.095,
                      (point.z - 1.58) / 0.107)).normalized()
        return max(soft(way.dot(dot), 0.984, 0.988) for dot in DOTS)
    return 0.0


def hair_of(name):
    """The strands of somebody's hair, in the head's place: lists of points,
    their thickness and how light each is."""
    pick = random.Random(name)
    middle, size = Vector((-0.016, 0.0, 1.574)), Vector((0.104, 0.083, 0.097))
    strands = []

    def on_scalp(way, lift):
        way = way.normalized()
        far = 1.0 / math.sqrt(sum((way[k] / size[k]) ** 2 for k in range(3)))
        return middle + way * (far + lift)

    if name == "student":
        for side in (1.0, -1.0):
            root = Vector((-0.045, side * 0.062, 0.058))
            tie = on_scalp(root, 0.004)
            for k in range(210):
                # From the parting or the hairline, back to the tie.
                if k % 2:
                    a = math.radians(-20.0 + 185.0 * pick.random())
                    start = Vector((math.cos(a) * 0.1, side * 0.0035,
                                    math.sin(a) * 0.095))
                    if start.z < -0.02 and start.x > 0.0:
                        continue
                else:
                    a = math.radians(12.0 + 168.0 * pick.random())
                    start = Vector((math.cos(a) * 0.09, side * math.sin(a) *
                                    0.075, 0.034 - 0.075 * max(
                                        0.0, -math.cos(a))))
                line = []
                for j in range(9):
                    t = j / 8.0
                    lift = 0.003 + 0.009 * math.sin(math.pi * t) * (
                        0.6 + 0.6 * pick.random())
                    line.append(on_scalp(start.lerp(root, t), lift))
                strands.append((line, 0.0026, 0.55 + 0.9 * pick.random()))
            # The puff: loose curls that spring from the tie.
            heart = tie + Vector((-0.014, side * 0.030, 0.026))
            for k in range(330):
                way = Vector((pick.gauss(0, 1), pick.gauss(0, 1),
                              pick.gauss(0, 1))).normalized()
                long = 0.040 + 0.030 * pick.random()
                one = way.orthogonal().normalized()
                two = way.cross(one)
                spin, start = 5.0 + 5.0 * pick.random(), 6.3 * pick.random()
                line = []
                for j in range(13):
                    t = j / 12.0
                    wide = 0.0075 * min(1.0, 2.0 * t)
                    line.append(heart + way * (0.012 + long * t) + wide * (
                        one * math.cos(start + spin * 2.0 * t) +
                        two * math.sin(start + spin * 2.0 * t)))
                strands.append((line, 0.0026, 0.5 + 1.1 * pick.random()))
    elif name == "sunhat":
        # Long: from the parting over the ears and down the back.
        for k in range(420):
            side = 1.0 if k % 2 else -1.0
            a = math.radians(-8.0 + 150.0 * pick.random())
            start = Vector((math.cos(a) * 0.09, side * 0.003,
                            math.sin(a) * 0.09))
            wide = 0.012 + 0.088 * pick.random()
            ear = Vector((-0.02 - 0.075 * (1.0 - wide / 0.1), side * 0.075,
                          -0.01))
            line = [on_scalp(start.lerp(ear, t / 5.0), 0.005 +
                             0.006 * math.sin(math.pi * t / 5.0))
                    for t in range(6)]
            tip = Vector((-0.135 - 0.02 * pick.random(), side * wide,
                          1.20 + 0.05 * pick.random()))
            first = line[-1]
            for j in range(1, 9):
                t = j / 8.0
                point = first.lerp(tip, t)
                point.x -= 0.022 * math.sin(math.pi * t)
                point.y += 0.008 * math.sin(9.0 * t + side + 4.0 * wide / 0.1)
                line.append(point)
            strands.append((line, 0.0034, 0.55 + 0.9 * pick.random()))
    elif name == "swimmer":
        # Short curls.
        for k in range(900):
            way = Vector((pick.gauss(0, 1), pick.gauss(0, 1),
                          abs(pick.gauss(0, 1)) + 0.05)).normalized()
            if way.x > 0.45 and way.z < 0.55 or way.z < 0.25 and way.x > -0.2:
                continue
            root = on_scalp(Vector((way.x * 0.1, way.y * 0.08,
                                    way.z * 0.095)), 0.001)
            one = way.orthogonal().normalized()
            two = way.cross(one)
            start = 6.3 * pick.random()
            line = [root + way * 0.011 * (j / 6.0) + 0.0055 * (
                one * math.cos(start + 1.3 * j) +
                two * math.sin(start + 1.3 * j)) for j in range(7)]
            strands.append((line, 0.0022, 0.6 + 0.9 * pick.random()))
    elif name == "grower":
        # What the headscarf leaves out: a fringe, and locks by the ears.
        for k in range(130):
            side = 1.0 if k % 2 else -1.0
            a = math.radians(4.0 + 66.0 * pick.random())
            start = Vector((math.cos(a) * 0.088, side * math.sin(a) * 0.08,
                            0.062 - 0.02 * a))
            end = Vector((math.cos(a + 0.5) * 0.095,
                          side * math.sin(a + 0.5) * 0.085,
                          0.028 - 0.055 * a * pick.random()))
            strands.append(([on_scalp(start.lerp(end, j / 6.0), 0.004 +
                                      0.008 * math.sin(math.pi * j / 6.0))
                             for j in range(7)], 0.003,
                            0.6 + 0.9 * pick.random()))
    elif name in ("courier_man", "police_man", "postal_man"):
        # Cropped: what the cap leaves out, at the sides and the nape.
        for k in range(520):
            a = math.radians(75.0 + 210.0 * pick.random())
            high = 0.018 - 0.062 * pick.random()
            line = [on_scalp(Vector((math.cos(a) * 0.1, math.sin(a) * 0.082,
                                     high - 0.014 * t)), 0.001 + 0.005 * t)
                    for t in (0.0, 0.5, 1.0)]
            strands.append((line, 0.0026, 0.55 + 0.9 * pick.random()))
    elif name == "courier_woman":
        # Drawn back under the cap, and a tail that swings behind.
        root = Vector((-0.1, 0.0, 0.004))
        for k in range(260):
            side = 1.0 if k % 2 else -1.0
            a = math.radians(38.0 + 140.0 * pick.random())
            start = Vector((math.cos(a) * 0.095, side * math.sin(a) * 0.08,
                            0.028 - 0.070 * pick.random() * soft(a, 1.0, 1.7)))
            strands.append(([on_scalp(start.lerp(root, j / 7.0), 0.003 +
                                      0.006 * math.sin(math.pi * j / 7.0))
                             for j in range(8)], 0.0027,
                            0.6 + 0.8 * pick.random()))
        for k in range(330):
            turn = 6.3 * pick.random()
            wide = math.sqrt(pick.random())
            long = 0.85 + 0.3 * pick.random()
            line = []
            for j in range(12):
                t = j / 11.0
                full = 0.012 + 0.026 * math.sin(math.pi * min(
                    0.12 + 0.85 * t, 1.0))
                middle_ = Vector((
                    -0.142 - 0.115 * math.sin(1.9 * t * long),
                    0.014 * math.sin(3.0 * t), 1.578 + 0.028 * math.sin(
                        2.6 * t) - 0.24 * (t * long) ** 1.6))
                line.append(middle_ + full * wide * Vector((
                    0.55 * math.cos(turn), math.sin(turn + 0.7 * t),
                    0.8 * math.cos(turn))))
            strands.append((line, 0.0032, 0.6 + 0.8 * pick.random()))
    elif name == "parasol":
        # Swept back from the forehead into a bun.
        root = Vector((-0.085, 0.0, 0.045))
        for k in range(460):
            a = math.pi * (2.0 * pick.random() - 1.0)
            high = 0.044 - 0.06 * soft(abs(a), 0.7, 1.6)
            start = Vector((math.cos(a) * 0.092, math.sin(a) * 0.078, high))
            top = Vector((0.0, start.y * 0.8, 0.09))
            line = []
            for j in range(9):
                t = j / 8.0
                line.append(on_scalp(start.lerp(top, 2.0 * t * (1.0 - t) *
                                                max(math.cos(a), 0.0)
                                                ).lerp(root, t * t),
                                     0.004 + 0.007 * math.sin(math.pi * t)))
            strands.append((line, 0.0028, 0.72 + 0.4 * pick.random()))
        heart, axis = on_scalp(root, 0.022), Vector((-0.8, 0.0, 0.6))
        one = Vector((0.0, 1.0, 0.0))
        two = axis.cross(one)
        for k in range(230):
            lean = (pick.random() - 0.5) * 2.0
            wide = 0.042 * math.sqrt(max(1.0 - (0.8 * lean) ** 2, 0.05))
            start = 6.3 * pick.random()
            strands.append(([heart + axis * (0.030 * lean + 0.004 * math.sin(
                2.0 * start + 0.9 * j)) + wide * (
                    one * math.cos(start + 0.4 * j) +
                    two * math.sin(start + 0.4 * j)) for j in range(9)],
                            0.0036, 0.68 + 0.45 * pick.random()))
        for k in range(60):
            start = 6.3 * pick.random()
            strands.append(([heart + axis * (0.036 - 0.006 * j / 6.0) +
                             0.034 * j / 6.0 * (
                                 one * math.cos(start + 0.35 * j) +
                                 two * math.sin(start + 0.35 * j))
                             for j in range(7)], 0.004,
                            0.68 + 0.45 * pick.random()))
    elif name == "kid":
        # What the cap leaves out: a fringe and a ragged nape.
        for k in range(420):
            a = math.pi * (2.0 * pick.random() - 1.0)
            front = 1.0 - soft(abs(a), 0.7, 1.2)
            long = 0.026 + 0.050 * (1.0 - front) + 0.018 * pick.random()
            if 1.35 < abs(a) < 1.75:
                long *= 0.6
            drift = 0.25 * (pick.random() - 0.3)
            line = []
            for j in range(6):
                t = j / 5.0
                line.append(on_scalp(Vector((
                    math.cos(a + drift * t) * 0.1,
                    math.sin(a + drift * t) * 0.082, 0.024 - long * t)),
                                     0.004 + 0.006 * t))
            strands.append((line, 0.003, 0.55 + 0.9 * pick.random()))
    elif name in ("shopper", "chef_man"):
        # A fringe from ear to ear round a bald head, and a moustache.
        for k in range(620):
            a = math.radians(72.0 + 216.0 * pick.random())
            high = -0.045 + 0.062 * pick.random()
            drift = 0.30 * (1.0 if a < math.pi else -1.0)
            line = []
            for j in range(6):
                t = j / 5.0
                line.append(on_scalp(Vector((
                    math.cos(a + drift * t) * 0.1,
                    math.sin(a + drift * t) * 0.082, high - 0.022 * t)),
                                     0.002 + 0.013 * math.sin(2.2 * t)))
            strands.append((line, 0.0030, 0.75 + 0.35 * pick.random()))
        for k in range(120):
            side = 1.0 if k % 2 else -1.0
            low = 0.010 * pick.random()
            strands.append(([Vector((
                0.113 - 0.020 * t * t + 0.004 * math.sin(math.pi * t),
                side * (0.002 + 0.046 * t),
                1.5005 - low - 0.014 * t * t - 0.006 * t))
                             for t in (0.0, 0.2, 0.4, 0.6, 0.8, 1.0)], 0.0036,
                            0.75 + 0.35 * pick.random()))
    elif name == "medic_man":
        # Full short curls down to the collar, sideburns and a moustache.
        for k in range(2100):
            way = Vector((pick.gauss(0, 1), pick.gauss(0, 1),
                          pick.gauss(0, 1) + 0.5)).normalized()
            if way.x > 0.34 + 0.30 * max(way.z, 0.0) or way.z < (
                    -0.60 if way.x < -0.35 else -0.10 - 0.3 * way.x):
                continue
            root = on_scalp(Vector((way.x * 0.1, way.y * 0.082,
                                    way.z * 0.095)), 0.006)
            one = way.orthogonal().normalized()
            two = way.cross(one)
            start = 6.3 * pick.random()
            line = [root + way * 0.017 * (j / 6.0) + 0.006 * (
                one * math.cos(start + 1.2 * j) +
                two * math.sin(start + 1.2 * j)) for j in range(7)]
            strands.append((line, 0.0026, 0.5 + 1.0 * pick.random()))
        for k in range(240):
            side = 1.0 if k % 2 else -1.0
            low = 0.066 * pick.random()
            at = 0.022 + 0.026 * (pick.random() - 0.35)
            line = [on_scalp(Vector((at + 0.004 * t, side * 0.08,
                                     0.012 - low - 0.012 * t)),
                             0.002 + 0.006 * t) for t in (0.0, 0.5, 1.0)]
            strands.append((line, 0.0026, 0.55 + 0.9 * pick.random()))
        for k in range(170):
            side = 1.0 if k % 2 else -1.0
            low = 0.012 * pick.random()
            strands.append(([Vector((
                0.114 - 0.020 * t * t + 0.004 * math.sin(math.pi * t),
                side * (0.002 + 0.044 * t),
                1.5010 - low - 0.020 * t * t - 0.004 * t))
                             for t in (0.0, 0.2, 0.4, 0.6, 0.8, 1.0)], 0.0036,
                            0.55 + 0.7 * pick.random()))
    elif name == "medic_woman":
        # Full on top, swept aside in front, and ends that flip up and out.
        for k in range(900):
            side = 1.0 if k % 2 else -1.0
            a = math.radians(4.0 + 150.0 * pick.random())
            start = Vector((math.cos(a) * 0.09, 0.014, math.sin(a) * 0.09))
            to = math.radians(48.0 + 132.0 * pick.random())
            fringe = a < 0.75 and pick.random() < 0.5
            if fringe:
                to = math.radians(14.0 + 40.0 * pick.random())
            end = Vector((math.cos(to) * 0.1, side * math.sin(to) * 0.083,
                          0.004 if fringe else -0.020))
            line = []
            for j in range(8):
                t = j / 7.0
                line.append(on_scalp(start.lerp(end, t), 0.006 + 0.020 *
                                     math.sin(0.62 * math.pi * t)))
            if not fringe:
                last = line[-1]
                out = Vector((last.x + 0.016, last.y)).normalized()
                low = 0.078 + 0.014 * pick.random()
                far = 0.034 + 0.016 * pick.random()
                for j in range(1, 9):
                    t = j / 8.0
                    turn = 1.35 * math.pi * t
                    away = far * max(t - 0.35, 0.0) / 0.65
                    line.append(Vector((
                        last.x + out.x * away, last.y + out.y * away,
                        last.z - low * math.sin(min(turn, 0.5 * math.pi)) +
                        0.026 * soft(t, 0.55, 1.0))))
            strands.append((line, 0.0032, 0.55 + 0.9 * pick.random()))
    elif name == "postal_woman":
        # Drawn back through the visor into a thick plait.
        root = Vector((-0.1, 0.0, -0.012))
        for k in range(620):
            side = 1.0 if k % 2 else -1.0
            a = math.radians(2.0 + 170.0 * pick.random())
            high = 0.062 * pick.random() ** 0.5 if k % 3 else -0.03
            if high < 0.0 and a < 1.2:
                high = 0.03
            start = Vector((math.cos(a) * 0.092, side * math.sin(a) * 0.078,
                            high))
            top = Vector((0.0, start.y * 0.9, 0.09))
            line = []
            for j in range(10):
                t = j / 9.0
                line.append(on_scalp(start.lerp(
                    top, 2.0 * t * (1.0 - t) * max(math.cos(a), 0.0)).lerp(
                        root, t * t), 0.004 + 0.007 * math.sin(math.pi * t)))
            strands.append((line, 0.003, 0.6 + 0.8 * pick.random()))
        for k in range(270):
            lock = 2.0 * math.pi * (k % 3) / 3.0
            turn, wide = 6.3 * pick.random(), math.sqrt(pick.random())
            long = 0.92 + 0.08 * pick.random()
            line = []
            for j in range(26):
                t = j / 25.0 * long
                full = 0.017 * (1.0 - 0.45 * t) * (
                    1.0 if t < 0.93 else 0.6 + 4.0 * (t - 0.93))
                at = Vector((
                    -0.130 - 0.040 * math.sin(2.2 * t) + 0.012 * math.sin(
                        2.0 * (22.0 * t + lock)),
                    0.021 * (1.0 - 0.4 * t) * math.sin(22.0 * t + lock),
                    1.565 - 0.30 * t))
                line.append(at + full * wide * Vector((
                    0.8 * math.cos(turn), math.sin(turn), 0.0)))
            strands.append((line, 0.0034, 0.6 + 0.8 * pick.random()))
    elif name in ("chef_woman", "police_woman"):
        # Drawn back under the hat into a low bun: of curls, or wound.
        curly = name == "chef_woman"
        root = Vector((-0.095, 0.0, -0.028))
        for k in range(300):
            side = 1.0 if k % 2 else -1.0
            a = math.radians(38.0 + 140.0 * pick.random())
            start = Vector((math.cos(a) * 0.095, side * math.sin(a) * 0.08,
                            0.026 - 0.066 * pick.random() * soft(a, 1.0, 1.7)))
            wave = 0.004 * curly
            strands.append(([on_scalp(start.lerp(root, j / 9.0), 0.004 +
                                      0.006 * math.sin(math.pi * j / 9.0) +
                                      wave * math.sin(2.4 * j + 5.0 * a))
                             for j in range(10)], 0.0028,
                            0.6 + 0.8 * pick.random()))
        heart, axis = on_scalp(root, 0.030), Vector((-0.95, 0.0, 0.3))
        one = Vector((0.0, 1.0, 0.0))
        two = axis.cross(one)
        for k in range(420 if curly else 280):
            if curly:
                way = Vector((pick.gauss(0, 1), 1.25 * pick.gauss(0, 1),
                              pick.gauss(0, 1))).normalized()
                first = way.orthogonal().normalized()
                second = way.cross(first)
                start = 6.3 * pick.random()
                line = [heart + way * (0.012 + 0.044 * j / 9.0) + 0.0075 * (
                    first * math.cos(start + 1.2 * j) +
                    second * math.sin(start + 1.2 * j)) for j in range(10)]
            else:
                lean = 2.0 * pick.random() - 1.0
                wide = 0.044 * math.sqrt(max(1.0 - (0.85 * lean) ** 2, 0.05))
                start = 6.3 * pick.random()
                line = [heart + axis * (0.032 * lean + 0.004 * math.sin(
                    2.0 * start + 0.9 * j)) + wide * (
                        one * math.cos(start + 0.4 * j) +
                        two * math.sin(start + 0.4 * j)) for j in range(9)]
            strands.append((line, 0.0032, 0.6 + 0.8 * pick.random()))
    return strands


def strands_mesh(strands):
    """Thin tubes, with each one's lightness."""
    points, faces, shades = [], [], []
    for line, thick, shade in strands:
        for i, p in enumerate(line):
            way = (line[min(i + 1, len(line) - 1)] - line[max(i - 1, 0)])
            one = way.orthogonal().normalized()
            two = way.normalized().cross(one)
            r = thick * (1.0 if i < len(line) - 1 else 0.4)
            points += [p + one * r, p + two * r, p - one * r, p - two * r]
            shades += [shade] * 4
            if i:
                b = len(points) - 8
                faces += [(b + k, b + (k + 1) % 4, b + 4 + (k + 1) % 4,
                           b + 4 + k) for k in range(4)]
    mesh = bpy.data.meshes.new("hair")
    mesh.from_pydata(points, [], faces)
    return mesh, shades


# roughness, sheen, coat, and the weave: threads a metre and how deep.
SURFACES = {"yellow": (0.9, 0.12, 0.0, 330.0, 0.25),
            "teal": (0.85, 0.15, 0.0, 420.0, 0.35),
            "red": (0.62, 0.1, 0.0, 260.0, 0.3),
            "straps": (0.7, 0.1, 0.0, 260.0, 0.4),
            "skin": (0.47, 0.0, 0.0, 0.0, 0.0),
            "hair": (0.42, 0.0, 0.0, 0.0, 0.0),
            "scalp": (0.7, 0.0, 0.0, 0.0, 0.0),
            "black": (0.1, 0.0, 0.5, 0.0, 0.0),
            "eyewhite": (0.25, 0.0, 0.3, 0.0, 0.0),
            "white": (0.45, 0.0, 0.15, 0.0, 0.0)}


# The same, by the kind of garment, for everybody but the student.
STUFF = {"top": (0.88, 0.12, 0.0, 380.0, 0.25),
         "trousers": (0.86, 0.12, 0.0, 420.0, 0.35),
         "skirt": (0.85, 0.14, 0.0, 420.0, 0.2),
         "neckwear": (0.75, 0.2, 0.0, 420.0, 0.2),
         "wrap": (0.75, 0.2, 0.0, 420.0, 0.2),
         "straw": (0.8, 0.0, 0.0, 200.0, 0.6),
         "knit": (0.95, 0.2, 0.0, 200.0, 0.8),
         "straps": (0.7, 0.05, 0.0, 260.0, 0.3),
         "belt": (0.5, 0.0, 0.1, 0.0, 0.0),
         "wood": (0.75, 0.0, 0.0, 0.0, 0.0),
         "fruit": (0.22, 0.0, 0.4, 0.0, 0.0),
         "leafy": (0.55, 0.0, 0.0, 0.0, 0.0),
         "crust": (0.7, 0.0, 0.0, 150.0, 0.4),
         "canvas": (0.9, 0.1, 0.0, 260.0, 0.4),
         "leather": (0.45, 0.0, 0.15, 200.0, 0.2),
         "cap": (0.85, 0.12, 0.0, 420.0, 0.3),
         "ring": (0.18, 0.0, 0.7, 0.0, 0.0),
         "cloth": (0.6, 0.15, 0.0, 420.0, 0.1),
         "rubber": (0.33, 0.0, 0.25, 0.0, 0.0),
         "plastic": (0.25, 0.0, 0.5, 0.0, 0.0),
         "worn": (0.7, 0.0, 0.0, 0.0, 0.0),
         "beard": (0.75, 0.0, 0.0, 500.0, 0.8),
         "card": (0.62, 0.0, 0.05, 0.0, 0.0),
         "glass": (0.05, 0.0, 1.0, 0.0, 0.0),
         "apron": (0.85, 0.12, 0.0, 300.0, 0.3),
         "bib": (0.85, 0.12, 0.0, 300.0, 0.3),
         "vest": (0.72, 0.08, 0.0, 260.0, 0.35),
         "toque": (0.88, 0.12, 0.0, 420.0, 0.15),
         "patch": (0.7, 0.1, 0.0, 0.0, 0.0),
         "label": (0.5, 0.0, 0.0, 0.0, 0.0),
         "kit": (0.4, 0.0, 0.2, 0.0, 0.0),
         "gear": (0.4, 0.0, 0.2, 0.0, 0.0),
         "bag": (0.6, 0.0, 0.05, 200.0, 0.3),
         "mail": (0.6, 0.0, 0.0, 0.0, 0.0),
         "metal": (0.25, 0.0, 0.6, 0.0, 0.0)}


def surface(name, colour, stuff=None, second=None):
    """A matt or shining stuff whose colour follows the "light" of the mesh,
    darker in the hollows."""
    rough, sheen, coat, threads, deep = (
        stuff or SURFACES.get(name, (0.6, 0, 0, 0, 0)))
    made = vehicle["material"](name, colour, 0.0, rough, coat, 0.0)
    tree = made.node_tree
    shader = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
    light = tree.nodes.new("ShaderNodeAttribute")
    light.attribute_name = "light"
    hollow = tree.nodes.new("ShaderNodeAmbientOcclusion")
    hollow.inputs["Distance"].default_value = 0.16
    shade = vehicle["math_node"](
        tree, "MULTIPLY", light.outputs["Fac"], vehicle["math_node"](
            tree, "ADD", 0.25, vehicle["math_node"](
                tree, "MULTIPLY", 0.75, hollow.outputs["AO"])))
    scaled = tree.nodes.new("ShaderNodeVectorMath")
    scaled.operation = "SCALE"
    scaled.inputs[0].default_value = colour
    if second:
        mix = tree.nodes.new("ShaderNodeMix")
        mix.data_type = "RGBA"
        colours = [i for i in mix.inputs if i.type == "RGBA"]
        colours[0].default_value = (*colour, 1.0)
        colours[1].default_value = (*second, 1.0)
        amount = tree.nodes.new("ShaderNodeAttribute")
        amount.attribute_name = "printed"
        tree.links.new(amount.outputs["Fac"],
                       next(i for i in mix.inputs if i.type == "VALUE"))
        tree.links.new(next(o for o in mix.outputs if o.type == "RGBA"),
                       scaled.inputs[0])
    tree.links.new(shade, scaled.inputs["Scale"])
    tree.links.new(scaled.outputs["Vector"], shader.inputs["Base Color"])
    shader.inputs["Sheen Weight"].default_value = sheen
    shader.inputs["Sheen Roughness"].default_value = 0.4
    if name == "skin":
        shader.inputs["Subsurface Weight"].default_value = 0.15
        shader.inputs["Subsurface Radius"].default_value = (0.02, 0.008, 0.004)
    if deep:
        where = tree.nodes.new("ShaderNodeTexCoord")
        weave = tree.nodes.new("ShaderNodeTexVoronoi")
        weave.inputs["Scale"].default_value = threads / 3.0
        tree.links.new(where.outputs["Object"], weave.inputs["Vector"])
        raised = tree.nodes.new("ShaderNodeBump")
        raised.inputs["Strength"].default_value = deep
        raised.inputs["Distance"].default_value = 0.004
        tree.links.new(weave.outputs["Distance"], raised.inputs["Height"])
        tree.links.new(raised.outputs["Normal"], shader.inputs["Normal"])
    return made


# Colours in linear light. What nobody changes is in COMMON.
COMMON = {"black": (0.012, 0.010, 0.012), "eyewhite": (0.75, 0.74, 0.72),
          "white": (0.66, 0.66, 0.64), "cord": (0.85, 0.83, 0.76),
          "lace": (0.30, 0.30, 0.31)}
PEOPLE = {
    "student": {"skin": (0.235, 0.095, 0.045), "mouth": (0.22, 0.05, 0.04),
                "hair": (0.085, 0.040, 0.023), "scalp": (0.026, 0.013, 0.009),
                "brow": (0.012, 0.007, 0.005), "yellow": (0.93, 0.50, 0.025),
                "red": (0.66, 0.018, 0.016), "straps": (0.30, 0.008, 0.010),
                "teal": (0.010, 0.25, 0.29)},
    "sunhat": {"skin": (0.56, 0.27, 0.145), "mouth": (0.42, 0.07, 0.06),
               "hair": (0.075, 0.030, 0.016), "scalp": (0.03, 0.013, 0.008),
               "brow": (0.03, 0.014, 0.008), "coral": (0.88, 0.135, 0.075),
               "cream": (0.84, 0.70, 0.46), "yellow": (0.93, 0.56, 0.03),
               "flower": (0.42, 0.13, 0.02), "turquoise": (0.01, 0.42, 0.42)},
    "swimmer": {"skin": (0.135, 0.055, 0.028), "mouth": (0.14, 0.035, 0.03),
                "hair": (0.030, 0.019, 0.015), "scalp": (0.020, 0.012, 0.009),
                "brow": (0.010, 0.007, 0.006), "orange": (0.93, 0.25, 0.012),
                "blue": (0.018, 0.12, 0.52), "ring": (0.74, 0.016, 0.016),
                "valve": (0.80, 0.80, 0.78), "yellow": (0.93, 0.58, 0.03),
                "glass": (0.02, 0.16, 0.30)},
    "grower": {"skin": (0.52, 0.27, 0.155), "mouth": (0.45, 0.10, 0.08),
               "hair": (0.20, 0.062, 0.018), "scalp": (0.09, 0.03, 0.01),
               "brow": (0.10, 0.035, 0.012), "orange": (0.93, 0.25, 0.012),
               "green": (0.20, 0.46, 0.06), "blue": (0.030, 0.12, 0.38),
               "buckle": (0.75, 0.55, 0.20), "wood": (0.60, 0.37, 0.16),
               "red": (0.74, 0.022, 0.012), "leaf": (0.05, 0.24, 0.03),
               "boot": (0.72, 0.41, 0.04), "sole": (0.12, 0.05, 0.02)},
    "parasol": {"skin": (0.70, 0.43, 0.31), "mouth": (0.55, 0.16, 0.14),
                "hair": (0.80, 0.80, 0.82), "scalp": (0.55, 0.54, 0.54),
                "brow": (0.60, 0.59, 0.58), "pink": (0.86, 0.10, 0.23),
                "cream": (0.90, 0.80, 0.60), "rib": (0.80, 0.66, 0.42),
                "stick": (0.42, 0.20, 0.07), "knob": (0.88, 0.50, 0.05),
                "lavender": (0.33, 0.21, 0.62), "white": (0.84, 0.82, 0.78),
                "plum": (0.36, 0.03, 0.22), "sole": (0.09, 0.03, 0.05),
                "stocking": (0.74, 0.66, 0.60)},
    "kid": {"skin": (0.64, 0.37, 0.22), "mouth": (0.50, 0.12, 0.10),
            "hair": (0.045, 0.027, 0.020), "scalp": (0.025, 0.015, 0.012),
            "brow": (0.02, 0.012, 0.01), "blue": (0.018, 0.16, 0.66),
            "red": (0.76, 0.022, 0.016), "yellow": (0.93, 0.58, 0.03),
            "green": (0.05, 0.33, 0.08), "white": (0.80, 0.80, 0.78),
            "sole": (0.80, 0.80, 0.78)},
    "shopper": {"skin": (0.64, 0.36, 0.235), "mouth": (0.45, 0.12, 0.10),
                "hair": (0.80, 0.80, 0.80), "brow": (0.78, 0.78, 0.77),
                "magenta": (0.66, 0.028, 0.23), "navy": (0.028, 0.052, 0.15),
                "yellow": (0.90, 0.62, 0.10), "orange": (0.93, 0.29, 0.015),
                "teal": (0.012, 0.36, 0.36), "bread": (0.56, 0.27, 0.07),
                "red": (0.74, 0.022, 0.012), "leaf": (0.13, 0.42, 0.035),
                "boot": (0.16, 0.065, 0.028), "sole": (0.05, 0.025, 0.012)},
    "scarf": {"skin": (0.50, 0.255, 0.14), "mouth": (0.42, 0.08, 0.07),
              "brow": (0.02, 0.012, 0.01), "emerald": (0.006, 0.30, 0.14),
              "coral": (0.86, 0.16, 0.10), "belt": (0.50, 0.055, 0.04),
              "buckle": (0.85, 0.62, 0.22), "mustard": (0.78, 0.42, 0.025),
              "cream": (0.84, 0.73, 0.52), "sole": (0.70, 0.60, 0.42)},
}
# The couriers wear the red and cream of the delivery van.
LIVERY = {"red": (0.70, 0.018, 0.014), "cream": (0.86, 0.76, 0.55),
          "crust": (0.62, 0.31, 0.08), "cheese": (0.93, 0.58, 0.09),
          "salami": (0.55, 0.025, 0.015), "basil": (0.04, 0.25, 0.03),
          "board": (0.50, 0.32, 0.16), "lid": (0.88, 0.85, 0.76),
          "trainer": (0.66, 0.65, 0.61), "sole": (0.42, 0.40, 0.36)}
PEOPLE["courier_man"] = {
    **LIVERY, "skin": (0.27, 0.125, 0.065), "mouth": (0.24, 0.06, 0.05),
    "hair": (0.022, 0.015, 0.012), "scalp": (0.016, 0.011, 0.009),
    "beard": (0.022, 0.014, 0.011), "brow": (0.010, 0.007, 0.006),
    "charcoal": (0.040, 0.042, 0.050)}
PEOPLE["courier_woman"] = {
    **LIVERY, "skin": (0.60, 0.33, 0.205), "mouth": (0.48, 0.09, 0.08),
    "hair": (0.080, 0.036, 0.019), "scalp": (0.034, 0.017, 0.010),
    "brow": (0.03, 0.016, 0.010), "belt": (0.05, 0.025, 0.015),
    "navy": (0.030, 0.050, 0.115)}
# Those in uniform. The kitchen's white, red, green and slate; the police's navy
# and white, as on their boat.
KITCHEN = {"white": (0.80, 0.79, 0.75), "red": (0.66, 0.020, 0.016),
           "green": (0.030, 0.165, 0.060),
           "check": (0.70, 0.70, 0.68), "button": (0.03, 0.03, 0.035),
           "slate": (0.060, 0.080, 0.105), "wood": (0.66, 0.42, 0.19),
           "flour": (0.84, 0.80, 0.70), "clog": (0.030, 0.029, 0.032),
           "sole": (0.10, 0.09, 0.085)}
PEOPLE["chef_man"] = {
    **KITCHEN, "skin": (0.56, 0.30, 0.18), "mouth": (0.42, 0.11, 0.09),
    "hair": (0.36, 0.35, 0.34), "brow": (0.20, 0.19, 0.18),
    "band": (0.82, 0.81, 0.78), "toque": (0.86, 0.85, 0.82)}
PEOPLE["chef_woman"] = {
    **KITCHEN, "skin": (0.115, 0.047, 0.025), "mouth": (0.17, 0.035, 0.032),
    "hair": (0.036, 0.020, 0.014), "scalp": (0.018, 0.010, 0.008),
    "brow": (0.010, 0.006, 0.005), "cap": (0.84, 0.83, 0.80)}
FORCE = {"navy": (0.030, 0.062, 0.185), "vest": (0.010, 0.017, 0.048),
         "midnight": (0.018, 0.027, 0.070), "letters": (0.86, 0.86, 0.84),
         "white": (0.86, 0.86, 0.84), "sky": (0.33, 0.52, 0.78),
         "boards": (0.80, 0.80, 0.78), "gold": (0.80, 0.52, 0.12),
         "badge": (0.80, 0.52, 0.12), "radio": (0.035, 0.036, 0.040),
         "gear": (0.030, 0.030, 0.034), "belt": (0.022, 0.021, 0.023),
         "visor": (0.012, 0.012, 0.014), "boot": (0.022, 0.021, 0.023),
         "sole": (0.030, 0.029, 0.030)}
PEOPLE["police_man"] = {
    **FORCE, "skin": (0.40, 0.20, 0.105), "mouth": (0.34, 0.08, 0.07),
    "hair": (0.030, 0.017, 0.012), "scalp": (0.018, 0.011, 0.009),
    "brow": (0.014, 0.009, 0.007)}
PEOPLE["police_woman"] = {
    **FORCE, "skin": (0.68, 0.41, 0.29), "mouth": (0.50, 0.12, 0.11),
    "hair": (0.52, 0.31, 0.115), "scalp": (0.26, 0.15, 0.06),
    "brow": (0.22, 0.13, 0.06)}
# An ambulance crew of the seventies and eighties, in the orange of their van
# with cream or navy, and a post office of our own.
RESCUE = {"cream": (0.82, 0.74, 0.56), "orange": (0.78, 0.165, 0.016),
          "brass": (0.80, 0.55, 0.17), "buckle": (0.80, 0.55, 0.17),
          "sole": (0.045, 0.032, 0.025)}
PEOPLE["medic_man"] = {
    **RESCUE, "skin": (0.090, 0.037, 0.021), "mouth": (0.13, 0.035, 0.032),
    "hair": (0.018, 0.012, 0.010), "scalp": (0.014, 0.009, 0.007),
    "brow": (0.008, 0.005, 0.004), "orange": (0.90, 0.20, 0.014),
    "navy": (0.016, 0.034, 0.115), "charcoal": (0.022, 0.030, 0.062),
    "white": (0.84, 0.84, 0.80), "tube": (0.62, 0.64, 0.64),
    "chrome": (0.70, 0.71, 0.72), "belt": (0.022, 0.020, 0.021),
    "gear": (0.026, 0.026, 0.030), "case": (0.90, 0.20, 0.014),
    "rib": (0.030, 0.033, 0.042), "boot": (0.022, 0.020, 0.021)}
PEOPLE["medic_woman"] = {
    **RESCUE, "skin": (0.66, 0.42, 0.27), "mouth": (0.52, 0.10, 0.08),
    "hair": (0.022, 0.017, 0.018), "scalp": (0.014, 0.011, 0.011),
    "brow": (0.012, 0.009, 0.008), "belt": (0.82, 0.74, 0.56),
    "case": (0.84, 0.83, 0.78), "boot": (0.22, 0.085, 0.030)}
POST = {"slate": (0.095, 0.165, 0.235), "mustard": (0.62, 0.33, 0.040),
        "letters": (0.86, 0.83, 0.74), "letter": (0.86, 0.83, 0.74),
        "ink": (0.040, 0.066, 0.098), "sock": (0.095, 0.165, 0.235),
        "belt": (0.12, 0.055, 0.025), "boot": (0.13, 0.055, 0.025),
        "trainer": (0.70, 0.68, 0.62), "sole": (0.30, 0.27, 0.22)}
PEOPLE["postal_man"] = {
    **POST, "skin": (0.42, 0.205, 0.115), "mouth": (0.34, 0.09, 0.08),
    "hair": (0.72, 0.72, 0.72), "scalp": (0.40, 0.36, 0.33),
    "beard": (0.70, 0.70, 0.69), "brow": (0.62, 0.62, 0.61),
    "bag": (0.66, 0.35, 0.040), "flap": (0.095, 0.165, 0.235),
    "straps": (0.20, 0.10, 0.03)}
PEOPLE["postal_woman"] = {
    **POST, "skin": (0.66, 0.37, 0.245), "mouth": (0.50, 0.11, 0.09),
    "hair": (0.34, 0.080, 0.018), "scalp": (0.15, 0.04, 0.012),
    "brow": (0.16, 0.045, 0.016), "bag": (0.095, 0.165, 0.235),
    "flap": (0.62, 0.33, 0.040), "straps": (0.055, 0.095, 0.14)}
# The second colour of what is striped or dotted.
PRINTS = {("kid", "body_red"): (0.82, 0.82, 0.80),
          ("swimmer", "prop_ring"): (0.84, 0.84, 0.82),
          ("swimmer", "body_blue"): (0.82, 0.82, 0.80),
          ("grower", "head_orange"): (0.88, 0.86, 0.80),
          ("courier_man", "head_red"): LIVERY["cream"],
          ("courier_man", "body_red"): LIVERY["cream"],
          ("courier_woman", "head_red"): LIVERY["cream"],
          ("courier_woman", "body_red"): LIVERY["cream"],
          ("chef_man", "body_white"): KITCHEN["red"],
          ("chef_man", "body_check"): (0.055, 0.057, 0.065),
          ("chef_woman", "body_check"): (0.055, 0.057, 0.065),
          ("police_man", "body_vest"): (0.62, 0.65, 0.68),
          ("police_woman", "body_vest"): (0.62, 0.65, 0.68),
          ("medic_man", "body_orange"): (0.016, 0.034, 0.115),
          ("medic_woman", "body_orange"): RESCUE["cream"]}

# Sitting dizzy, both hands on the ground: what hangs from them stays there.
SAT = {15: {"hands": {"l": ((-0.22, 0.26, 0.88), (-1.0, 0.2, 0.0)),
                      "r": ((-0.12, -0.30, 0.88), (-1.0, -0.2, 0.0))}}}

# The tall ones, with the feet closer, or they would leave the cell.
NEAR = {13: {"x": -0.095, "feet": ((-0.33, 0.11, 0.07, 150.0),
                                   (-0.37, 0.05, 0.07, 150.0))},
        15: {"feet": ((0.39, 0.08, 0.085, -58.0),
                      (0.36, 0.10, 0.085, -52.0))}}

# How each differs from the student. wears: the kind of each garment, and what
# drape() asks of it. scale: of the whole person, and head: of the head too.
# hold: what is in the hands. The rest is in GAIT.
# Sitting in a skirt: the legs together and nearly straight, under the cloth.
LAP = {15: {"x": -0.24, "feet": ((0.455, 0.01, 0.085, -60.0),
                                 (0.43, 0.03, 0.085, -56.0))}}
MANNERS = {
    # A stroll: narrow steps, hips and arms that swing.
    "sunhat": dict(
        turn=10.0, twist=13.0, sway=3.0, swing=1.15, lean=4.0, nod=-3.0,
        wide=-0.016, out=(24.0, 24.0), elbow=(36.0, 36.0), pitch=1.25,
        hold=hold_hat,
        hat=("head_coral", "head_cream", "head_yellow", "head_flower"),
        slips=82.0, frames={**LAP, 14: {"x": 0.21}},
        wears={"body_turquoise": ("top", {}), "skirt_turquoise": (
                   "skirt", {"leg": 0.48, "full": 0.018}),
               "body_cream": ("belt", {}), "head_coral": ("straw", {}),
               "head_cream": ("cloth", {}), "head_yellow": ("cloth", {}),
               "shoel_cream": ("leather", {}), "shoer_cream": ("leather", {}),
               "armr_yellow": ("plastic", {})}),
    # Tall and loose, shoulders rolling.
    "swimmer": dict(
        scale=1.02, twist=15.0, sway=3.5, swing=1.15, lean=-1.0,
        bend=(0.0, 1.0), nod=-1.0, wide=0.018, out=(26.0, 27.0),
        elbow=(24.0, 24.0), hold=hold_ring, frames=NEAR,
        wears={"body_orange": ("top", {"cuff": 0.17, "hem": 0.875}),
               "body_blue": ("trousers", {"leg": 0.5}),
               "prop_ring": ("ring", {}), "prop_valve": ("plastic", {}),
               "head_glass": ("glass", {}), "head_yellow": ("rubber", {}),
               "shoel_yellow": ("rubber", {}),
               "shoer_yellow": ("rubber", {})}),
    # Sturdy, leaning away from the crate, with a long free arm.
    "grower": dict(
        twist=8.0, sway=3.0, roll=-5.0, swing=1.25, lean=4.0, wide=0.018,
        out=(13.0, 20.0), hold=hold_crate,
        wears={"body_green": ("top", {"cuff": 0.30, "under": 1.28}),
               "body_blue": ("trousers", {"leg": 0.25}),
               "body_blue_straps": ("straps", {}),
               "body_buckle": ("plastic", {}), "head_orange": ("wrap", {}),
               "prop_wood": ("wood", {}), "prop_red": ("fruit", {}),
               "prop_leaf": ("leafy", {}), "legl_boot": ("rubber", {}),
               "legr_boot": ("rubber", {}), "shoel_boot": ("rubber", {}),
               "shoer_boot": ("rubber", {})}, press="body_green"),
    # Small and stooped, feet that hardly leave the ground.
    "parasol": dict(
        frames={15: {**LAP[15], "x": -0.215}},
        scale=0.92, twist=5.0, turn=4.0, sway=1.5, swing=0.45, lean=8.0,
        bend=(11.0, 15.0), nod=-24.0, bounce=0.03, lift=0.4, pitch=0.6,
        wide=0.012, out=(18.0, 14.0), elbow=(30.0, 40.0), hangs=0.28,
        hold=hold_parasol,
        wears={"body_lavender": ("top", {}), "skirt_lavender": (
                   "skirt", {"leg": 0.34, "pleats": 13.0, "full": 0.012}),
               "body_white": ("knit", {}), "prop_pink": ("cloth", {}),
               "prop_cream": ("cloth", {}), "prop_knob": ("plastic", {}),
               "holdl_pink": ("leather", {}), "holdl_plum": ("leather", {}),
               "shoel_plum": ("leather", {}), "shoer_plum": ("leather", {}),
               "head_skin": ("skin", {"lines": 1.0})}),
    # A child's head on a child's body; a bouncing run of a walk.
    "kid": dict(
        scale=0.8, head=1.22, step=4.1 / METRE / 0.8, twist=15.0, turn=9.0,
        swing=1.7, bounce=0.055, lift=1.7, lean=6.0, nod=-12.0, wide=0.01,
        out=(24.0, 24.0), elbow=(44.0, 44.0),
        hat=("head_blue", "head_yellow"), slips=38.0,
        wears={"body_red": ("top", {"cuff": 0.21, "hem": 0.875}),
               "body_green": ("trousers", {"leg": 0.47}),
               "head_blue": ("cap", {}), "head_yellow": ("cap", {}),
               "spin_red": ("plastic", {}), "shoel_yellow": ("leather", {}),
               "shoer_yellow": ("leather", {})}),
    # Heavy: leaning back against the belly, rocking on feet set wide.
    "shopper": dict(
        twist=5.0, turn=5.0, sway=5.5, swing=0.35, lean=-3.0,
        bend=(2.0, 6.0), nod=-7.0, wide=0.045, lift=0.7, pitch=0.8,
        out=(17.0, 17.0), elbow=(9.0, 9.0), hangs=0.45, bulk=0.26,
        frames=SAT,
        wears={"body_magenta": ("top", {"cuff": 0.40, "hem": 0.85,
                                        "placket": True, "stout": 0.03}),
               "body_magenta_collar": ("neckwear", {}),
               "body_navy": ("trousers", {}), "body_yellow": ("plastic", {}),
               "holdl_orange": ("canvas", {}), "holdr_teal": ("canvas", {}),
               "holdl_bread": ("crust", {}), "holdl_red": ("fruit", {}),
               "holdr_leaf": ("leafy", {}), "shoel_boot": ("leather", {}),
               "shoer_boot": ("leather", {}),
               "head_skin": ("skin", {"lines": 1.0})}),
    # In a hurry, leaning into it, a hand on the strap.
    "scarf": dict(
        frames=NEAR, scale=1.02, twist=12.0, turn=8.0, swing=1.3, lean=6.0, wide=-0.015,
        out=(17.0, 17.0), elbow=(38.0, 38.0),
        wears={"body_coral": ("top", {"placket": True}), "skirt_coral": (
                   "skirt", {"leg": 0.53, "pleats": 7.0, "full": 0.010,
                             "open": True}),
               "body_belt": ("belt", {}), "body_cream": (
                   "trousers", {"leg": 0.09}),
               "body_emerald": ("neckwear", {}), "head_emerald": ("wrap", {}),
               "body_mustard": ("leather", {"flap": 1.085}),
               "body_mustard_straps": ("straps", {}),
               "body_buckle": ("plastic", {}), "shoel_emerald": (
                   "leather", {}), "shoer_emerald": ("leather", {})},
        press="body_coral"),
}
BOXED = {**{"prop_" + p: ("card", {}) for p in (
             "board", "lid", "red", "crust", "cheese", "salami", "basil")},
         "head_red": ("cap", {}), "head_red_peak": ("cap", {}),
         "head_cream": ("cap", {}), "head_cream_tie": ("cap", {}),
         "head_crust": ("card", {}), "head_cheese": ("card", {}),
         "head_salami": ("card", {}), "body_cream_collar": ("neckwear", {}),
         "shoel_trainer": ("worn", {}), "shoer_trainer": ("worn", {}),
         "shoel_sole": ("worn", {}), "shoer_sole": ("worn", {})}
CAP = ("head_red", "head_red_peak", "head_cream", "head_crust",
       "head_cheese", "head_salami")
# Where the box is from the chest, in the frames where it is not held level
# in front: any other pose holds it there, unless it has a "box" of its own.
BOX = {12: {"box": (0.24, 0.0, -0.07)}, 13: {"box": (0.20, 0.0, -0.10)},
       14: {"box": (0.13, 0.0, 0.32)}, 15: {"box": (0.32, 0.0, 0.10)}}
# Tall and heavy, with long rolling steps.
MANNERS["courier_man"] = dict(
    scale=1.03, twist=7.0, turn=6.0, sway=3.5, lean=2.0, wide=0.022,
    bounce=0.04, out=(16.0, 16.0), hold=hold_box, hat=CAP, slips=24.0,
    frames={**BOX, **{k: {**BOX[k], **NEAR[k]} for k in NEAR}},
    wears={**BOXED, "body_red": ("top", {"cuff": 0.46, "hem": 0.90,
                                         "placket": True, "deep": 0.36}),
           "body_charcoal": ("trousers", {}), "head_beard": ("beard", {})})
# Slight and quick, on her toes.
MANNERS["courier_woman"] = dict(
    scale=0.97, twist=7.0, turn=9.0, sway=1.5, lean=5.0, wide=-0.014,
    bounce=0.028, lift=1.3, out=(14.0, 14.0), elbow=(34.0, 34.0),
    hold=hold_box, hat=CAP, slips=24.0,
    frames=BOX,
    wears={**BOXED, "body_red": ("top", {"cuff": 0.17, "placket": True,
                                         "deep": 0.36}),
           "body_navy": ("trousers", {}), "body_belt": ("belt", {})})
# The same two without the box, with their arms free. model: whose OBJ it is.
for _name, _swing in (("courier_man", 1.1), ("courier_woman", 1.3)):
    PEOPLE[_name + "_free"] = PEOPLE[_name]
    MANNERS[_name + "_free"] = {
        **{k: v for k, v in MANNERS[_name].items() if k != "hold"},
        "model": _name, "leaves": "prop_", "swing": _swing, "twist": 12.0}

COOK = {"body_check": ("trousers", {}), "body_green_belt": ("belt", {}),
        "body_slate_belt": ("belt", {}), "body_button": ("kit", {}),
        "body_red_collar": ("neckwear", {}), "body_slate": ("apron", {}),
        "body_red_scarf": ("neckwear", {}), "body_slate_bib": ("bib", {}),
        "body_slate_straps": ("straps", {}), "head_band": ("cap", {}),
        "head_toque": ("toque", {}), "head_cap": ("toque", {}),
        "prop_wood": ("wood", {}), "prop_flour": ("card", {}),
        "shoel_clog": ("leather", {}), "shoer_clog": ("leather", {})}
# On their back their knees are up and the apron lies on them.
FEET = (foot(0.46, 0.09, -42.0, 0.05), foot(0.38, 0.22, -34.0, 0.07))
# Leaning back against a belly, slow, with his feet turned well apart.
MANNERS["chef_man"] = dict(
    twist=6.0, turn=5.0, sway=4.5, swing=0.75, lean=-2.0, bend=(1.0, 4.0),
    nod=-4.0, wide=0.034, lift=0.8, out=(20.0, 20.0), elbow=(26.0, 26.0),
    hat=("head_band", "head_toque"), slips=50.0,
    frames={13: {"x": -0.10, "head": (-50.0, 20.0)},
            14: {"x": 0.26, "feet": FEET}},
    wears={**COOK, "body_white": ("top", {"cuff": 0.44, "hem": 0.83,
                                          "stout": 0.02, "deep": 0.10}),
           "body_green": ("apron", {}),
           "head_skin": ("skin", {"lines": 0.7})}, press="body_white")
# Brisk and square, one hand on the peel.
PEEL = {13: {"peel": ((0.24, -0.20, 0.02), (-0.60, -0.05, 0.62))},
        14: {"peel": ((0.10, -0.20, 0.24), (0.10, 0.62, 0.30)),
             "feet": FEET}}
MANNERS["chef_woman"] = dict(
    scale=0.98, twist=8.0, turn=8.0, sway=2.5, swing=1.2, lean=4.0,
    wide=0.012, out=(19.0, 16.0), elbow=(30.0, 40.0), hold=hold_peel,
    hat=("head_cap",), slips=20.0, frames=PEEL,
    wears={**COOK, "body_white": ("top", {"cuff": 0.30, "hem": 0.0,
                                          "deep": 0.10})},
    press="body_white")
OFFICER = {"body_midnight": ("trousers", {}), "body_vest": ("vest", {}),
           "body_letters": ("label", {}), "body_boards": ("kit", {}),
           "body_radio": ("kit", {}), "body_badge": ("kit", {}),
           "body_belt": ("belt", {}), "body_gear": ("gear", {}),
           "body_navy_collar": ("neckwear", {}),
           "body_sky_collar": ("neckwear", {}), "head_navy": ("cap", {}),
           "head_navy_peak": ("cap", {}), "head_navy_piping": ("cap", {}),
           "head_white": ("cloth", {}),
           "head_visor": ("plastic", {}), "head_gold": ("metal", {}),
           "shoel_boot": ("leather", {}), "shoer_boot": ("leather", {})}
# Upright, measured, arms a little out over the belt.
MANNERS["police_man"] = dict(
    scale=1.02, twist=10.0, turn=6.0, sway=2.0, swing=0.95, lean=0.0,
    bend=(0.0, 1.0), nod=-1.0, wide=0.012, out=(21.0, 21.0),
    elbow=(22.0, 22.0), slips=30.0, frames=NEAR,
    hat=("head_navy", "head_navy_piping", "head_white", "head_visor",
         "head_gold"),
    wears={**OFFICER, "body_navy": ("top", {"cuff": 0.46, "under": 1.28})},
    press="body_vest")
# Unhurried, with more hip, thumbs near the belt.
MANNERS["police_woman"] = dict(
    scale=0.98, twist=7.0, turn=9.0, sway=3.0, swing=0.7, lean=1.0,
    wide=-0.005, out=(24.0, 24.0), elbow=(38.0, 38.0), slips=24.0,
    hat=("head_navy", "head_navy_peak", "head_gold"),
    wears={**OFFICER, "body_sky": ("top", {"cuff": 0.20, "under": 1.28})},
    press="body_vest")

MEDIC = {"body_cream_collar": ("neckwear", {}), "body_brass": ("kit", {}),
         "body_navy_collar": ("neckwear", {}), "body_chrome": ("kit", {}),
         "body_belt": ("belt", {"over": True}), "body_buckle": ("kit", {}),
         "body_gear": ("gear", {}), "body_white": ("patch", {}),
         "body_tube": ("straps", {}), "body_charcoal": ("trousers", {}),
         "head_orange": ("cloth", {}),
         "head_cream": ("cloth", {}), "head_brass": ("metal", {}),
         "holdr_case": ("plastic", {}), "holdr_rib": ("plastic", {}),
         "holdr_white": ("card", {}), "holdr_chrome": ("metal", {}),
         "holdr_black": ("rubber", {}), "holdl_case": ("plastic", {}),
         "holdl_orange": ("plastic", {}), "holdl_brass": ("metal", {}),
         "holdl_black": ("rubber", {}), "shoel_boot": ("leather", {}),
         "shoer_boot": ("leather", {})}
# Long steps, the case heavy on the right.
MANNERS["medic_man"] = dict(
    scale=1.04, twist=9.0, turn=7.0, sway=2.0, roll=3.0, swing=0.9, lean=3.0,
    nod=-4.0, wide=0.005, out=(17.0, 16.0), elbow=(30.0, 12.0), hangs=0.32,
    bulk=0.20, colours=160,
    frames={13: NEAR[13], 15: {**SAT[15], **NEAR[15]}},
    wears={**MEDIC, "body_orange": ("top", {"cuff": 0.47})},
    press="body_orange")
# Small and fast, leaning a little away from the case on her left.
MANNERS["medic_woman"] = dict(
    scale=0.95, twist=11.0, turn=9.0, sway=1.5, roll=-3.0, swing=1.35,
    lean=5.0, nod=-7.0, wide=-0.008, lift=1.2, out=(16.0, 17.0),
    elbow=(12.0, 42.0), hangs=0.29, bulk=0.18, slips=24.0,
    colours=192,
    hat=("head_cream", "head_orange", "head_brass"),
    wears={**MEDIC, "body_orange": ("top", {"cuff": 0.47, "hem": 0.81,
                                          "skirts": True}),
           "body_cream": ("trousers", {"tuck": 0.81})}, press="body_orange")
POSTAL = {"body_belt": ("belt", {}), "body_ink": ("trousers", {"leg": 0.52}),
          "body_slate_collar": ("neckwear", {}), "body_bag": ("bag", {}),
          "body_flap": ("bag", {}), "body_letters": ("mail", {}),
          "arml_letter": ("mail", {}), "body_straps": ("straps", {}),
          "legl_sock": ("bare", {}), "legr_sock": ("bare", {}),
          "head_beard": ("beard", {}), "head_mustard": ("cap", {}),
          "head_mustard_peak": ("cap", {}), "head_slate": ("cap", {}),
          "head_slate_peak": ("plastic", {}), "shoel_boot": ("leather", {}),
          "shoer_boot": ("leather", {}), "shoel_trainer": ("worn", {}),
          "shoer_trainer": ("worn", {}), "shoel_sole": ("worn", {}),
          "shoer_sole": ("worn", {})}
# Lean, a little bowed, with the short steps of a long round.
MANNERS["postal_man"] = dict(
    twist=6.0, turn=5.0, sway=2.0, roll=-2.0, swing=0.45, lean=4.0,
    bend=(5.0, 7.0), nod=-9.0, wide=0.012, out=(18.0, 18.0),
    elbow=(74.0, 30.0), hold=hold_bag, slips=24.0,
    frames={11: {"x": -0.19}, **NEAR},
    hat=("head_mustard", "head_mustard_peak", "head_slate"),
    wears={**POSTAL, "body_slate": ("top", {"cuff": 0.22, "placket": True}),
           "head_skin": ("skin", {"lines": 1.0})}, press="body_slate")
# Sturdy, striding, the free arm swinging wide.
MANNERS["postal_woman"] = dict(
    scale=0.98, twist=10.0, turn=8.0, sway=3.0, roll=-2.0, swing=1.35,
    lean=3.0, wide=0.012, bounce=0.035, out=(21.0, 21.0),
    elbow=(28.0, 30.0), hold=hold_bag,
    wears={**POSTAL, "body_mustard": ("top", {"cuff": 0.19, "hem": 0.905,
                                              "placket": True}),
           "body_slate": ("trousers", {})}, press="body_mustard")


def shorten(mesh, end, way=(0.0, 0.0, 1.0)):
    """Takes away what is past a point."""
    cut = bmesh.new()
    cut.from_mesh(mesh)
    bmesh.ops.bisect_plane(cut, geom=cut.verts[:] + cut.edges[:] +
                           cut.faces[:], plane_co=end,
                           plane_no=way, clear_outer=True)
    cut.to_mesh(mesh)
    cut.free()


def load(name):
    """The model as objects that follow an armature, and those that do not:
    what is carried."""
    colours = {**COMMON, **PEOPLE[name]}
    how = MANNERS.get(name, {})
    name = how.get("model", name)
    wears = how.get("wears", {})
    rig = bpy.data.objects.new("rig", bpy.data.armatures.new("rig"))
    bpy.context.scene.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    for bone, (start, end, _) in BONES.items():
        made = rig.data.edit_bones.new(bone)
        made.head, made.tail = start, end
    bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.wm.obj_import(filepath=os.path.join(MODELS, name + ".obj"),
                          forward_axis="Y", up_axis="Z")
    parts = []
    for ob in list(bpy.context.selected_objects):
        if ob.name.startswith(how.get("leaves", "-")):
            bpy.data.objects.remove(ob)
        else:
            parts.append(ob)
    mesh, shades = strands_mesh(hair_of(name))
    hair = bpy.data.objects.new("head_hair", mesh)
    bpy.context.scene.collection.objects.link(hair)
    if not hair.data.vertices:
        bpy.data.objects.remove(hair)
        hair = None
    things = {}
    for ob in [o for o in [hair] + parts if o]:
        part = ob.name.split(".")[0]
        group, kind = part.split("_")[:2]
        style, wants = wears.get(part, ("", {}))
        if ob is not hair:
            ob.data.transform(ob.matrix_world)
            ob.matrix_world = Matrix()
            many = len(ob.data.polygons)
            hem = next((w["leg"] for p, (k, w) in wears.items()
                        if k in ("skirt", "trousers") and "leg" in w), None)
            if group in ("legl", "legr") and kind in ("skin", "stocking"):
                # What nobody sees of a leg would come through the cloth.
                shorten(ob.data, (0.0, 0.0, hem + 0.05))
            cuff = next((w["cuff"] for k, w in wears.values()
                         if "cuff" in w), 0.0)
            if group in ("arml", "armr") and kind == "skin" and cuff:
                place = SHOULDER + DOWN * (cuff - 0.035)
                left = group == "arml"
                shorten(ob.data, place if left else other(place),
                        -DOWN if left else -other(DOWN))
            finest = (2 if part.startswith("shoe") and many < 1000 else
                      1 if many > 3000 and part != "prop_red" else 0)
            if wears and not part.startswith("shoe"):
                if style in ("top", "skirt", "knit", "belt", "vest",
                             "toque") and many < 1000:
                    finest = 3
                elif style in ("straw", "ring", "cap", "crust") or (
                        group in ("legl", "legr", "body") and many < 1000 and
                        style not in ("plastic", "straps", "label", "kit",
                                      "gear", "mail", "card")):
                    finest = 2
                elif style == "canvas":
                    finest = 0
            if finest:
                finer = ob.modifiers.new("finer", "SUBSURF")
                finer.levels = finer.render_levels = finest
                bpy.context.view_layer.objects.active = ob
                bpy.ops.object.modifier_apply(modifier=finer.name)
            shades = []
            shifted = []
            for v in ob.data.vertices:
                out, light = (drape(style, part, wants, v.co, v.normal)
                              if wears else fold(part, v.co, v.normal))
                if "deep" in wants:
                    light *= 1.0 + printed(name, part, v.co) * (
                        1.0 / (1.0 - wants["deep"]) - 1.0)
                shades.append(light)
                shifted.append(v.co + v.normal * out)
            if (name, part) in PRINTS:
                second = ob.data.attributes.new("printed", "FLOAT", "POINT")
                second.data.foreach_set("value", [
                    printed(name, part, v.co) for v in ob.data.vertices])
            if style in ("skirt", "apron"):
                bind_skirt(ob, style == "apron")
            elif group in ("prop", "spin", "holdl", "holdr"):
                things[ob.name] = group
            elif part in how.get("hat", ()):
                things[ob.name] = "hat"
            else:
                bones = WORN.get(style) or next(
                    b for start, b in FOLLOWS if part.startswith(start))
                if wants.get("skirts"):     # a tunic that follows the hips
                    bones += ("thighl", "thighr")
                if wears and group in ("arml", "armr"):
                    bones = tuple(b + group[-1] for b in (
                        "upper", "fore", "hand"))
                bind(ob, bones)
            for v, place in zip(ob.data.vertices, shifted):
                v.co = place
        else:
            bind(ob, WORN["hair"] if name == "sunhat" else ("head",))
        light = ob.data.attributes.new("light", "FLOAT", "POINT")
        light.data.foreach_set("value", shades)
        key = f"{name} {kind} {style}"
        ob.data.materials.clear()
        ob.data.materials.append(bpy.data.materials.get(key) or surface(
            kind, colours[kind], STUFF.get(style), PRINTS.get((name, part))))
        ob.data.materials[0].name = key
        ob.data.shade_smooth()
        if style in ("wood", "card", "label", "kit", "gear", "mail"):
            ob.data.shade_flat()
        if ob.name in things:
            continue
        follow = ob.modifiers.new("follow", "ARMATURE")
        follow.object = rig
        follow.use_deform_preserve_volume = True
        if part in ("body_straps", "body_cord") or style in (
                "straps", "label", "bib") or wants.get("over"):
            press = ob.modifiers.new("press", "SHRINKWRAP")
            press.target = bpy.data.objects[how.get("press", "body_yellow")]
            press.wrap_mode, press.offset = "OUTSIDE", 0.010
        if (part in ("body_yellow", "body_teal") if not wears else
                style in ("top", "trousers", "skirt", "knit") or
                part[:4] in ("arml", "armr") and kind == "skin"):
            ease = ob.modifiers.new("ease", "CORRECTIVE_SMOOTH")
            ease.factor, ease.iterations = 0.5, 6
            ease.use_only_smooth = False
    return rig, parts + [hair] * bool(hair), things


def crowd(name, rows, columns):
    """Every pose in every heading, on a grid seen as the atlas is."""
    rig, parts, things = load(name)
    poses = poses_of(name)
    size = Matrix.Scale(MANNERS.get(name, {}).get("scale", 1.0), 4)
    apart = CELL * APART / METRE
    objects = {}
    for column, frame in enumerate(columns):
        made, carried = joints(poses[frame], name, frame)
        for bone, matrix in made.items():
            rig.pose.bones[bone].matrix = (
                matrix @ rig.data.bones[bone].matrix_local)
        bpy.context.view_layer.update()
        ready = bpy.context.evaluated_depsgraph_get()
        shapes = [bpy.data.meshes.new_from_object(ob.evaluated_get(ready))
                  for ob in parts]
        for row, heading in enumerate(rows):
            stand = (Matrix.Translation((
                (column - (len(columns) - 1) / 2.0) * apart,
                ((len(rows) - 1) / 2.0 - row) * apart, 0.0)) @
                turned(-heading * 360.0 / HEADINGS, "Z") @ size)
            for shape, part in zip(shapes, parts):
                ob = bpy.data.objects.new("p", shape)
                bpy.context.scene.collection.objects.link(ob)
                ob.matrix_world = (stand @ carried[things[part.name]]
                                   if part.name in things else stand)
                objects[ob.name] = ob
    for ob in parts + [rig]:
        bpy.data.objects.remove(ob)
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


def render(name, samples, out, zoomed, columns):
    rows = [2] if zoomed else list(range(HEADINGS))
    texels = TEXELS * (4 if zoomed else 1)
    vehicle["load_car"] = lambda *unused: crowd(name, rows, columns)
    vehicle["dress"] = lambda *unused: None
    vehicle["METRE"] = METRE
    studio = vehicle["Studio"](name, None, 0)
    studio.turn(0)
    studio.sun.data.angle = math.radians(18.0)
    studio.camera.sensor_fit = "HORIZONTAL"     # also when the sheet is tall
    with tempfile.TemporaryDirectory() as temp:
        sheet = studio.frame(
            (len(columns) * CELL * APART, len(rows) * CELL * APART),
            len(columns) * texels * APART, samples,
            os.path.join(temp, "sheet.png"))
    image = cut(sheet, len(rows), len(columns), texels)
    check(name, image, len(rows), len(columns), texels)
    if not zoomed:
        image = few_colours(bleed(image), MANNERS.get(
            name, {}).get("colours", COLOURS))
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
               "--samples": "256", "--zoomed": "", "--frames": ""}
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
        render(name, int(options["--samples"]), out, bool(options["--zoomed"]),
               [int(f) for f in options["--frames"].split(",") if f] or
               list(range(16)))


main()
