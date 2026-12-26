"""
Ramps from the land down to the beaches (docs/plans/elevation.md): the sand is
below a wall, and these are the only way back up. Their places are RAMPS in
places.py.
"""
import math

from clearance import get_distance_to_box
from curves import is_inside, make_box, trace
from places import AREAS, PARKED, PATHS, RAMPS

LEAST_LENGTH = 160  # pixels, for the car to climb back
MOST = 16           # PC_MAX_RAMPS
DRY = 20            # pixels of sand between its lower end and the water
ABOVE = 60          # before its upper end nothing stands,
BELOW = 50          # nor past its lower one,
BESIDE = 14         # nor so near its sides
PIER = 60           # a pier's cells stay at the land's height
CAR = 13            # half a car's width, and some room
WALK = 24           # as deep as the boardwalk is


class Ramp:
    def __init__(self, x, y, degrees, length, width):
        self.x, self.y, self.degrees = x, y, degrees
        self.length, self.width = length, width
        a = math.radians(degrees)
        self.dx, self.dy = math.cos(a), math.sin(a)  # downhill

    def get_place(self, down, right=0):
        return (self.x + self.dx * down - self.dy * right,
                self.y + self.dy * down + self.dx * right)

    def get_box(self, above=ABOVE, below=BELOW, beside=BESIDE):
        middle = self.get_place((self.length + below - above) / 2)
        return make_box(*middle, self.length + above + below,
                        self.width + 2 * beside, self.degrees)

    def __str__(self):
        return "ramp %d %d %d %d %d" % (self.x, self.y, self.degrees,
                                        self.length, self.width)


def get_ramps(lands, ground):
    ramps = [Ramp(*r) for r in RAMPS]
    return [r for r in ramps if ground.get_land(r.x, r.y) in lands]


def cut_path(path, ramps):
    """The parts of a walk along the wall that no ramp breaks."""
    surface, width, points = path
    if len(points) == 2 or surface != "planks":
        return [path]
    boxes = [r.get_box(80, 0, 45) for r in ramps]
    parts, part = [], []
    for p in trace(points, False, 40):
        if any(get_distance_to_box(p, b) == 0 for b in boxes):
            parts.append(part)
            part = []
        else:
            part.append(p)
    parts.append(part)
    return [(surface, width, p) for p in parts if len(p) > 1]


def find_way(ramp, ground, roads, buildings, props):
    """How far a car drives from its upper end to a street on the land, on a
    grid of 10 px; None if it cannot."""
    near = 900
    boxes = [b.get_corners(CAR) for b in buildings
             if math.dist((b.x, b.y), (ramp.x, ramp.y)) < near + 200]
    feet = [(x, y) for kind, x, y, _ in props
            if kind not in ("parasol", "boat", "ship")]
    feet = {(int(x // 10) + i, int(y // 10) + j) for x, y in feet
            for i in range(-2, 3) for j in range(-2, 3)
            if math.dist((x, y), (ramp.x, ramp.y)) < near + 100}
    water = [trace(p, True) for s, p in AREAS if s == "water"]
    streets = {}
    for road in roads:
        for p in road.curve:
            if math.dist(p, (ramp.x, ramp.y)) < near + 200:
                streets.setdefault((p[0] // 100, p[1] // 100), []).append(
                    (p, road.width / 2 - 15))

    def is_street(x, y):
        return any(math.dist((x, y), p) < half
                   for i in range(-2, 3) for j in range(-2, 3)
                   for p, half in streets.get((x // 100 + i, y // 100 + j), ()))

    def is_free(x, y):
        return ((int(x // 10), int(y // 10)) not in feet
                and not ground.is_low(x, y)
                and not any(get_distance_to_box((x, y), b) == 0
                            for b in boxes)
                and not any(is_inside(w, x, y) for w in water))

    here = [ramp.get_place(-20)]
    seen, far = {(round(here[0][0] / 10), round(here[0][1] / 10))}, 0
    while here and far < near:
        far += 10
        there = []
        for x, y in here:
            for dx, dy in ((10, 0), (-10, 0), (0, 10), (0, -10)):
                u, v = x + dx, y + dy
                key = (round(u / 10), round(v / 10))
                if key in seen:
                    continue
                seen.add(key)
                if is_street(u, v):
                    return far
                if is_free(u, v):
                    there.append((u, v))
        here = there
    return None


def check_ramps(ramps, ground, roads, buildings, props):
    """What is wrong with their places."""
    if len(ramps) > MOST:
        yield "%d ramps: more than %d" % (len(ramps), MOST)
    for r in ramps:
        box = r.get_box()
        if r.length < LEAST_LENGTH:
            yield "%s is too short to climb" % r
        if ground.get_land(r.x, r.y) is None or any(
                ground.is_low(*r.get_place(-15, s * r.width / 2))
                for s in (-1, 0, 1)):
            yield "%s does not start on the land" % r
        if not ground.is_low(*r.get_place(25)):
            yield "%s starts too far from the wall" % r
        for s in (-1, 0, 1):
            depth = ground.get_shore(*r.get_place(r.length, s * r.width / 2))
            if depth < DRY:
                yield "%s ends %.0f px from the water" % (r, depth)
        for b in buildings:
            if any(get_distance_to_box(c, box) == 0
                   for c in b.get_corners()) or any(
                    get_distance_to_box(c, b.get_corners()) == 0 for c in box):
                yield "%s is in the way of %s" % (b.name, r)
        for kind, x, y, _ in (*props, *PARKED):
            if get_distance_to_box((x, y), box) == 0:
                yield "%s at %d %d is in the way of %s" % (kind, x, y, r)
        for surface, width, points in PATHS:
            if surface == "planks" and width != WALK and any(
                    get_distance_to_box(p, box) < width / 2 + PIER
                    for p in trace(points, False)):
                yield "a pier is too near %s" % r
        for road in roads:
            if any(get_distance_to_box(p, r.get_box(15)) < road.width / 2
                   for p in road.curve):
                yield "%s is on %s" % (r, road.name)
        if find_way(r, ground, roads, buildings, props) is None:
            yield "no way from a street to %s" % r
