"""Whether what floats lies on open water, and the cranes on their piers."""
import math

from buildings import overlap
from clearance import get_distance_to_box
from curves import make_box
from places import PIERS

SIZES = {"boat": (44, 19), "ship": (193, 58)}  # their pictures, in DESIGN.md
FEET = 52, 97    # a crane's, along its pier and across
ROOM = 4         # pixels of water around it
WANDER = 9       # as far as the sand may stray out, in src/game/shore_find.c
SAMPLE = 1.5     # what the samples of a coast cut off its bends
RAIL = 6         # past a bridge's edge
APPROACH = 100   # inland of a pier: a van and its way to line up with it
CELL = 200


def get_outline(kind, x, y, degrees, room=0):
    length, width = SIZES[kind]
    return make_box(x, y, length + 2 * room, width + 2 * room, degrees)


def is_on_pier(x, y, degrees):
    """Whether a crane there has its feet on a pier."""
    piers = [_get_pier(p) for p in PIERS]
    return any(all(get_distance_to_box(c, p) < 0.01
                   for c in make_box(x, y, *FEET, degrees)) for p in piers)


def _get_pier(pier):
    _, width, (a, b) = pier
    return make_box((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, math.dist(a, b),
                    width, math.degrees(math.atan2(b[1] - a[1], b[0] - a[0])))


def get_entrances():
    """The way onto each pier: the pier and what is straight before it, past
    both ends, as one of them is on land."""
    return [make_box((a[0] + b[0]) / 2, (a[1] + b[1]) / 2,
                     math.dist(a, b) + 2 * APPROACH, width,
                     math.degrees(math.atan2(b[1] - a[1], b[0] - a[0])))
            for _, width, (a, b) in PIERS]


class Harbour:
    def __init__(self, ground, roads):
        self.ground, self.cells = ground, {}
        self.piers = [_get_pier(p) for p in PIERS]
        self.afloat = []
        for coast in ground.coasts.values():
            for p, beach in zip(coast.curve, coast.beach):
                self._add(p, SAMPLE + (WANDER if beach > 0 else 0), coast.name)
        for road in roads:
            for p in road.curve:
                self._add(p, road.width / 2 + RAIL, road.name)

    def _add(self, p, reach, name):
        self.cells.setdefault((p[0] // CELL, p[1] // CELL), []).append(
            (p, reach, name))

    def keep_clear(self, way, reach):
        """Of the boats that sail along it."""
        for p in way:
            self._add(p, reach, "the way of a boat")

    def find_fault(self, kind, x, y, degrees):
        """What a boat or a ship there touches, or None."""
        box = get_outline(kind, x, y, degrees, ROOM)
        land = self.ground.get_land(x, y)
        if land:
            return land
        for i in (-1, 0, 1):
            for j in (-1, 0, 1):
                for p, reach, name in self.cells.get(
                        (x // CELL + i, y // CELL + j), ()):
                    if get_distance_to_box(p, box) < reach:
                        return name
        if any(overlap(box, p) for p in self.piers):
            return "a pier"
        for other, (u, v), outline in self.afloat:
            if math.dist((u, v), (x, y)) < 210 and overlap(box, outline):
                return "the %s at %d %d" % (other, u, v)
        return None

    def moor(self, kind, x, y, degrees):
        self.afloat.append((kind, (x, y), get_outline(kind, x, y, degrees)))
