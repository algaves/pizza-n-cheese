"""
The ways between the land and the beaches (docs/plans/elevation.md), which are
below a wall: ramps of concrete and mounds of sand heaped against it. Their
places are RAMPS and MOUNDS in places.py.
"""
import math

from buildings import overlap
from clearance import get_distance_to_box
from curves import is_inside, make_box, trace
from places import AREAS, MOUNDS, PARKED, PATHS, PIERS, RAMPS

LEAST_LENGTH = 160  # pixels, for the car to climb back,
LEAST_MOUND = 120   # and up a mound
MOST = 48           # PC_MAX_RAMPS, both together
DRY = 20            # pixels of sand between its lower end and the water
ABOVE = 60          # before its upper end nothing stands,
BELOW = 50          # nor past its lower one,
BESIDE = 14         # nor so near its sides
SPREAD = 1.25       # how much wider a mound is at its foot
PIER = 60           # a pier's cells stay at the land's height
CURB = 9            # at a ramp's sides, in src/game/draw_ramps.c
CELL = 40           # PC_HEIGHT_CELL
CAR = 13            # half a car's width, and some room


class Ramp:
    def __init__(self, x, y, degrees, length, width, sand=False):
        self.x, self.y, self.degrees = x, y, degrees
        self.length, self.width, self.sand = length, width, sand
        self.spread = width * SPREAD if sand else width
        a = math.radians(degrees)
        self.dx, self.dy = math.cos(a), math.sin(a)  # downhill

    def get_place(self, down, right=0):
        return (self.x + self.dx * down - self.dy * right,
                self.y + self.dy * down + self.dx * right)

    def get_box(self, above=ABOVE, below=BELOW, beside=BESIDE):
        if self.sand:  # soft, and it needs no run
            above, below, beside = min(above, 26), min(below, 20), 4
        middle = self.get_place((self.length + below - above) / 2)
        return make_box(*middle, self.length + above + below,
                        self.spread + 2 * beside, self.degrees)

    def get_foot(self, room):
        """What it raises, and some room around it."""
        return make_box(*self.get_place(self.length / 2),
                        self.length + 2 * room, self.width + 2 * room,
                        self.degrees)

    def get_crest(self):
        """Points where a mound is highest."""
        return [self.get_place(self.length * i / 12, self.width * j / 12)
                for i in range(13) for j in range(-3, 4)]

    def __str__(self):
        return "ramp %d %d %d %d %d%s" % (
            self.x, self.y, self.degrees, self.length, self.width,
            " sand" if self.sand else "")


def get_ramps(lands, ground):
    ramps = ([Ramp(*r) for r in RAMPS]
             + [Ramp(*m, sand=True) for m in MOUNDS])
    return [r for r in ramps if ground.get_land(r.x, r.y) in lands]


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
                and not ground.is_below(x, y)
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


def _get_deck_cells():
    """Those cells of the game's heights (src/game/heights.c) that a pier
    touches: all of each stays at the land's height."""
    cells = set()
    for surface, width, (a, b) in PIERS:
        length = math.dist(a, b)
        dx, dy = (b[0] - a[0]) / length, (b[1] - a[1]) / length
        for i in range(int(length // 4) + 1):
            for j in range(-int(width // 8), int(width // 8) + 1):
                cells.add(((a[0] + dx * i * 4 - dy * j * 4) // CELL,
                           (a[1] + dy * i * 4 + dx * j * 4) // CELL))
    return cells


def check_ramps(ramps, ground, roads, buildings, props):
    """What is wrong with their places."""
    if len(ramps) > MOST:
        yield "%d ramps: more than %d" % (len(ramps), MOST)
    decks = _get_deck_cells()
    for i, r in enumerate(ramps):
        box = r.get_box()
        # A mound slopes off to its sides: only its crest meets the land.
        top = r.width / (4 if r.sand else 2)
        if any(overlap(r.get_foot(0), other.get_foot(CURB))
               for other in ramps[:i]):
            yield "%s is too near another" % r
        if r.length < (LEAST_MOUND if r.sand else LEAST_LENGTH):
            yield "%s is too short to climb" % r
        if ground.get_land(r.x, r.y) is None or any(
                ground.is_below(*r.get_place(-15, s * top))
                for s in (-1, 0, 1)):
            yield "%s does not start on the land" % r
        if not ground.is_below(*r.get_place(25)):
            yield "%s starts too far from the wall" % r
        for s in (-1, 0, 1):
            depth = ground.get_shore(*r.get_place(r.length, s * r.spread / 2))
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
        if r.sand and any(
                (x // CELL, y // CELL) in decks for x, y in r.get_crest()):
            yield "%s is under a pier" % r
        for surface, width, points in PATHS:
            if not r.sand and surface == "planks" and any(
                    get_distance_to_box(p, box) < width / 2 + PIER
                    for p in trace(points, False)):
                yield "a pier is too near %s" % r
        for road in roads:
            if any(get_distance_to_box(p, r.get_box(15)) < road.width / 2
                   for p in road.curve):
                yield "%s is on %s" % (r, road.name)
        if find_way(r, ground, roads, buildings, props) is None:
            yield "no way from a street to %s" % r
