"""What the game's own tests would refuse, or would not notice."""
import math

from buildings import TYPES
from curves import get_lengths
from ground import KERB

STOP = 24        # a lane ends this far before the crossing road's edge
LEAST_LANE = 41  # PC_LEAST_LANE in pc/traffic.h
LONGEST = 14000  # pixels; a road has 2048 samples of 7 px or more
MOST = {"roads": 128, "points in a road": 128, "crossings": 384,
        "islands": 16, "areas": 64, "paths": 96, "points in an outline": 64,
        "buildings": 768, "props": 4096, "bytes": 262144}


def check_roads(roads, crossings):
    """Crossings that are not square, short lanes and dead ends."""
    for c in crossings:
        if c["sine"] < 0.97:
            yield "%s and %s do not cross squarely at %.0f %.0f" % (
                c["roads"][0].name, c["roads"][1].name, *c["place"])
    for road in roads.values():
        lengths = get_lengths(road.curve)
        stops = []
        for c in crossings:
            for k in (0, 1):
                if c["roads"][k] is road:
                    i = max(0, min(int(c["at"][k]), len(lengths) - 2))
                    t = c["at"][k] - i
                    stops.append((lengths[i] + t * (lengths[i + 1]
                                                    - lengths[i]),
                                  c["roads"][1 - k].width / 2))
        stops.sort()
        if len(stops) < 2 and not (road.closed and stops):
            yield "%s has no lanes: it crosses %d roads" % (road.name,
                                                            len(stops))
            continue
        if road.closed:
            stops.append((stops[0][0] + lengths[-1], stops[0][1]))
        elif max(stops[0][0], lengths[-1] - stops[-1][0]) > road.width / 2:
            yield "%s has a dead end" % road.name
        for (a, u), (b, v) in zip(stops, stops[1:]):
            if b - a - u - v - 2 * STOP < LEAST_LANE:
                yield "%s has a lane of only %.0f px" % (
                    road.name, b - a - u - v - 2 * STOP)
        if lengths[-1] > LONGEST:
            yield "%s is %.0f px long" % (road.name, lengths[-1])


def _overlap(p, q):
    """Whether two rectangles touch: no side of either parts them."""
    for corners in (p, q):
        for (ax, ay), (bx, by) in zip(corners, corners[1:3]):
            u, v = bx - ax, by - ay
            one = [x * u + y * v for x, y in p]
            two = [x * u + y * v for x, y in q]
            if max(one) <= min(two) or max(two) <= min(one):
                return False
    return True


def _get_distance(point, corners):
    """From a point to a rectangle, 0 inside."""
    (ax, ay), (bx, by), _, (dx, dy) = corners
    w, h = math.dist(corners[0], corners[1]), math.dist(corners[0], corners[3])
    x, y = point[0] - ax, point[1] - ay
    u = (x * (bx - ax) + y * (by - ay)) / w
    v = (x * (dx - ax) + y * (dy - ay)) / h
    return math.hypot(max(-u, 0, u - w), max(-v, 0, v - h))


def check_buildings(buildings, roads):
    boxes = [(b, b.get_corners(), math.hypot(*TYPES[b.kind][:2]) / 2)
             for b in buildings]
    for i, (a, p, r) in enumerate(boxes):
        for b, q, s in boxes[:i]:
            if (math.dist((a.x, a.y), (b.x, b.y)) < r + s
                    and _overlap(p, q)):
                yield "%s and %s overlap at %d %d" % (a.name, b.name, a.x, a.y)
        for road in roads.values():
            need = road.width / 2 + KERB - 5
            if any(math.dist(c, (a.x, a.y)) < r + need
                   and _get_distance(c, p) < need for c in road.curve):
                yield "%s at %d %d is on %s" % (a.name, a.x, a.y, road.name)


def check_counts(counts):
    for name, count in counts.items():
        if count > MOST[name]:
            yield "%d %s: more than %d" % (count, name, MOST[name])
