"""What the game's own tests would refuse, or would not notice."""
import math

from afloat import SIZES, Harbour, is_on_pier
from buildings import TYPES, overlap
from clearance import SOLID, Clearance, get_distance_to_box
from curves import get_box, get_lengths, is_inside, trace
from ground import KERB, find_bridges
from places import AREAS, PATHS
from props import is_before_pier

SAND = 12        # under this the game builds a sea wall
BEACH = 150      # how deep a beach is, but for its ends
TAPER = 220
LAND = 50        # from the edges of a junction to the water, pavement included
STOP = 24        # a lane ends this far before the crossing road's edge
LEAST_LANE = 41  # PC_LEAST_LANE in pc/traffic.h
LONGEST = 14000  # pixels; a road has 2048 samples of 7 px or more
MOST = {"roads": 128, "points in a road": 128, "crossings": 384,
        "islands": 16, "areas": 64, "paths": 96, "points in an outline": 64,
        "buildings": 768, "props": 4096, "items": 64, "bytes": 262144}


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


def check_crossings(crossings, ground):
    """Junctions too near the water: a bridge begins after them."""
    for c in crossings:
        (a, b), (x, y) = c["roads"], c["place"]
        i = max(0, min(int(c["at"][0]), len(a.curve) - 2))
        p, q = a.curve[i], a.curve[i + 1]
        length = math.dist(p, q)
        dx, dy = (q[0] - p[0]) / length, (q[1] - p[1]) / length
        room = min((max(abs((u - x) * dx + (v - y) * dy) - b.width / 2,
                        abs((v - y) * dx - (u - x) * dy) - a.width / 2)
                    for coast in ground.coasts.values()
                    for u, v in coast.curve
                    if abs(u - x) < 400 and abs(v - y) < 400), default=LAND)
        if ground.get_land(x, y) is None or room < LAND:
            yield "%s and %s meet %.0f px from the water at %.0f %.0f" % (
                a.name, b.name, room, x, y)


def check_sides(roads, ground):
    """Streets with a side over the water where the game finds no bridge: it
    looks for one along the middle, and for its rails a width past its ends."""
    for road in roads.values():
        decks = [p for _, _, run in find_bridges(road, ground) for p in run]
        for (x, y), (u, v) in zip(road.curve, road.curve[1:]):
            length = math.dist((x, y), (u, v))
            if length == 0:
                continue
            for side in (-road.width / 2, road.width / 2):
                at = (x - (v - y) / length * side, y + (u - x) / length * side)
                if ground.get_land(*at) is None and not any(
                        math.dist((x, y), p) < road.width for p in decks):
                    yield "%s has a side over the water at %.0f %.0f" % (
                        road.name, *at)


def check_buildings(buildings, roads):
    boxes = [(b, b.get_corners(), math.hypot(*TYPES[b.kind][:2]) / 2)
             for b in buildings]
    for i, (a, p, r) in enumerate(boxes):
        for b, q, s in boxes[:i]:
            if (math.dist((a.x, a.y), (b.x, b.y)) < r + s
                    and overlap(p, q)):
                yield "%s and %s overlap at %d %d" % (a.name, b.name, a.x, a.y)
        for road in roads.values():
            need = road.width / 2 + KERB - 5
            if any(math.dist(c, (a.x, a.y)) < r + need
                   and get_distance_to_box(c, p) < need for c in road.curve):
                yield "%s at %d %d is on %s" % (a.name, a.x, a.y, road.name)


def check_forecourts(buildings, roads, props, parked):
    """Anything in the way before a garage or a gas station, and one that
    does not reach its street."""
    for b in buildings:
        court = b.get_forecourt()
        if not court:
            continue
        where = "before the %s at %d %d" % (b.name, b.x, b.y)
        for o in buildings:
            if o is not b and overlap(o.get_corners(), court):
                yield "%s is %s" % (o.name, where)
        for kind, x, y, _ in (*props, *parked):
            room = SOLID.get(kind, 0 if kind == "parasol" else 25)
            if get_distance_to_box((x, y), court) < room:
                yield "%s at %d %d is %s" % (kind, x, y, where)
        _, (_, end) = b.get_apron()
        edge = min(math.dist(end, p) - r.width / 2
                   for r in roads.values() for p in r.curve)
        if not -8 < edge < 8:
            yield "the road is %.0f px from the ground %s" % (edge, where)


def find_beaches(ground):
    """Each stretch of sand: its land, the middle of its waterline, its length
    and its least depth, from the land's edge to the nearest water, but for
    TAPER along that edge at both ends."""
    for coast in ground.coasts.values():
        q, count = coast.curve, len(coast.curve) - 1
        sand = [b >= SAND for b in coast.beach[:-1]]
        if True not in sand or all(sand):
            continue
        start, run = sand.index(False), []
        for i in range(start, start + count + 1):
            if sand[i % count]:
                run.append(i % count)
                continue
            if run:
                edge = [e for e in (_get_edge(coast, k) for k in run) if e]
                far = get_lengths([p for p, _ in edge])
                yield (coast.name, q[run[len(run) // 2]],
                       get_lengths([q[k] for k in run])[-1],
                       min((w for (_, w), d in zip(edge, far)
                            if TAPER < d < far[-1] - TAPER), default=0))
            run = []


def _get_edge(coast, k):
    """The land's edge behind a sample of the waterline, and how far the water
    is from there; None where another part of the coast is nearer."""
    q, count = coast.curve, len(coast.curve) - 1
    a, b = q[(k - 3) % count], q[(k + 3) % count]
    length = math.dist(a, b)
    nx, ny = (a[1] - b[1]) / length, (b[0] - a[0]) / length
    if not coast.contains(q[k][0] + nx * 9, q[k][1] + ny * 9):
        nx, ny = -nx, -ny
    deep = coast.beach[k]
    p = q[k][0] + nx * deep, q[k][1] + ny * deep
    width = min(math.dist(q[(k + i) % count], p) for i in range(-45, 46))
    return (p, width) if width > deep - 5 else None


def check_shores(ground, roads, buildings):
    """Thin beaches, bridges that land on sand, and buildings on it."""
    for land, (x, y), _, width in find_beaches(ground):
        if width < BEACH:
            yield "the beach of %s at %.0f %.0f is only %.0f px deep" % (
                land, x, y, width)
    for road in roads.values():
        for a, b, run in find_bridges(road, ground):
            for land, (x, y) in ((a, run[0]), (b, run[-1])):
                coast = ground.coasts[land]
                if any(coast.beach[i] >= SAND
                       and math.dist(p, (x, y)) < road.width / 2 + 10
                       for i, p in enumerate(coast.curve)):
                    yield "%s lands on the sand of %s" % (road.name, land)
    yield from _check_sand(ground)
    for b in buildings:
        if any(ground.is_low(*p) for p in b.get_corners(4)):
            yield "%s at %d %d is on the sand" % (b.name, b.x, b.y)


def _check_sand(ground):
    """Another ground laid over a beach: only planks and concrete may be."""
    grounds = [(s, trace(p, True)) for s, p in AREAS]
    walks = [(s, w, trace(p, False)) for s, w, p in PATHS
             if s not in ("planks", "concrete")]
    boxes = [get_box(p) for _, p in grounds]
    for coast in ground.coasts.values():
        found = {}
        for k in range(0, len(coast.curve) - 1, 3):
            edge = coast.beach[k] >= SAND and _get_edge(coast, k)
            if not edge:
                continue
            (x, y), (u, v) = edge[0], coast.curve[k]
            for i in range(10):  # from the water to near the edge
                at = u + (x - u) * i / 10, v + (y - v) * i / 10
                for (s, line), (left, top, right, bottom) in zip(grounds,
                                                                 boxes):
                    if (left < at[0] < right and top < at[1] < bottom
                            and is_inside(line, *at)):
                        found.setdefault(s, []).append(at)
                for s, w, line in walks:
                    if any(math.dist(p, at) < w / 2 for p in line):
                        found.setdefault(s, []).append(at)
        for s, places in found.items():
            yield "%s lies on the sand of %s, from %.0f %.0f to %.0f %.0f" % (
                s, coast.name, *places[0], *places[-1])


def check_props(props, roads, buildings, ground):
    """Solid props on a road, too near a junction or in a building; boats that
    touch anything but water, cranes with a foot off their pier, and what stands
    in the way onto one."""
    clearance = Clearance(roads.values(), buildings)
    harbour = Harbour(ground, roads.values())
    for kind, x, y, degrees in props:
        fault = clearance.find_fault(kind, x, y)
        if fault:
            yield "%s at %d %d is in the way of %s" % (kind, x, y, fault)
        if kind == "crane" and not is_on_pier(x, y, degrees):
            yield "crane at %d %d is not on a pier" % (x, y)
        if (kind != "crane" and kind not in SIZES
                and is_before_pier(kind, x, y)):
            yield "%s at %d %d is in the way onto a pier" % (kind, x, y)
        if kind in SIZES:
            fault = harbour.find_fault(kind, x, y, degrees)
            if fault:
                yield "%s at %d %d touches %s" % (kind, x, y, fault)
            harbour.moor(kind, x, y, degrees)


def check_counts(counts):
    for name, count in counts.items():
        if count > MOST[name]:
            yield "%d %s: more than %d" % (count, name, MOST[name])
