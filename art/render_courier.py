"""Renders what the couriers do as the player (DESIGN.md "Doors and getting in",
"The courier's sheets"): they carry a stack or a tower of pizza boxes, and get
in and out of a delivery vehicle. Built on render_people_moves.py and
render_people.py, which it changes as it runs.

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_courier.py -- [NAME ...] [--out DIR] [--samples N]
        [--zoomed DIR] [--frames 0,4] [--measure]

NAME is a sheet: courier_<who>_<what>, with who woman or man and what stack,
stack_run, tower, tower_run or van (default all ten). Writes
person_<NAME>.png, indexed, of at most 255 colours. --measure only says how far
the boxes get from the pivot. The rest as in render_people.py.

The falls are those of render_people.py: render these again if it changes them.
"""

import math
import os
import sys

from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))


def functions_of(script):
    """A sibling script's definitions, without running it."""
    path = os.path.join(HERE, script)
    scope = {"__file__": path}
    with open(path) as source:
        exec(source.read().rsplit("\nmain()", 1)[0], scope)
    return scope


moves = functions_of("render_people_moves.py")
people = moves["people"]
PEOPLE, MANNERS, RUNS = people["PEOPLE"], people["MANNERS"], moves["RUNS"]
METRE = people["METRE"]
foot, turned = people["foot"], people["turned"]
WHO = ("woman", "man")
PX = 1.0 / METRE                    # m

# --- the boxes ---------------------------------------------------------------

THICK = 0.047                       # m from a box to the next
# From the lowest box up: degrees each is turned, and px it is to the left.
# ahead: px each is farther forward than the one below. sway: px the highest one
# goes to each side. From above only the outline tells the number: the tower's
# top box lies across the others, so that eight corners show.
PILES = {
    "stack": dict(turns=(0.0, 12.0, 24.0), left=(0.0, 0.6, -0.2), ahead=0.2,
                  sway=1.0),
    "tower": dict(turns=(0.0, -9.0, 7.0, -5.0, 42.0),
                  left=(0.0, 1.0, -1.1, 0.9, -0.3), ahead=0.45, sway=1.0)}


def pile_of(name):
    return PILES.get(name.rsplit("_", 1)[1])


def box_at(pile, k, pose):
    """Where box k is from the lowest one. The higher ones lag behind the
    step; in a fall ("close") the pile stands straight and stays together."""
    high = k / (len(pile["turns"]) - 1.0)
    close = pose.get("close", 0.0)
    return Matrix.Translation((
        k * pile["ahead"] * PX * (1.0 - close),
        (pile["left"][k] + pile["sway"] * high * pose.get("rock", 0.0)) * PX,
        k * THICK)) @ turned(pile["turns"][k], "Z")


base_joints, base_load = people["joints"], people["load"]


def load(name):
    """As before, with a copy of the pizza box for each more of the pile."""
    rig, parts, things = base_load(name)
    pile = pile_of(name)
    if pile:
        for ob in [o for o in parts if things.get(o.name) == "prop"]:
            for k in range(1, len(pile["turns"])):
                more = ob.copy()
                rig.users_scene[0].collection.objects.link(more)
                parts.append(more)
                things[more.name] = f"prop{k}"
    return rig, parts, things


def joints(pose, name, frame):
    """As before, and a pose may also say aside: degrees the head leans to the
    left, to see past what is carried."""
    pile = pile_of(name)
    made, things = base_joints(pose, name, frame)
    if pose.get("aside"):
        neck = made["chest"] @ people["NECK"]
        lean = (Matrix.Translation(neck) @ made["chest"].to_quaternion(
            ).to_matrix().to_4x4() @ turned(-pose["aside"], "X") @
            made["chest"].to_quaternion().to_matrix().to_4x4().inverted() @
            Matrix.Translation(-neck))
        for bone in ("neck", "head"):
            made[bone] = lean @ made[bone]
        for thing in ("hat", "spin"):
            things[thing] = lean @ things[thing]
    if pile:
        for k in range(len(pile["turns"])):
            things[f"prop{k}"] = things["prop"] @ box_at(pile, k, pose)
    return made, things


def hold_pile(made, pose, frame):
    """As one box, and with more of them the arms spread round the pile."""
    prop, grasp = people["hold_box"](made, pose, frame)
    apart = pose.get("apart", 0.0)
    if apart:
        way = prop.to_3x3()
        grasp = {key: (prop @ Vector((0.0, side * (0.185 + apart), -0.012)),
                       way @ Vector((-0.5, side, -0.15)))
                 for key, side in (("l", 1.0), ("r", -1.0))}
    return prop, grasp


people.update(load=load, joints=joints)

# --- carrying them -----------------------------------------------------------

# How somebody walks and runs under a load: low steps, little turning, leaning
# back against it. boxes: where the lowest one's middle is from the chest.
# head: degrees more (forward, left); aside: see joints().
LOADS = {
    "stack": dict(gait=dict(lean=-3.0, twist=3.0, turn=5.0, lift=0.9),
                  boxes=(0.325, 0.0, -0.13), look=(4.0, 6.0), aside=5.0,
                  apart=0.01),
    "tower": dict(gait=dict(lean=-9.0, bend=(-1.0, 1.0), twist=2.0, turn=4.0,
                            lift=0.8, wide=0.02),
                  boxes=(0.305, 0.0, -0.225), look=(6.0, 14.0), aside=23.0,
                  apart=0.045)}
RUN = {
    "stack": dict(lean=0.0, twist=4.0, turn=6.0, nod=-4.0),
    "tower": dict(lean=-5.0, bend=(-1.0, 1.0), twist=3.0, turn=5.0, kick=0.6,
                  drive=0.65, bounce=0.022, nod=-2.0)}
# m the boxes are held closer, to stay within 11 px of the pivot.
NEARER = {("woman", "tower"): 0.015, ("man", "tower"): 0.036,
          ("man", "stack"): 0.010}
# px a frame, running.
ADVANCE = {("woman", "stack"): 4.0, ("woman", "tower"): 3.4,
           ("man", "stack"): 3.7, ("man", "tower"): 3.2}
# Where the boxes are in the frames that are not steps nor standing.
FALLS = {
    "stack": {10: (0.27, 0.0, -0.11), 11: (0.29, 0.0, -0.11),
              12: (0.235, 0.0, -0.13), 13: (0.19, 0.0, -0.26),
              14: (0.15, 0.0, 0.32), 15: (0.34, 0.0, 0.02)},
    "tower": {10: (0.25, 0.0, -0.18), 11: (0.27, 0.0, -0.18),
              12: (0.235, 0.0, -0.20), 13: (0.19, 0.0, -0.33),
              14: (0.15, 0.0, 0.32), 15: (0.34, 0.0, -0.05)}}

for _who in WHO:
    _one = "courier_" + _who
    for _what, _load in LOADS.items():
        _name = f"{_one}_{_what}"
        PEOPLE[_name] = PEOPLE[_one]
        MANNERS[_name] = {**MANNERS[_one], **_load["gait"], "model": _one,
                          "hold": moves["holding"](hold_pile)}
        MANNERS[_name]["wide"] = (MANNERS[_one]["wide"] +
                                  _load["gait"].get("wide", 0.0))
        RUNS[_name] = {**RUNS[_one], **RUN[_what], "keep": {"held": 0.015},
                       "advance": ADVANCE[_who, _what]}
    PEOPLE[_one + "_van"] = PEOPLE[_one]
    MANNERS[_one + "_van"] = {**MANNERS[_one + "_free"], "hold": moves[
        "holding"](None)}


def carried(poses, name):
    """Those poses with the pile: in both hands, swaying against the step."""
    _, who, what = name.split("_")
    given = LOADS[what]
    out = []
    for i, pose in enumerate(poses):
        nod, look = pose["head"]
        x, y, z = FALLS[what][i] if i >= 10 else given["boxes"]
        pose = {**pose, "box": (x - NEARER.get((who, what), 0.0) -
                                pose.get("held", 0.0), y, z)}
        if i < 8:
            pose["rock"] = -math.sin(2.0 * math.pi * i / 8.0)
        elif i >= 10:
            out.append({**pose, "close": 0.75})
            continue
        else:                           # standing, as upright as in a walk
            pose["lean"] += given["gait"]["lean"]
        pose["aside"], pose["apart"] = given["aside"], given["apart"]
        pose["head"] = nod + given["look"][0], (
            look if i == 9 else look + given["look"][1])
        out.append(pose)
    return out


# --- getting in and out ------------------------------------------------------

LOOSE = (4.0, 16.0, 24.0, 12.0)     # an arm that is not told where to reach


def van_poses():
    """The 8 columns of person_courier_<who>_van.png. Forward is where the
    person looks. Standing it is the side of the vehicle, whose nose is to the
    left: 5.5 px away where the door is opened, 4.6 where the boxes are put in
    and 3 when ducking. What reaches farther is under the roof."""
    still = {"x": 0.0, "z": -0.02, "lean": 0.0, "bend": (1.0, 3.0), "turn": 0.0,
             "twist": 0.0, "roll": 0.0, "arms": (LOOSE, LOOSE),
             "head": (0.0, 0.0)}
    seated = {"x": -0.10, "z": -0.45, "bend": (6.0, 6.0), "open": (6.0, 6.0),
              "feet": (foot(0.36, 0.13, -14.0, 0.05),
                       foot(0.38, 0.13, -14.0, 0.03))}

    def pose(**more):
        return {**still, **more}

    def at(x, y, z, *hint):
        return "world", (x, y, z), hint

    return [
        # The left hand to the handle.
        pose(x=-0.06, z=-0.03, lean=4.0, turn=-6.0, twist=-16.0,
             feet=(foot(0.07, wide=0.01), foot(-0.15, 0.0, 14.0, 0.02)),
             head=(10.0, 20.0),
             reach={"l": at(0.335, 0.16, 1.00, -0.3, 0.45, -1.0)}),
        # Pulling, the weight on the right foot, behind.
        pose(x=-0.17, z=-0.065, lean=-9.0, turn=12.0, twist=12.0,
             feet=(foot(0.08, 0.0, -10.0, 0.03), foot(-0.25, 0.0, 6.0, 0.05)),
             arms=(LOOSE, (28.0, 26.0, 46.0, 10.0)), head=(6.0, 14.0),
             reach={"l": at(0.17, 0.25, 1.02, -0.5, 1.0, -0.5)}),
        # Ducking, the right foot on the sill, the left hand in under the
        # roof's edge: the elbow must not come through the open door.
        pose(x=-0.06, z=-0.10, lean=26.0, bend=(9.0, 9.0), turn=6.0, twist=2.0,
             feet=(foot(-0.18, 0.0, 22.0, 0.05), foot(0.18, 0.26, 0.0, 0.02)),
             head=(6.0, 6.0),
             reach={"l": at(0.50, 0.15, 1.12, -0.2, 0.3, -1.0),
                    "r": at(0.40, -0.10, 0.92, -0.3, -1.0, -0.3)}),
        # Sitting down sideways, the left leg still out, beside and behind.
        pose(x=-0.02, z=-0.19, lean=24.0, bend=(9.0, 8.0), turn=0.0,
             twist=-6.0,
             feet=(foot(-0.22, 0.0, 12.0, 0.24), foot(0.32, 0.18, 0.0, 0.02)),
             open=(12.0, 0.0), head=(0.0, 14.0),
             reach={"l": at(0.40, 0.12, 0.98, -0.4, 0.5, -1.0),
                    "r": at(0.36, -0.12, 0.90, -0.3, -0.6, -1.0)}),
        # Seated, both hands on the wheel; and the left one to the door.
        pose(**seated, lean=-10.0,
             reach={"l": at(0.29, 0.14, 0.90, -0.4, 0.4, -1.0),
                    "r": at(0.29, -0.14, 0.90, -0.4, -0.4, -1.0)}),
        pose(**{**seated, "twist": 12.0, "roll": -4.0}, lean=-6.0,
             head=(4.0, 38.0),
             reach={"l": at(0.03, 0.515, 0.90, -0.6, 0.0, -1.0),
                    "r": at(0.29, -0.14, 0.90, -0.4, -0.4, -1.0)}),
        # Pushing the door, the weight on the left foot, in front.
        pose(x=-0.17, z=-0.075, lean=15.0, bend=(3.0, 4.0), turn=-12.0,
             twist=-16.0,
             feet=(foot(0.02, 0.0, 0.0, 0.03), foot(-0.50, 0.0, 36.0, 0.03)),
             arms=(LOOSE, (34.0, 24.0, 52.0, 10.0)), head=(-6.0, 22.0),
             reach={"l": at(0.32, 0.23, 1.10, -0.3, 0.6, -1.0)}),
        # Leaning in through the door, both arms inside.
        pose(x=-0.15, z=-0.07, lean=34.0, bend=(12.0, 10.0),
             feet=(foot(0.06, 0.0, 0.0, 0.02), foot(-0.30, 0.0, 28.0, 0.03)),
             head=(-26.0, 0.0),
             reach={"l": at(0.53, 0.12, 0.84, -0.3, 0.6, -1.0),
                    "r": at(0.51, -0.13, 0.84, -0.3, -0.6, -1.0)}),
    ]


# --- pictures ----------------------------------------------------------------

SHEETS = [f"courier_{who}_{what}" for who in WHO for what in (
    "stack", "stack_run", "tower", "tower_run", "van")]
usual_poses, usual_run = people["poses_of"], moves["run"]


def poses_of(name):
    if name.endswith("_van"):
        return van_poses()
    return carried(usual_poses(name), name) if pile_of(name) else (
        usual_poses(name))


def run(i, name):
    # The left foot lands a little before a walker's: the sway goes with it.
    return carried([usual_run(k, name) for k in range(8)], name)[i]


people["poses_of"], moves["run"] = poses_of, run


def measure(sheet):
    """How far the boxes get from the pivot, in px, in each frame."""
    name = sheet.removesuffix("_run")
    pile = pile_of(name)
    if not pile:
        return
    scale = MANNERS[name]["scale"]
    for i, pose in enumerate([run(i, name) for i in range(8)] if
                             sheet != name else poses_of(name)):
        things = joints(pose, name, i)[1]
        spots = [things[f"prop{k}"] @ Vector((x, y, 0.0)) * (scale * METRE)
                 for k in range(len(pile["turns"]))
                 for x in (-0.195, 0.195) for y in (-0.195, 0.195)]
        print(sheet, i, "x %.1f..%.1f y %.1f..%.1f far %.1f" % (
            min(s.x for s in spots), max(s.x for s in spots),
            min(s.y for s in spots), max(s.y for s in spots),
            max(s.xy.length for s in spots)))


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    options = {"--out": os.path.join(HERE, "..", "assets", "sprites"),
               "--samples": "256", "--zoomed": "", "--frames": ""}
    for option in options:
        if option in args:
            i = args.index(option)
            options[option] = args[i + 1]
            del args[i:i + 2]
    measuring = "--measure" in args
    args = [a for a in args if a != "--measure"]
    unknown = set(args) - set(SHEETS)
    if unknown:
        sys.exit("no such sheet: " + ", ".join(sorted(unknown)))
    out = os.path.abspath(options["--zoomed"] or options["--out"])
    os.makedirs(out, exist_ok=True)
    for sheet in args or SHEETS:
        if measuring:
            measure(sheet)
            continue
        name = sheet.removesuffix("_run")
        columns = [int(f) for f in options["--frames"].split(",") if f]
        moves["render"]("walk" if name == sheet else "run", name,
                        int(options["--samples"]), out,
                        bool(options["--zoomed"]), columns)


main()
