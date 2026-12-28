"""Renders the customers who catch the pizza thrown to them (DESIGN.md "The
customers"): person_<name>_catch.png, 8 columns by 16 headings, indexed. Built
on render_people_moves.py and render_people.py, which it changes as it runs.

    blender -b --factory-startup --python-exit-code 1 \\
        -P art/render_catch.py -- [NAME ...] [--out DIR] [--samples N]
        [--zoomed DIR] [--frames 0,4]

NAME is one of CUSTOMERS (default all). They leave at home what they carry in
the street. The box is that of render_toss.py.
"""

import os
import sys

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


moves = functions_of("render_people_moves.py")
toss = functions_of("render_toss.py")
people = moves["people"]
MANNERS, METRE, foot = people["MANNERS"], people["METRE"], people["foot"]

# Who, and the parts of the model that stay at home.
CUSTOMERS = {"shopper": ("holdl", "holdr"), "parasol": ("holdl", "prop"),
             "student": ("body_red", "body_straps", "body_cord",
                         "body_white"),
             "sunhat": (), "twopiece": (), "strawhat": ()}
SIDE = 0.40                         # m, of the box

# The box's middle in each column that has it: px ahead of the feet and m over
# the ground, the same for everybody whatever their size, as the engine sends
# the flying box to the first of them.
BOXES = {4: (6.5, 1.42), 5: (5.4, 1.05), 6: (5.8, 1.12), 7: (5.8, 1.12)}
HELD = 0.215                        # m from its middle to a hand


# --- the poses ---------------------------------------------------------------

LOOSE = (4.0, 16.0, 24.0, 12.0)     # an arm that is not told where to reach


def poses_of(name):
    """The 8 columns. Forward is where the pizza comes from."""
    how = {**people["GAIT"], **MANNERS[name]}
    wide, scale = max(how["wide"], 0.0), how.get("scale", 1.0)
    out = max(how["out"][0], 16.0)
    # An old back stays bent, but looks up.
    bent = tuple(0.6 * (b - g) for b, g in zip(how["bend"],
                                               people["GAIT"]["bend"]))
    rest = (LOOSE[0], out, LOOSE[2], LOOSE[3])

    def pose(**more):
        made = {"x": 0.0, "z": -0.015, "lean": 0.0, "bend": (1.0, 3.0),
                "turn": 0.0, "twist": 0.0, "roll": 0.0, "arms": (rest, rest),
                "feet": (foot(0.05, wide=wide + 0.02),
                         foot(-0.03, wide=wide + 0.02)),
                "head": (-6.0, 0.0), **more}
        made["bend"] = tuple(a + b for a, b in zip(made["bend"], bent))
        return made

    def at(x, y, z, *hint):
        return "chest", (x, y, z), hint

    def with_box(column, **more):
        ahead, high = BOXES[column]
        return pose(**more, prop=(ahead / METRE / scale, high / scale))

    apart = {"feet": (foot(0.16, 0.0, 0.0, wide + 0.05),
                      foot(-0.16, 0.0, 10.0, wide + 0.05))}
    return [
        # Waiting, and waving high with the right hand: here I am.
        pose(turn=4.0, twist=-3.0, roll=2.0),
        pose(turn=5.0, twist=10.0, roll=-3.0, head=(-12.0, 0.0),
             reach={"r": at(0.17, -0.50, 1.68, -0.2, -1.0, -0.6)}),
        # Ready: the knees bent, both hands out, open.
        pose(**apart, x=-0.05, z=-0.075, lean=10.0, head=(-22.0, 0.0),
             reach={"l": at(0.29, 0.25, 1.22, -0.4, 1.0, -0.7),
                    "r": at(0.29, -0.25, 1.22, -0.4, -1.0, -0.7)}),
        # Reaching up for it, wide, on the toes.
        pose(x=0.02, z=0.0, lean=8.0, head=(-26.0, 0.0),
             feet=(foot(0.10, 0.0, 20.0, wide + 0.05),
                   foot(-0.16, 0.0, 34.0, wide + 0.05)),
             reach={"l": at(0.38, 0.24, 1.50, 0.0, 1.0, -0.6),
                    "r": at(0.38, -0.24, 1.50, 0.0, -1.0, -0.6)}),
        # Caught, at arm's length.
        with_box(4, x=0.0, z=-0.01, lean=6.0, head=(-14.0, 0.0),
                 feet=(foot(0.12, 0.0, 6.0, wide + 0.05),
                       foot(-0.16, 0.0, 26.0, wide + 0.05))),
        # Its weight taken: down in the knees, leaning back.
        with_box(5, **{**apart, "x": -0.08, "z": -0.11, "lean": -7.0},
                 head=(8.0, 0.0)),
        # Holding it: looking at the pizza, and up again at who threw it.
        with_box(6, lean=-2.0, turn=3.0, head=(14.0, 4.0)),
        with_box(7, lean=-3.0, turn=-3.0, roll=2.0, head=(-12.0, -10.0)),
    ]


def hold(made, pose, frame):
    """The box where the pose says, level and square to the way, a hand at
    each side; unseen in the columns without it."""
    if "prop" not in pose:
        return Matrix.Scale(1e-4, 4), {}
    ahead, high = pose["prop"]
    prop = Matrix.Translation((ahead, 0.0, high))
    return prop, {key: (prop @ Vector((-0.03, side * HELD, -0.012)),
                        (-0.6, side, -0.7))
                  for key, side in (("l", 1.0), ("r", -1.0))}


base_load = people["load"]


def load(name):
    """As before, with the box that flew to them."""
    rig, parts, things = base_load(name)
    model = toss["parts"]["Building"]({})
    toss["box"](model)
    # From the units of its model to the size of the couriers' box, turned so
    # that it is square to the way as it is when it lands.
    small = Matrix.Scale(SIDE * toss["METRE"] / toss["SIDE"], 4)
    for ob in model.parts.values():
        ob.data.transform(small @ ob.matrix_world)
        ob.matrix_world = Matrix()
        for edge in ob.modifiers:
            if edge.type == "BEVEL":
                edge.width *= small[0][0]
        parts.append(ob)
        things[ob.name] = "prop"
    return rig, parts, things


for _name, _leaves in CUSTOMERS.items():
    MANNERS[_name]["hold"] = moves["holding"](hold)
    if _leaves:
        MANNERS[_name]["leaves"] = _leaves
people.update(load=load, poses_of=poses_of)


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    options = {"--out": os.path.join(HERE, "..", "assets", "sprites"),
               "--samples": "256", "--zoomed": "", "--frames": ""}
    for option in options:
        if option in args:
            i = args.index(option)
            options[option] = args[i + 1]
            del args[i:i + 2]
    unknown = set(args) - set(CUSTOMERS)
    if unknown:
        sys.exit("no such customer: " + ", ".join(sorted(unknown)))
    out = os.path.abspath(options["--zoomed"] or options["--out"])
    os.makedirs(out, exist_ok=True)
    for name in args or CUSTOMERS:
        moves["render"]("catch", name, int(options["--samples"]), out,
                        bool(options["--zoomed"]),
                        [int(f) for f in options["--frames"].split(",") if f])


main()
