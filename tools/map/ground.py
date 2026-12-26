"""What is land, and which of it is free, on a grid of 10 px."""
import math

from coasts import COASTS
from curves import find_crossings, get_box, is_inside, trace
from places import AREAS, PATHS, PROMENADE, SPANS

SIZE = 4480   # pixels from the middle of the map to its edges
CELL = 10
SIDE = 2 * SIZE // CELL
KERB = 10     # free ground beside a road
SHORE = 26    # and between the walls and the water
SEAWALL = 12  # a beach not so deep is none


class Mask:
    """One byte for each cell; 0 is free."""

    def __init__(self, other=None):
        self.cells = bytearray(other.cells) if other else bytearray(SIDE * SIDE)

    def fill(self, corners, value=1):
        """All cells with their middle inside a closed outline."""
        ys = [y for _, y in corners]
        low = max(0, int((min(ys) + SIZE) / CELL))
        high = min(SIDE, int((max(ys) + SIZE) / CELL) + 1)
        edges = list(zip(corners, corners[1:] + corners[:1]))
        for row in range(low, high):
            y = row * CELL - SIZE + CELL / 2
            xs = sorted((c - a) * (y - b) / (d - b) + a
                        for (a, b), (c, d) in edges if (b > y) != (d > y))
            for x0, x1 in zip(xs[::2], xs[1::2]):
                first = max(0, math.ceil((x0 + SIZE - CELL / 2) / CELL))
                last = min(SIDE, int((x1 + SIZE - CELL / 2) / CELL) + 1)
                if last > first:
                    self.cells[row * SIDE + first:row * SIDE + last] = (
                        bytes([value]) * (last - first))

    def stroke(self, curve, get_reach):
        """All cells within a reach of a curve; it may differ along it."""
        last = None
        for i, (x, y) in enumerate(curve):
            if last and math.dist(last, (x, y)) < CELL * 0.8:
                continue
            last = (x, y)
            reach = get_reach(i)
            cells = int(reach // CELL) + 1
            col, row = int((x + SIZE) / CELL), int((y + SIZE) / CELL)
            for r in range(max(0, row - cells), min(SIDE, row + cells + 1)):
                for c in range(max(0, col - cells), min(SIDE, col + cells + 1)):
                    if math.hypot(c * CELL - SIZE + CELL / 2 - x,
                                  r * CELL - SIZE + CELL / 2 - y) < reach + 3:
                        self.cells[r * SIDE + c] = 1

    def get(self, x, y):
        col, row = int((x + SIZE) / CELL), int((y + SIZE) / CELL)
        if not (0 <= col < SIDE and 0 <= row < SIDE):
            return 1
        return self.cells[row * SIDE + col]

    def is_free(self, corners):
        """No cell taken under a rectangle, looked at every 9 px."""
        a, b, c, d = corners
        across = max(2, int(math.dist(a, b) / 9))
        down = max(2, int(math.dist(b, c) / 9))
        return not any(
            self.get(a[0] + (b[0] - a[0]) * i / across
                     + (d[0] - a[0]) * j / down,
                     a[1] + (b[1] - a[1]) * i / across
                     + (d[1] - a[1]) * j / down)
            for i in range(across + 1) for j in range(down + 1))


class Coast:
    """A land's outline, a sample every 8 px, and its beach's depth there."""

    def __init__(self, name, surface, points):
        self.name, self.surface, self.points = name, surface, points
        self.curve, self.beach = [], []
        places = [p[:2] for p in points]
        depths = [p[2] if len(p) > 2 else 0 for p in points]
        whole = trace(places, True)
        ends = [min(range(len(whole) - 1),
                    key=lambda i: math.dist(whole[i], p)) for p in places]
        ends.append(len(whole) - 1)
        for k in range(len(places)):
            to = depths[(k + 1) % len(depths)]
            for i in range(ends[k], ends[k + 1]):
                t = (i - ends[k]) / (ends[k + 1] - ends[k])
                self.beach.append(depths[k] + (to - depths[k]) * t)
        self.curve = whole
        self.beach.append(self.beach[0])
        self.box = get_box(whole)

    def contains(self, x, y):
        left, top, right, bottom = self.box
        return (left < x < right and top < y < bottom
                and is_inside(self.curve, x, y))


class Ground:
    def __init__(self, roads, coasts=COASTS):
        self.coasts = {n: Coast(n, *c) for n, c in coasts.items()}
        self.names = [None] + list(self.coasts)
        self.land = Mask()
        for i, coast in enumerate(self.coasts.values()):
            self.land.fill(coast.curve[:-1], i + 1)
        self.crossings = find_crossings(roads.values())
        self.low = None
        self.taken = Mask()
        self.taken.cells = bytearray(not v for v in self.land.cells)
        for coast in self.coasts.values():
            self.taken.stroke(coast.curve, lambda i: max(
                SHORE, coast.beach[i] + 6 if coast.beach[i] else 0))
        for road in roads.values():
            self.taken.stroke(road.curve, lambda i: road.width / 2 + KERB)
        for surface, points in AREAS[1:]:  # houses stand on the first
            self.taken.fill(trace(points, True)[:-1])
        for width, points in [p[1:] for p in PATHS] + [PROMENADE]:
            self.taken.stroke(trace(points, False), lambda i: width / 2 + 4)

    def get_land(self, x, y):
        """The name of the land at a point, or None."""
        if max(abs(x), abs(y)) >= SIZE:
            return None
        cell = (int((y + SIZE) / CELL) * SIDE + int((x + SIZE) / CELL))
        return self.names[self.land.cells[cell]]


    def get_coast(self, x, y):
        """The coast around a point, how far the water is, and how deep the
        beach there; None in the sea."""
        land = self.get_land(x, y)
        if land is None:
            return None
        coast = self.coasts[land]
        i = min(range(len(coast.curve)),
                key=lambda i: math.dist(coast.curve[i], (x, y)))
        return coast, math.dist(coast.curve[i], (x, y)), coast.beach[i]

    def get_shore(self, x, y):
        """From the water, 0 in it."""
        found = self.get_coast(x, y)
        return found[1] if found else 0

    def is_low(self, x, y):
        """Whether it is sand or water."""
        if self.low is None:
            self.low = Mask()
            self.low.cells = bytearray(not v for v in self.land.cells)
            for coast in self.coasts.values():
                self.low.stroke(coast.curve, lambda i: coast.beach[i] - 3)
        return self.low.get(x, y)

    def is_below(self, x, y):
        """is_low, but as the game has it where a beach ends: from the nearest
        place of the coast, and shallower there (src/game/shore_find.c)."""
        if not self.is_low(x, y):
            return False
        found = self.get_coast(x, y)
        if found is None:
            return True
        _, shore, beach = found
        return (beach >= SEAWALL
                and shore < min(beach, 2 * (beach - SEAWALL)))


def get_lands(road, ground):
    """The lands a road touches, from its first point on."""
    out = []
    for x, y in road.curve:
        land = ground.get_land(x, y)
        if land and land not in out:
            out.append(land)
    return out


def find_bridges(road, ground):
    """Where a road is over the sea: the two lands and its samples there."""
    out, run, last = [], [], None
    for place in road.curve:
        land = ground.get_land(*place)
        if land is None:
            run.append(place)
            continue
        if run and last:
            out.append((last, land, run))
        run, last = [], land
    return [b for b in out if len(b[2]) > 1]


def find_spans(roads, ground):
    """The clear ones of them: what SPANS calls each, and its samples."""
    return [((road.name, a, b), run) for road in roads
            for a, b, run in find_bridges(road, ground)
            if (road.name, a, b) in SPANS]
