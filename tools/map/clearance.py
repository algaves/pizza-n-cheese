"""Whether something solid has room where it stands."""
import math

from buildings import TYPES

# What each kind's foot needs around it, in pixels: a pot, a post, a leg.
SOLID = {"basil": 7, "fir": 7, "palm": 7, "lamp": 3, "lamp_double": 3,
         "crane": 8}
GAP = 1.5      # between it and a road
WALL_GAP = 3   # and a wall
CORNER = 40    # beside a road it keeps this far from any other road,
BESIDE = 30    # which is when it is nearer than this
# A boulevard's median, as in src/game/ground_at.c.
MEDIAN_HALF, MEDIAN_CLEAR = 16, 12
CELL = 160


def _get_distance(point, a, b):
    """From a point to a segment."""
    dx, dy = b[0] - a[0], b[1] - a[1]
    t = ((point[0] - a[0]) * dx + (point[1] - a[1]) * dy) / (
        dx * dx + dy * dy or 1)
    t = max(0, min(1, t))
    return math.dist(point, (a[0] + t * dx, a[1] + t * dy))


def get_distance_to_box(point, corners):
    """From a point to a rectangle, 0 inside."""
    (ax, ay), (bx, by), _, (dx, dy) = corners
    w, h = math.dist(corners[0], corners[1]), math.dist(corners[0], corners[3])
    x, y = point[0] - ax, point[1] - ay
    u = (x * (bx - ax) + y * (by - ay)) / w
    v = (x * (dx - ax) + y * (dy - ay)) / h
    return math.hypot(max(-u, 0, u - w), max(-v, 0, v - h))


class Clearance:
    """The roads and buildings of a level, found by place."""

    def __init__(self, roads, buildings):
        self.roads, self.buildings = {}, {}
        for road in roads:
            reach = road.width / 2 + CORNER
            for a, b in zip(road.curve, road.curve[1:]):
                self._add(self.roads, (a, b), reach, (road, a, b))
        for b in buildings:
            corners = b.get_corners()
            self._add(self.buildings, corners, 20, (b, corners))
            corners = b.get_forecourt()
            if corners:
                self._add(self.buildings, corners, 20, (b, corners))

    @staticmethod
    def _add(cells, points, reach, item):
        xs, ys = [p[0] for p in points], [p[1] for p in points]
        for cx in range(int((min(xs) - reach) // CELL),
                        int((max(xs) + reach) // CELL) + 1):
            for cy in range(int((min(ys) - reach) // CELL),
                            int((max(ys) + reach) // CELL) + 1):
                cells.setdefault((cx, cy), []).append(item)

    def find_fault(self, kind, x, y):
        """What a solid prop there is in the way of, or None."""
        if kind not in SOLID:
            return None
        radius, cell = SOLID[kind], (x // CELL, y // CELL)
        for b, corners in self.buildings.get(cell, ()):
            if get_distance_to_box((x, y), corners) < radius + WALL_GAP:
                return b.name
        away = {}  # from each road's middle
        for road, a, b in self.roads.get(cell, ()):
            d = _get_distance((x, y), a, b)
            if d < away.get(road, math.inf):
                away[road] = d
        edges = sorted(((d - road.width / 2, road.name, road)
                        for road, d in away.items()), key=lambda e: e[:2])
        if not edges:
            return None
        edge, name, road = edges[0]
        other = edges[1][0] if len(edges) > 1 else math.inf
        if edge < radius + GAP:
            if ("boulevard" in road.words
                    and away[road] <= MEDIAN_HALF - radius
                    and other >= MEDIAN_CLEAR + radius):
                return None
            return name
        if edge < BESIDE and other < CORNER:
            return "the corner of %s and %s" % (name, edges[1][1])
        return None
