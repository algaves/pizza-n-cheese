"""Renders what people do besides walking (DESIGN.md "People", "Moves"): the run
of everybody, the people in swimwear, who also swim and sunbathe, and the
towels they lie on. Built on render_people.py, which it changes as it runs.

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_people_moves.py -- KIND [NAME ...] [--out DIR]
        [--samples N] [--zoomed DIR] [--frames 0,4]

KIND is walk (person_<name>.png, for SWIMWEAR only), run (person_<name>_run.png)
beach (person_<name>_beach.png) or towels (towel_<print>.png). NAME is any that
has that kind (default all). The rest as in render_people.py.

The swimwear people are modelled in art/people/<name>.sculta, evaluated after
common.sculta and bare.sculta. Their files are indexed PNGs of at
most 255 colours.
"""

import math
import os
import random
import struct
import sys
import tempfile
import zlib

import bpy
from mathutils import Matrix, Vector, noise

HERE = os.path.dirname(os.path.abspath(__file__))


def functions_of(script):
    """A sibling script's definitions, without running it."""
    path = os.path.join(HERE, script)
    scope = {"__file__": path}
    with open(path) as source:
        exec(source.read().rsplit("\nmain()", 1)[0], scope)
    return scope


people = functions_of("render_people.py")
vehicle = people["vehicle"]
MANNERS, METRE = people["MANNERS"], people["METRE"]
foot, turned, moved = people["foot"], people["turned"], people["moved"]
soft, bump = people["soft"], people["bump"]
SWIMWEAR = ("onepiece", "trunks", "twopiece", "strawhat")

# --- running -----------------------------------------------------------------

# advance: px along the ground in each of the 8 frames. planted: how many of
# them a foot stands: 3 leaves a frame in the air after each, 4 none. kick,
# drive: how high the heel comes behind and the knee in front, times a
# sprinter's. The rest is as in GAIT.
JOG = dict(advance=4.6, planted=3, kick=1.0, drive=1.0, swing=1.0,
           out=(14.0, 14.0), elbow=(92.0, 92.0), inwards=20.0, twist=17.0,
           turn=9.0, sway=2.0, lean=11.0, nod=-13.0, bounce=0.035, low=-0.075)
RUNS = {
    "student": dict(advance=4.6),
    # Holds her hat on.
    "sunhat": dict(advance=4.0, kick=0.75, lean=7.0, turn=11.0, twist=12.0,
                   out=(26.0, 26.0), reach={
                       "r": ("head", (-0.025, -0.155, 1.63),
                             (0.3, -1.0, 0.2))}),
    "swimmer": dict(advance=4.8, out=(36.0, 36.0), lean=9.0, twist=14.0),
    # The crate weighs: heavy knees, leaning away from it.
    "grower": dict(advance=3.9, kick=0.7, drive=0.8, twist=9.0, lean=10.0,
                   out=(14.0, 24.0), elbow=(92.0, 78.0), bounce=0.025),
    # Hurries: quick low steps, never both feet in the air.
    "parasol": dict(advance=2.9, planted=4, kick=0.32, drive=0.35, swing=0.6,
                    twist=7.0, turn=5.0, lean=12.0, nod=-28.0, bounce=0.02,
                    low=-0.06, out=(20.0, 14.0), elbow=(52.0, 52.0)),
    "kid": dict(advance=3.8, kick=1.0, swing=1.25, twist=20.0, lean=13.0,
                out=(28.0, 28.0), bounce=0.045, low=-0.085),
    # Trots with his bags, which swing.
    "shopper": dict(advance=3.3, kick=0.6, drive=0.6, swing=0.4, twist=8.0,
                    lean=4.0, sway=5.0, nod=-10.0, out=(20.0, 20.0),
                    elbow=(16.0, 16.0), inwards=14.0, bounce=0.025),
    "scarf": dict(advance=4.6, lean=12.0, out=(17.0, 17.0)),
    "onepiece": dict(advance=4.0, kick=0.75, drive=0.8, lean=8.0,
                     out=(20.0, 20.0), elbow=(82.0, 82.0)),
    "trunks": dict(advance=4.9, kick=1.1, out=(20.0, 20.0)),
    "twopiece": dict(advance=4.9, kick=1.15, lean=12.0),
    "strawhat": dict(advance=3.5, kick=0.6, drive=0.65, lean=5.0, swing=0.7,
                     out=(24.0, 24.0), elbow=(74.0, 74.0), bounce=0.028),
    # Upright over the box, which is held closer than on foot; the big man with
    # shorter steps, or it would leave the cell. keep: more for the pose.
    "courier_man": dict(advance=3.7, kick=0.72, drive=0.75, lean=5.0,
                        twist=7.0, turn=6.0, bounce=0.028,
                        keep={"box": (0.280, 0.0, -0.05)}),
    "courier_woman": dict(advance=4.4, kick=0.95, lean=7.0, twist=7.0,
                          keep={"box": (0.305, 0.0, -0.05)}),
    "courier_man_free": dict(advance=4.6, kick=0.9, lean=9.0),
    "courier_woman_free": dict(advance=4.8, kick=1.1, swing=1.1, lean=12.0),
    # A stout man's trot, belly first, his arms well out.
    "chef_man": dict(advance=3.2, kick=0.55, drive=0.6, swing=0.65, lean=3.0,
                     twist=9.0, sway=5.0, nod=-7.0, out=(26.0, 26.0),
                     elbow=(70.0, 70.0), bounce=0.026),
    # The peel stands steeper on her shoulder than when she walks.
    "chef_woman": dict(advance=4.0, kick=0.8, drive=0.85, lean=7.0, twist=10.0,
                       out=(18.0, 16.0), elbow=(84.0, 40.0), keep={
                           "peel": ((0.20, -0.215, 0.03),
                                    (-0.58, -0.03, 0.80))}),
    "police_man": dict(advance=4.6, lean=9.0, out=(20.0, 20.0)),
    "police_woman": dict(advance=4.5, kick=0.9, lean=9.0, turn=10.0,
                         out=(20.0, 20.0), elbow=(86.0, 86.0)),
    # Trots: his feet hardly rise, a hand on the bag and a letter in the other.
    "postal_man": dict(advance=3.2, kick=0.5, drive=0.5, swing=0.4, twist=7.0,
                       turn=6.0, lean=6.0, nod=-12.0, out=(20.0, 18.0),
                       elbow=(78.0, 30.0), bounce=0.022, low=-0.065),
    "postal_woman": dict(advance=4.3, kick=0.85, drive=0.9, lean=8.0,
                         twist=13.0, out=(22.0, 21.0)),
    # The case hangs from his right hand and swings little.
    "medic_man": dict(advance=4.3, kick=0.9, swing=0.42, lean=8.0, twist=11.0,
                      out=(16.0, 17.0), elbow=(88.0, 14.0), inwards=16.0),
    # The case hangs from her left hand and swings little.
    "medic_woman": dict(advance=4.6, kick=1.05, swing=0.45, lean=9.0,
                        twist=11.0, out=(17.0, 16.0), elbow=(14.0, 90.0),
                        inwards=16.0)}


def stride(name):
    """How somebody runs."""
    usual = {**people["GAIT"], **MANNERS.get(name, {})}
    kept = {key: usual[key] for key in ("bend", "roll", "wide")}
    return {**JOG, **kept, **RUNS.get(name, {})}


def run(i, name):
    """Frame i of the 8 of a run. While a foot is planted it goes back by the
    same distance every frame; then the heel comes up, the knee through, and
    the foot down again already going back."""
    g = stride(name)
    a = g["advance"] / METRE / MANNERS.get(name, {}).get("scale", 1.0)
    wide, kick, drive = g["wide"] - 0.02, g["kick"], g["drive"]
    if g["planted"] == 3:
        stages = [foot(0.90 * a, 0.0, -7.0, wide), foot(-0.10 * a, 0.0, 0.0,
                                                        wide),
                  foot(-1.10 * a, 0.0, 34.0, wide),
                  foot(-1.75 * a, 0.13 * kick, 66.0, wide),
                  foot(-1.45 * a, 0.36 * kick, 92.0 * kick, wide),
                  foot(-0.35 * a, 0.36 * kick, 66.0 * kick, wide),
                  foot(0.85 * a, 0.24 * drive, 14.0, wide),
                  foot(1.45 * a, 0.10 * drive, -10.0, wide)]
    else:
        stages = [foot(1.5 * a, 0.0, -12.0, wide), foot(0.5 * a, 0.0, 0.0,
                                                        wide),
                  foot(-0.5 * a, 0.0, 6.0, wide),
                  foot(-1.5 * a, 0.0, 28.0, wide),
                  foot(-1.6 * a, 0.20 * kick, 44.0, wide),
                  foot(-0.5 * a, 0.26 * kick, 28.0, wide),
                  foot(0.8 * a, 0.20 * drive, 4.0, wide),
                  foot(1.7 * a, 0.09 * drive, -10.0, wide)]
    # The left leg is foremost in frame 7, and the arms a little later.
    swing = math.cos(2.0 * math.pi * (i + 1.0) / 8.0)
    late = math.cos(2.0 * math.pi * (i + 0.7) / 8.0)

    def arm(forward, k):
        return (10.0 - 46.0 * forward * g["swing"], g["out"][k],
                g["elbow"][k] + 14.0 * forward * g["swing"], g["inwards"])

    return dict(x=0.0, z=g["low"] - g["bounce"] * math.cos(
                    4.0 * math.pi * (i - 1) / 8.0),
                lean=g["lean"], bend=g["bend"], turn=-g["turn"] * swing,
                twist=g["twist"] * swing, roll=g["roll"] + g["sway"] *
                math.sin(2.0 * math.pi * i / 8.0),
                feet=(stages[i], stages[(i + 4) % 8]),
                arms=(arm(-late, 0), arm(late, 1)),
                head=(g["nod"], -4.0 * swing), reach=g.get("reach", {}),
                **g.get("keep", {}))


# --- swimming and lying ------------------------------------------------------

BEACH_CELL = 42                     # px, 112 texels: a swimmer is 38 long
SWIM = range(10)                    # the columns that are in the water
FLOAT = (0.0, 10.0, 12.0, 10.0)     # an arm that is not told where to reach


def lying(hips, lean, x, spots):
    """Feet for a body whose hips are at x and hips high, lying on the back
    (lean -90) or the front (90). spots: for each foot, how far below the head
    it is, as when standing, how far out, how far off the back or the front,
    and the degrees toe down."""
    way = -1.0 if lean < 0.0 else 1.0
    return tuple((x + way * (z - 0.87), out, hips - way * off, toe)
                 for z, out, off, toe in spots)


def crawl(i, name):
    """Frame i of 6 of a front crawl, heading along the body. A hand goes in
    ahead of its shoulder, under the body to the hip, and back over the water.
    The body rolls with it, and the head turns with the right arm to breathe."""
    keys = [(0.02, 0.15, 1.90), (0.09, 0.17, 1.95), (0.24, 0.19, 1.84),
            (0.40, 0.14, 1.52), (0.37, 0.12, 1.12), (0.10, 0.22, 0.84),
            (-0.10, 0.48, 1.10), (-0.07, 0.45, 1.64)]

    def hand(phase, side):
        at = (phase % 1.0) * 8.0
        k, t = int(at), at - int(at)
        x, y, z = Vector(keys[k]).lerp(Vector(keys[(k + 1) % 8]), t)
        out = soft(at, 5.0, 5.7) if at < 7.0 else 1.0 - soft(at, 7.0, 8.0)
        hint = Vector((0.25, 1.0, 0.1)).lerp(Vector((-1.0, 0.75, 0.0)), out)
        return "chest", (x, side * y, z), (hint.x, side * hint.y, hint.z)

    phase = i / 6.0
    roll = 30.0 * math.cos(2.0 * math.pi * (phase - 0.79))
    breath = max(math.cos(2.0 * math.pi * (phase - 0.29)), 0.0)
    kick = [0.13 * math.sin(2.0 * math.pi * (2.0 * phase + k))
            for k in (0.0, 0.5)]
    spots = [(0.10 + 1.2 * k * k, -0.02, 0.03 - k, 152.0 - 90.0 * k)
             for k in kick]
    return {"x": -0.10, "z": 0.0, "lean": 87.0, "bend": (0.0, -3.0),
            "turn": 0.0, "twist": 0.0, "roll": 0.0,
            "feet": lying(0.87, 90.0, -0.10, spots), "arms": (FLOAT, FLOAT),
            "head": (-12.0, -0.75 * roll - 48.0 * breath), "as": 0,
            "bare": True, "water": 0.915, "round": 0.6 * roll,
            "reach": {"l": hand(phase, 1.0), "r": hand(phase + 0.5, -1.0)}}


def tread(i, name):
    """Frame i of 4 of treading water, upright, or of drifting in the ring."""
    a = 0.5 * math.pi * i
    if name == "swimmer":
        kick = 0.10 * math.sin(a)
        rock = 2.0 * math.cos(a)
        return {"x": -0.02, "z": 0.0, "lean": -13.0 + rock, "bend": (4.0, 6.0),
                "turn": 0.0, "twist": 3.0 * math.sin(a), "roll": 0.0,
                "feet": ((0.38 + kick, 0.06, 0.32 + kick, 30.0),
                         (0.38 - kick, 0.06, 0.32 - kick, 30.0)),
                "arms": (FLOAT, FLOAT), "head": (4.0, 9.0 * math.cos(a)),
                "as": 0, "water": 0.985, "reach": {
                    "l": ("prop", (0.19 + 0.03 * math.sin(a), 0.34, 0.03),
                          (-0.5, 1.0, 0.5)),
                    "r": ("prop", (0.19 - 0.03 * math.sin(a), -0.34, 0.03),
                          (-0.5, -1.0, 0.5))}}
    x = 0.21 + 0.09 * math.sin(a)
    y = 0.44 + 0.13 * math.cos(a)
    hands = {"l": ("chest", (x, y, 1.23), (-0.6, 1.0, -0.4)),
             "r": ("chest", (x, -y, 1.23), (-0.6, -1.0, -0.4))}
    kick = [(0.05 + 0.16 * math.cos(a + k), 0.14 + 0.08 * math.sin(a + k),
             0.24 + 0.05 * math.sin(a + k), 20.0) for k in (0.0, math.pi)]
    return {"x": -0.05, "z": 0.012 * math.sin(a), "lean": 10.0,
            "bend": (0.0, -3.0), "turn": 0.0, "twist": 4.0 * math.sin(a),
            "roll": 0.0, "feet": kick, "arms": (FLOAT, FLOAT),
            "head": (-13.0, 5.0 * math.sin(a)), "as": 0, "bare": True,
            "water": 1.335, "reach": hands}


HEAD_REST = {side: ("head", (-0.09, way * 0.075, 1.60), (0.12, way, 0.35))
             for side, way in (("l", 1.0), ("r", -1.0))}
BELLY = {"l": ("chest", (0.13, 0.05, 1.05), (0.1, 1.0, -0.1)),
         "r": ("chest", (0.14, -0.06, 1.10), (0.1, -1.0, -0.1))}
# How each lies: which hand is where, which knee is up, on the back.
LIES = {"onepiece": dict(reach={"l": HEAD_REST["l"]}, knees=(0.0, 0.40)),
        "trunks": dict(reach=HEAD_REST, knees=(0.42, 0.0)),
        "twopiece": dict(reach={"r": BELLY["r"]}, knees=(0.43, 0.0),
                         arm=(4.0, 24.0, 16.0, 10.0)),
        "strawhat": dict(reach={}, knees=(0.0, 0.0), hat=1.0, high=0.15,
                         arm=(4.0, 24.0, 22.0, 20.0))}


def back(i, name):
    """Sunbathing on the back, the head away from the heading. In the second
    frame the knee leans out, the head turns and the chest rises."""
    how = LIES[name]
    x, hips = -0.03, how.get("high", 0.135)
    spots = [(up + 0.02, 0.02, 0.085 - hips, 0.0) if up else
             (0.086, 0.07 + 0.01 * i, 0.075 - hips, -58.0)
             for up in how["knees"]]
    arm = how.get("arm", (4.0, 17.0, 14.0, 10.0))
    return {"x": x, "z": hips - 0.87, "lean": -90.0, "bend": (0.0, 1.0 - 2 * i),
            "turn": 0.0, "twist": 0.0, "roll": 1.0, "arms": (arm, arm),
            "feet": lying(hips, -90.0, x, spots), "as": 0,
            "head": (4.0, 8.0 - 22.0 * i), "over": how.get("hat"),
            "reach": how["reach"], "breath": i,
            "open": [(4.0 + 13.0 * i) if up else 10.0 for up in how["knees"]]}


def front(i, name):
    """On the front, the head on the arms and at the same end as when on the
    back. In the second frame a shin comes up and the head turns a little."""
    x, hips = -0.03, 0.17 if name == "strawhat" else 0.13
    lazy = name == "strawhat"
    a = math.radians(6.0 + 22.0 * i if lazy else 20.0 + 34.0 * i)
    up = (0.47 - 0.385 * math.cos(a), -0.01, -0.02 - 0.385 * math.sin(a),
          135.0 + math.degrees(a))
    flat = (0.09, 0.05, hips - 0.065, 158.0)
    side = -1.0 if name in ("trunks", "strawhat") else 1.0
    hands = {"l": ("chest", (0.10, -0.05, 1.56), (0.10, 1.0, 0.45)),
             "r": ("chest", (0.075, 0.03, 1.60), (0.10, -1.0, 0.45))}
    return {"x": x, "z": hips - 0.87, "lean": 90.0, "bend": (-1.0, -3.0),
            "turn": 0.0, "twist": 0.0, "roll": 0.0, "arms": (FLOAT, FLOAT),
            "feet": lying(hips, 90.0, x, (up, flat) if side > 0.0 else
                          (flat, up)), "as": 0, "breath": i,
            "head": (-16.0, side * ((24.0 if lazy else 66.0) - 12.0 * i)),
            "about": 180.0, "over": -1.0 if lazy else 0.0,
            "reach": hands, "open": (0.0, 0.0)}


def sit(i, name):
    """On the towel: leaning back on the hands, or over the knees, about to
    stand up or to lie down."""
    x, hips = -0.05, 0.135
    pose = {"x": x, "z": hips - 0.87, "turn": 0.0, "twist": 0.0, "roll": 0.0,
            "arms": (FLOAT, FLOAT), "as": 0}
    if i == 0:
        return {**pose, "lean": -24.0, "bend": (3.0, 5.0), "head": (8.0, 10.0),
                "feet": ((x + 0.72, 0.03, 0.08, -48.0),
                         (x + 0.46, 0.02, 0.085, 0.0)), "open": (6.0, 5.0),
                "reach": {"l": ("world", (-0.42, 0.27, 0.05), (-1, 0.3, 0.1)),
                          "r": ("world", (-0.42, -0.27, 0.05),
                                (-1, -0.3, 0.1))}}
    return {**pose, "lean": 4.0, "bend": (13.0, 14.0), "head": (-12.0, -8.0),
            "feet": ((x + 0.45, 0.02, 0.085, 0.0),
                     (x + 0.40, 0.02, 0.085, 0.0)), "open": (5.0, 5.0),
            "reach": {"l": ("world", (0.36, -0.02, 0.36), (0.2, 1.0, 0.1)),
                      "r": ("world", (0.35, 0.02, 0.41), (0.2, -1.0, 0.1))}}


def beach(name):
    """The columns of person_<name>_beach.png."""
    frames = [tread(i, name) for i in range(4)]
    if name in SWIMWEAR:
        frames += ([crawl(i, name) for i in range(6)] +
                   [back(i, name) for i in range(2)] +
                   [front(i, name) for i in range(2)] +
                   [sit(i, name) for i in range(2)])
    return frames


# --- what render_people.py does not know -------------------------------------

base_joints, base_load = people["joints"], people["load"]
base_hair, base_drape = people["hair_of"], people["drape"]
base_printed = people["printed"]


def holding(before):
    """What is carried, and hands that are told where to be: pose["reach"], a
    place and where the elbow goes, by a bone, what is carried or the world."""
    def hold(made, pose, frame):
        prop, grasp = before(made, pose, frame) if before else (None, {})
        for key, (space, point, hint) in pose.get("reach", {}).items():
            where = (Matrix() if space == "world" else
                     prop if space == "prop" else made[space])
            grasp[key] = (where @ Vector(point), hint if space in (
                "world", "prop", "head") and "as" not in pose else
                          where.to_3x3() @ Vector(hint))
        return prop, grasp
    return hold


def joints(pose, name, frame):
    """As render_people.py's, and a pose may also say: as, the frame that the
    things carried take it for; open, degrees each knee leans out; breath, 1
    with the chest full; round and about, degrees the whole body turns on its
    length and over the ground; water, how high it is up the body; bare,
    without a hat, or over, with it on the face (1) or the nape (-1)."""
    made, things = base_joints(pose, name, pose.get("as", frame))
    for key, side, lean in zip("lr", (1.0, -1.0), pose.get("open", ())):
        rest = people["HIP"] if side > 0.0 else people["other"](people["HIP"])
        ankle = (people["ANKLE"] if side > 0.0 else
                 people["other"](people["ANKLE"]))
        hip, end = made["thigh" + key] @ rest, made["calf" + key] @ ankle
        turn = (Matrix.Translation(hip) @ Matrix.Rotation(
            math.radians(lean) * side, 4, hip - end) @
            Matrix.Translation(-hip))
        made["thigh" + key] = turn @ made["thigh" + key]
        made["calf" + key] = turn @ made["calf" + key]
        if pose["feet"][0 if side > 0.0 else 1][3] < -20.0:
            made["foot" + key] = (made["foot" + key] @
                                  Matrix.Translation(ankle) @
                                  turned(side * 22.0, "Z") @
                                  Matrix.Translation(-ankle))
    if pose.get("breath"):
        made["chest"] = made["chest"] @ Matrix.Translation(
            people["CHEST"]) @ Matrix.Diagonal((1.05, 1.03, 1.0, 1.0)) @ (
                Matrix.Translation(-people["CHEST"]))
    if pose.get("bare"):
        things["hat"] = made["head"] @ Matrix.Scale(1e-4, 4)
    elif pose.get("over"):
        way = pose["over"]
        things["hat"] = made["head"] @ moved(
            Vector((0.125 if way > 0.0 else -0.13, 0.0, 1.545)),
            turned(82.0 * way, "Y"), Vector((-0.015, 0.0, 1.6)))
    if "as" in pose:
        hips = Vector((pose["x"], 0.0, people["HIP"].z + pose["z"]))
        whole = (Matrix.Translation((0.0, 0.0, -pose.get("water", 0.0))) @
                 turned(pose.get("about", 0.0), "Z") @
                 Matrix.Translation(hips) @
                 turned(pose.get("round", 0.0), "X") @
                 Matrix.Translation(-hips))
        made = {bone: whole @ matrix for bone, matrix in made.items()}
        things = {key: matrix and whole @ matrix
                  for key, matrix in things.items()}
    return made, things


def suit(name, point):
    """How far inside the edges of somebody's swimsuit a place of the skin is,
    in m, less than 0 outside. The model stands with its arms held out."""
    y, z, ahead = abs(point.y), point.z, point.x > -0.005
    if y > 0.215 or z > 1.45:
        return -1.0
    if name == "onepiece":
        # Wide straps, a round neck, lower behind, and legs cut low.
        neck = 1.285 if ahead else 1.20
        neck += 0.13 * min(y / 0.083, 1.3) ** 3
        hole = 0.128 + 0.075 * soft(1.335 - z, 0.0, 0.13)
        leg = (0.800 + 0.62 * max(y - 0.03, 0.0) if ahead else
               0.785 + 0.58 * max(y - 0.05, 0.0))
        return min(neck - z if y < 0.09 else 1.0, hole - y, 0.85 * (z - leg))
    # A sports top, its straps meeting behind, and shorts.
    neck = (1.315 + 0.10 * min(y / 0.075, 1.3) ** 3 if ahead else 1.40)
    hole = (0.125 + 0.08 * soft(1.33 - z, 0.0, 0.11) if ahead else
            0.075 + 0.13 * soft(1.30 - z, 0.0, 0.12))
    return max(min(neck - z if y < 0.09 else 1.0, hole - y, z - 1.10),
               min(0.965 - z, z - 0.715))


SUITS = {"onepiece": ("raspberry", "white"), "twopiece": ("violet", "yellow")}


def drape(style, part, how, point, normal):
    """The skin of a whole body, and a suit that is stretched over it."""
    if style != "flesh":
        return base_drape(style, part, how, point, normal)
    rough = noise.noise(point * 23.0 + Vector((4.0, 1.0, 7.0)))
    grain = noise.noise(point * 9.0)
    out, light = 0.0, 1.0 + 0.04 * rough + 0.03 * grain
    y, ahead = abs(point.y), normal.x > 0.0
    if y < 0.2:
        light -= 0.10 * bump(point.z - 0.485, 0.03) * ahead
        light -= 0.16 * bump(y, 0.008) * soft(point.z, 0.99, 1.08) * soft(
            -point.z, -1.38, -1.3)
        light -= 0.5 * bump(math.hypot(y, point.z - 1.025), 0.010) * ahead
    if "under" in how:                  # trunks
        if y < 0.24 and how["under"][0] < point.z < how["under"][1]:
            out -= 0.016
        light -= 0.32 * ahead * bump(math.hypot(y - 0.088, point.z - 1.262),
                                     0.013)
    if "suit" in how:
        inside = suit(how["suit"], point)
        cover = soft(inside, -0.002, 0.004)
        broken = 0.6 + noise.noise(point * 14.0 + Vector((9.0, 3.0, 5.0)))
        ridge = broken * math.sin(point.z * 95.0 + 10.0 * grain + 16.0 * y)
        waist = bump(point.z - 1.02, 0.09) + 0.3
        light = light * (1.0 - cover) + cover * (
            1.0 + 0.06 * ridge * waist + 0.05 * grain)
        out += cover * (0.004 + 0.0018 * ridge * waist)
        light -= 0.30 * bump(inside + 0.004, 0.004)
    return out, max(light, 0.15)


def printed(name, part, point):
    if (name, part) == ("trunks", "body_lime"):
        return (soft(-abs(point.x + 0.004), -0.026, -0.021) if
                abs(point.y) > 0.11 else 0.0)
    if (name, part) == ("strawhat", "body_teal"):
        # Spots in staggered rows round each leg.
        row = math.floor((point.z - 0.5) / 0.062)
        z = (point.z - 0.5) / 0.062 - row - 0.5
        y = abs(point.y) - 0.088
        around = math.atan2(y, point.x) / (2.0 * math.pi) * 9.0 + 0.5 * (
            row % 2)
        return soft(-math.hypot(z, (around - round(around)) * 1.05), -0.31,
                    -0.25)
    return base_printed(name, part, point)


def hair_of(name):
    """render_people.py's strands for the people of this file."""
    pick = random.Random(name)
    middle, size = Vector((-0.016, 0.0, 1.574)), Vector((0.104, 0.083, 0.097))
    strands = []

    def on_scalp(way, lift):
        way = way.normalized()
        far = 1.0 / math.sqrt(sum((way[k] / size[k]) ** 2 for k in range(3)))
        return middle + way * (far + lift)

    if name == "onepiece":              # in a bun, like the old lady's
        return [(line, thick, shade * (0.6 + 0.7 * pick.random()))
                for line, thick, shade in base_hair("parasol")]
    if name == "twopiece":
        root = Vector((-0.088, 0.0, 0.040))
        for k in range(480):
            a = math.pi * (2.0 * pick.random() - 1.0)
            high = 0.046 - 0.075 * soft(abs(a), 0.7, 1.7)
            start = Vector((math.cos(a) * 0.092, math.sin(a) * 0.078, high))
            top = Vector((0.0, start.y * 0.8, 0.09))
            strands.append(([on_scalp(start.lerp(
                top, 2.0 * t * (1.0 - t) * max(math.cos(a), 0.0)).lerp(
                    root, t * t), 0.003 + 0.006 * math.sin(math.pi * t))
                             for t in [j / 8.0 for j in range(9)]], 0.0028,
                            0.5 + 0.9 * pick.random()))
        tie = on_scalp(root, 0.012)
        for k in range(300):
            y, x = pick.gauss(0.0, 0.5), pick.gauss(0.0, 0.5)
            long = 0.27 + 0.06 * pick.random()
            line = []
            for j in range(10):
                t = j / 9.0
                full = 0.012 + 0.030 * math.sin(math.pi * min(t, 0.86))
                line.append(tie + Vector((
                    -0.030 * math.sin(math.pi * min(1.6 * t, 1.0)) - 0.012 * t +
                    0.6 * full * x, full * y + 0.006 * math.sin(7.0 * t),
                    0.018 * math.sin(math.pi * min(2.2 * t, 1.0)) -
                    long * t * t ** 0.35)))
            strands.append((line, 0.0032, 0.5 + 0.9 * pick.random()))
    elif name == "trunks":
        # Short, combed forwards and to the side from the crown.
        crown = Vector((-0.045, 0.012, 0.09))
        for k in range(1500):
            way = Vector((pick.gauss(0, 1), pick.gauss(0, 1),
                          pick.gauss(0, 1))).normalized()
            hairline = 0.42 if way.x > 0.55 else (
                0.02 if way.x > -0.1 else -0.42)
            if way.z < hairline:
                continue
            start = Vector((way.x * 0.1, way.y * 0.08, way.z * 0.095))
            along = (start - crown)
            along = (along - way * along.dot(way)).normalized() + Vector(
                (0.25, -0.35, 0.0)) + Vector((pick.gauss(0, 0.25), pick.gauss(
                    0, 0.25), pick.gauss(0, 0.25)))
            long = 0.024 + 0.014 * pick.random()
            strands.append(([on_scalp(start + along * long * j / 4.0,
                                      0.001 + 0.009 * math.sin(0.62 * j))
                             for j in range(5)], 0.0026,
                            0.5 + 0.9 * pick.random()))
    elif name == "strawhat":
        strands = base_hair("shopper")
        for k in range(520):            # and a beard
            a = math.radians(-78.0 + 156.0 * pick.random())
            down = pick.random()
            start = Vector((0.026 + 0.066 * math.cos(a), 0.066 * math.sin(a),
                            1.492 - 0.045 * down * math.cos(a)))
            long = 0.030 + 0.016 * pick.random()
            strands.append(([start + Vector((
                0.010 * math.cos(a) * math.sin(2.0 * t), 0.006 * math.sin(a),
                0.0)) - Vector((0.0, 0.0, long * t))
                             for t in (0.0, 0.33, 0.67, 1.0)], 0.0034,
                            0.75 + 0.35 * pick.random()))
    else:
        return base_hair(name)
    return strands


def load(name):
    """As render_people.py's; the skin bends smoothly, and what of it a suit
    covers is made of cloth."""
    rig, parts, things = base_load(name)
    skin = next((o for o in parts if o.name.split(".")[0] == "body_skin"), None)
    if name not in SWIMWEAR or not skin:
        return rig, parts, things
    if name in SUITS:
        colours = people["PEOPLE"][name]
        cloth, edge = SUITS[name]
        finer = skin.modifiers.new("finer", "SUBSURF")
        finer.levels = finer.render_levels = 1
        bpy.context.view_layer.objects.active = skin
        bpy.ops.object.modifier_move_to_index(modifier=finer.name, index=0)
        bpy.ops.object.modifier_apply(modifier=finer.name)
        hems = skin.data.attributes.new("printed", "FLOAT", "POINT")
        inside = [suit(name, v.co) for v in skin.data.vertices]
        hems.data.foreach_set("value", [
            1.0 - soft(d, 0.012, 0.016) for d in inside])
        skin.data.materials.append(people["surface"](
            "suit", colours[cloth], people["STUFF"]["suit"], colours[edge]))
        for face in skin.data.polygons:
            if sum(inside[k] for k in face.vertices) > 0.0:
                face.material_index = 1
    ease = skin.modifiers.new("ease", "CORRECTIVE_SMOOTH")
    ease.factor, ease.iterations, ease.use_only_smooth = 0.5, 8, False
    return rig, parts, things


ALL = people["TORSO"] + tuple(
    bone + side for side in "lr" for bone in (
        "upper", "fore", "hand", "thigh", "calf", "foot"))
people["WORN"]["flesh"] = ALL
people["STUFF"]["suit"] = (0.52, 0.1, 0.03, 500.0, 0.12)
TRUNKS = {"shoel_skin": ("skin", {}), "shoer_skin": ("skin", {})}
people["PEOPLE"].update({
    "onepiece": {"skin": (0.20, 0.085, 0.043), "mouth": (0.22, 0.04, 0.04),
                 "hair": (0.040, 0.022, 0.016), "scalp": (0.022, 0.012, 0.009),
                 "brow": (0.012, 0.007, 0.005), "raspberry": (0.64, 0.012, 0.055),
                 "white": (0.82, 0.80, 0.76)},
    "trunks": {"skin": (0.60, 0.30, 0.17), "mouth": (0.45, 0.10, 0.08),
               "hair": (0.33, 0.17, 0.060), "scalp": (0.16, 0.08, 0.03),
               "brow": (0.16, 0.08, 0.03), "lime": (0.26, 0.58, 0.025),
               "navy": (0.020, 0.040, 0.14), "cord": (0.85, 0.85, 0.82)},
    "twopiece": {"skin": (0.63, 0.36, 0.215), "mouth": (0.50, 0.10, 0.09),
                 "hair": (0.022, 0.017, 0.018), "scalp": (0.014, 0.011, 0.011),
                 "brow": (0.014, 0.010, 0.009), "violet": (0.20, 0.045, 0.52),
                 "yellow": (0.93, 0.62, 0.03)},
    "strawhat": {"skin": (0.68, 0.36, 0.245), "mouth": (0.48, 0.14, 0.12),
                 "hair": (0.82, 0.82, 0.81), "brow": (0.76, 0.76, 0.74),
                 "straw": (0.80, 0.56, 0.22), "red": (0.68, 0.03, 0.025),
                 "teal": (0.010, 0.27, 0.33)}})
people["PRINTS"].update({("trunks", "body_lime"): (0.84, 0.84, 0.82),
                         ("strawhat", "body_teal"): (0.84, 0.84, 0.80)})
MANNERS.update({
    # At her ease, hips swinging a little.
    "onepiece": dict(turn=9.0, twist=11.0, sway=3.0, swing=0.8, lean=1.0,
                     nod=-3.0, out=(20.0, 20.0), elbow=(18.0, 18.0),
                     wears={"body_skin": ("flesh", {"suit": "onepiece"}),
                            **TRUNKS}),
    # Broad shoulders that roll, arms away from the body.
    "trunks": dict(scale=1.03, twist=14.0, sway=3.0, swing=1.1, lean=1.0,
                   nod=-2.0, wide=0.012, out=(22.0, 22.0), elbow=(24.0, 24.0),
                   press="body_lime", wears={
                       "body_skin": ("flesh", {"under": (0.57, 0.935)}),
                       "body_lime": ("trousers", {"leg": 0.53}),
                       "body_navy": ("belt", {}), "body_cord": ("straps", {}),
                       **TRUNKS}),
    # Light and quick, on her toes.
    "twopiece": dict(scale=0.98, twist=13.0, turn=9.0, swing=1.15, lean=2.0,
                     nod=-4.0, lift=1.2, wide=-0.012, out=(17.0, 17.0),
                     elbow=(26.0, 26.0), wears={
                         "body_skin": ("flesh", {"suit": "twopiece"}),
                         **TRUNKS}),
    # Slow, belly first, feet turned out.
    "strawhat": dict(scale=0.97, twist=6.0, turn=5.0, sway=4.5, swing=0.9,
                     lean=3.0, bend=(2.0, 5.0), nod=-6.0, wide=0.03, lift=0.7,
                     pitch=0.8, out=(28.0, 28.0), elbow=(36.0, 36.0),
                     hat=("head_straw", "head_red"), slips=70.0, wears={
                         "body_skin": ("flesh", {"under": (0.54, 0.925)}),
                         "body_teal": ("trousers", {"leg": 0.5}),
                         "head_straw": ("straw", {}),
                         "head_red": ("cloth", {}),
                         "head_skin": ("skin", {"lines": 1.0}), **TRUNKS})})
for _name in people["PEOPLE"]:
    _how = MANNERS.setdefault(_name, {})
    _how["hold"] = holding(_how.get("hold"))
people.update(joints=joints, drape=drape, printed=printed, hair_of=hair_of,
              load=load)


# --- pictures ----------------------------------------------------------------

# A body under water: the water's colour, how much of it there is just under
# the surface and deep down, and how deep, in m, nothing is left.
WATER = (46, 134, 150)
NEAR, FAR, GONE = 0.42, 0.90, 0.62


def depths(studio, cell, width, path):
    """The same picture with each texel's height: 0 is 0.8 m under the ground,
    or the water, and 1 as much over it."""
    made = bpy.data.materials.new("height")
    made.use_nodes = True
    tree = made.node_tree
    tree.nodes.clear()
    place = tree.nodes.new("ShaderNodeNewGeometry")
    parts = tree.nodes.new("ShaderNodeSeparateXYZ")
    tree.links.new(place.outputs["Position"], parts.inputs["Vector"])
    glow = tree.nodes.new("ShaderNodeEmission")
    tree.links.new(vehicle["math_node"](tree, "ADD", 0.5, vehicle["math_node"](
        tree, "DIVIDE", parts.outputs["Z"], 1.6)), glow.inputs["Color"])
    out = tree.nodes.new("ShaderNodeOutputMaterial")
    tree.links.new(glow.outputs["Emission"], out.inputs["Surface"])
    studio.scene.view_layers[0].material_override = made
    studio.scene.view_settings.view_transform = "Raw"
    return studio.frame(cell, width, 16, path)


def submerge(image, heights, columns, texels):
    """Tints and fades what is under water, in the columns of SWIM."""
    width, height, data = image
    out = bytearray(data)
    wet = [columns[x // texels] in SWIM for x in range(width)]
    for i in range(width * height):
        if not out[4 * i + 3] or not wet[i % width]:
            continue
        deep = 0.8 - 1.6 * heights[2][4 * i] / 255.0
        if deep <= 0.0:
            continue
        much = NEAR + (FAR - NEAR) * soft(deep, 0.0, 0.45)
        much *= soft(deep, 0.0, 0.03)
        for c in range(3):
            out[4 * i + c] = round(out[4 * i + c] * (1.0 - much) +
                                   WATER[c] * much)
        out[4 * i + 3] = round(out[4 * i + 3] * (1.0 - soft(deep, 0.0, GONE)) *
                               (1.0 - 0.12 * soft(deep, 0.0, 0.03)))
    return width, height, bytes(out)


def write_indexed(path, image):
    """A PNG of at most 256 colours with their alpha."""
    width, height, data = image
    texels = [data[i:i + 4] for i in range(0, len(data), 4)]
    colours = sorted(set(texels) | {bytes(4)}, key=lambda c: (c[3], c))
    number = {colour: i for i, colour in enumerate(colours)}
    raw = b"".join(b"\0" + bytes(number[t] for t in texels[y * width:(y + 1) *
                                                           width])
                   for y in range(height))

    def chunk(kind, body):
        return (struct.pack(">I", len(body)) + kind + body +
                struct.pack(">I", zlib.crc32(kind + body)))

    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(
            ">IIBBBBB", width, height, 8, 3, 0, 0, 0)) +
            chunk(b"PLTE", b"".join(c[:3] for c in colours)) +
            chunk(b"tRNS", bytes(c[3] for c in colours)) +
            chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def render(kind, name, samples, out, zoomed, columns):
    cell, apart = (BEACH_CELL, 1) if kind == "beach" else (24, 2)
    poses = (beach(name) if kind == "beach" else
             [run(i, name) for i in range(8)] if kind == "run" else
             people["poses_of"](name))
    columns = columns or list(range(len(poses)))
    people.update(CELL=cell, APART=apart)
    usual = people["poses_of"]
    people["poses_of"] = lambda who: poses
    rows = [2] if zoomed else list(range(people["HEADINGS"]))
    texels = cell * 8 // 3 * (4 if zoomed else 1)
    vehicle["load_car"] = lambda *unused: people["crowd"](name, rows, columns)
    vehicle["dress"] = lambda *unused: None
    vehicle["METRE"] = METRE
    studio = vehicle["Studio"](name, None, 0)
    people["poses_of"] = usual
    studio.turn(0)
    studio.sun.data.angle = math.radians(18.0)
    studio.camera.sensor_fit = "HORIZONTAL"     # also when the sheet is tall
    size = (len(columns) * cell * apart, len(rows) * cell * apart)
    with tempfile.TemporaryDirectory() as temp:
        def shot(take, *more):
            return people["cut"](
                take(size, len(columns) * texels * apart, *more), len(rows),
                len(columns), texels)

        image = shot(studio.frame, samples, os.path.join(temp, "sheet.png"))
        if kind == "beach":
            image = submerge(image, shot(
                lambda *a: depths(studio, *a), os.path.join(temp, "z.png")),
                             columns, texels)
    people["check"](name, image, len(rows), len(columns), texels)
    image = people["bleed"](image)
    end = "" if kind == "walk" else "_" + kind
    path = os.path.join(out, f"person_{name}{end}.png")
    if zoomed:
        people["write_png"](path, image)
    else:
        write_indexed(path, people["few_colours"](image, MANNERS.get(
            name, {}).get("colours", people["COLOURS"])))


# --- towels ------------------------------------------------------------------

CREAM, TEAL = (0.86, 0.77, 0.58), (0.012, 0.36, 0.38)
CORAL, GOLD = (0.80, 0.085, 0.045), (0.90, 0.50, 0.04)
TOWEL = (39, 21)                    # px


def towel_stripes(x, y):
    band = math.floor((x + 0.93) / 0.155)
    return CREAM if band % 2 else TEAL


def towel_pizza(x, y):
    """A slice along the towel, its crust at the head."""
    if max(abs(x) - 0.86, abs(y) - 0.40) > 0.0:
        return CREAM
    along = (0.62 - x) / 1.24           # 0 at the tip, 1 at the crust
    wide = 0.33 * along
    if along > 1.0 and math.hypot((x + 0.62) / 0.11, y / 0.36) < 1.0 or (
            0.93 < along <= 1.0 and abs(y) < 0.35):
        return (0.55, 0.25, 0.06)
    if 0.0 < along < 0.97 and abs(y) < wide:
        for px, py, r in ((-0.42, 0.13, 0.085), (-0.36, -0.14, 0.08),
                          (-0.12, 0.02, 0.085), (0.14, -0.05, 0.07)):
            if math.hypot(x - px, y - py) < r:
                return (0.60, 0.03, 0.02)
        for px, py in ((-0.24, 0.19), (-0.22, -0.05), (0.03, 0.10)):
            if math.hypot((x - px) / 0.045, (y - py) / 0.028) < 1.0:
                return (0.08, 0.33, 0.04)
        return (0.93, 0.58, 0.06)
    return TEAL


def towel_sunny(x, y):
    """Broad stripes along it, and coral ends."""
    if abs(x) > 0.76:
        return CORAL if abs(abs(x) - 0.835) > 0.022 else CREAM
    return GOLD if math.floor((y + 0.485) / 0.139) % 2 == 0 else CREAM


def towels(samples, out):
    """Lit from straight above, as they are drawn at any angle, with a soft
    dark edge where they touch the sand."""
    for name, print_of in (("stripes", towel_stripes), ("pizza", towel_pizza),
                           ("sunny", towel_sunny)):
        def load_towel(*unused):
            bpy.ops.wm.obj_import(filepath=os.path.join(
                HERE, "people", "towel.obj"), forward_axis="Y", up_axis="Z")
            ob = bpy.context.selected_objects[0]
            finer = ob.modifiers.new("finer", "SUBSURF")
            finer.levels = finer.render_levels = 3
            bpy.context.view_layer.objects.active = ob
            bpy.ops.object.modifier_apply(modifier=finer.name)
            ob.data.shade_smooth()
            shade = ob.data.attributes.new("light", "FLOAT", "POINT")
            shade.data.foreach_set("value", [
                1.0 - 14.0 * min(1.0 - abs(v.normal.z), 0.02) +
                0.08 * noise.noise(v.co * 7.0) + 0.05 * noise.noise(
                    v.co * 40.0) - (0.25 * (math.sin(v.co.y * 230.0) > 0.0) if
                                    abs(v.co.x) > 0.905 else 0.0)
                for v in ob.data.vertices])
            dye = ob.data.attributes.new("dye", "FLOAT_VECTOR", "POINT")
            for v, at in zip(ob.data.vertices, dye.data):
                at.vector = print_of(v.co.x, v.co.y)
            made = people["surface"]("towel", CREAM, (0.95, 0.35, 0.0, 200.0,
                                                      0.9))
            tree = made.node_tree
            colour = tree.nodes.new("ShaderNodeAttribute")
            colour.attribute_name = "dye"
            scaled = next(n for n in tree.nodes if n.type == "VECT_MATH")
            tree.links.new(colour.outputs["Vector"], scaled.inputs[0])
            ob.data.materials.clear()
            ob.data.materials.append(made)
            return {"towel": ob}

        vehicle["load_car"], vehicle["METRE"] = load_towel, METRE
        vehicle["dress"] = lambda *unused: None
        studio = vehicle["Studio"](name, None, 0)
        studio.turn(0)
        studio.sun.rotation_quaternion = (1.0, 0.0, 0.0, 0.0)
        studio.sun.data.angle = math.radians(40.0)
        studio.sun.data.energy = 2.1
        width, height = TOWEL[0] * 8 // 3, TOWEL[1] * 8 // 3
        with tempfile.TemporaryDirectory() as temp:
            image = studio.frame(TOWEL, width, samples,
                                 os.path.join(temp, "towel.png"))
        data = bytearray(image[2])
        full = data[3::4]
        for y in range(height):
            for x in range(width):
                near = 0.0
                for v in range(max(y - 3, 0), min(y + 4, height)):
                    for u in range(max(x - 3, 0), min(x + 4, width)):
                        near = max(near, full[v * width + u] / 255.0 * (
                            1.0 - math.hypot(u - x, v - y) / 3.6))
                i = 4 * (y * width + x)
                own, under = data[i + 3] / 255.0, 0.34 * near
                whole = own + under * (1.0 - own)
                for c in range(3):
                    data[i + c] = round(data[i + c] * own / whole
                                        ) if whole else 0
                data[i + 3] = round(255.0 * whole)
        write_indexed(os.path.join(out, f"towel_{name}.png"),
                      people["few_colours"]((width, height, bytes(data))))


KINDS = {"walk": SWIMWEAR, "run": tuple(RUNS), "beach": SWIMWEAR + (
    "swimmer",), "towels": ()}


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    options = {"--out": os.path.join(HERE, "..", "assets", "sprites"),
               "--samples": "256", "--zoomed": "", "--frames": ""}
    for option in options:
        if option in args:
            i = args.index(option)
            options[option] = args[i + 1]
            del args[i:i + 2]
    if not args or args[0] not in KINDS:
        sys.exit("say what: " + ", ".join(KINDS))
    out = os.path.abspath(options["--zoomed"] or options["--out"])
    os.makedirs(out, exist_ok=True)
    kind, samples = args[0], int(options["--samples"])
    if kind == "towels":
        towels(samples, out)
    for name in args[1:] or KINDS[kind]:
        render(kind, name, samples, out, bool(options["--zoomed"]),
               [int(f) for f in options["--frames"].split(",") if f])


main()
