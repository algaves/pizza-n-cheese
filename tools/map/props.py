"""Trees, lamps and the things that lie on beaches and piers, by rule."""
import math

from afloat import FEET, ROOM, SIZES, Harbour, get_entrances
from clearance import SOLID, Clearance, get_distance_to_box
from curves import get_box, is_inside, trace
from ground import SIZE
from places import AREAS, PATHS, PIERS, get_district
from sea_routes import BESIDE, get_ways

# Those there are pictures of; the others await art.
DRAWN = ("basil", "fir", "palm", "lamp", "lamp_double", "boat", "ship",
         "crane")

WOODS = {  # pixels between trees, how many of the places, and which trees
    "Hills": (88, 0.6, ("fir", "fir", "basil")),
    "Farms": (170, 0.6, ("basil",)),
    "Cumin Hill": (105, 0.6, ("basil", "basil", "fir")),
    "Olive Links": (100, 0.55, ("fir", "basil")),
    "Caraway": (105, 0.5, ("fir", "basil")),
    "Crouton": (105, 0.5, ("fir", "basil")),
    "Sage Rock": (105, 0.5, ("fir",)),
    "Shallot Key": (80, 0.6, ("palm",)),
    "Pearl Key": (80, 0.6, ("palm",)),
    "Caper Key": (80, 0.6, ("palm",)),
    "North Town": (90, 0.4, ("basil",)),
    "Old Quarter": (90, 0.4, ("basil",)),
    "Dough Point": (90, 0.4, ("basil",)),
    "East Side": (90, 0.4, ("basil",)),
}
AVENUES = {  # trees along both kerbs, and from which y down
    "Crust East": ("palm", 75, -800),
    "Provolone Avenue": ("basil", 95, -SIZE),
    "Calzone Avenue": ("basil", 95, -SIZE),
    "Saffron Street": ("basil", 95, -SIZE),
}
UNLIT = ("Hills", "Farms", "Olive Links", "Crouton", "Pepper Rock")
LAMPS = 270    # pixels between lamps on one side of a road
KERB = 5       # from the road's edge to a lamp's foot
ENTRANCE = 5   # from the way onto a pier to a tree's pot or a parasol
APART = 34     # between the feet of two props
JUNCTION = 70  # what stands at a kerb keeps this far from the crossing road

ENTRANCES = get_entrances()

# No tree this near a pizzeria: it would hide the door where pizzas are taken.
TREES = ("basil", "fir", "palm")
DOOR_ROOM = 60

def _hash(*numbers):
    """0 to 1, from the place alone: adding a rule moves nothing else."""
    h = 2166136261
    for n in numbers:
        h = ((h ^ (int(n) & 0xffffffff)) * 16777619) & 0xffffffff
        h ^= h >> 15
    return (h * 2246822519 & 0xffffffff) / 2 ** 32


def is_before_pier(kind, x, y):
    """Whether it is in the way of who drives onto a pier."""
    room = SOLID.get(kind, 0) + ENTRANCE
    return any(get_distance_to_box((x, y), e) < room for e in ENTRANCES)


class _Planter:
    def __init__(self, ground, taken, lands, ramps, clearance):
        self.ground, self.taken, self.lands = ground, taken, lands
        self.clearance, self.ramps = clearance, ramps
        self.props = []
        self.cells = {}

    def add(self, kind, x, y, degrees=0, apart=APART, afloat=False):
        """Whether there was room for it."""
        if not afloat and self.ground.get_land(x, y) not in self.lands:
            return False
        if self.clearance.find_fault(kind, round(x), round(y)):
            return False
        if any(get_distance_to_box((x, y), r) < 6 for r in self.ramps):
            return False
        if not afloat and is_before_pier(kind, x, y):
            return False
        if kind in TREES and any(get_distance_to_box((x, y), p) < DOOR_ROOM
                                 for p in self.pizzerias):
            return False
        place = round(x), round(y), round(degrees) % 360
        if kind in SIZES and self.harbour.find_fault(kind, *place):
            return False
        if self.is_crowded(x, y, apart):
            return False
        self.cells.setdefault((int(x // 40), int(y // 40)), []).append((x, y))
        self.props.append((kind, *place))
        if kind in SIZES:
            self.harbour.moor(kind, *place)
        return True

    def is_crowded(self, x, y, apart):
        cx, cy = int(x // 40), int(y // 40)
        return any(math.dist(p, (x, y)) < apart
                   for dx in (-1, 0, 1) for dy in (-1, 0, 1)
                   for p in self.cells.get((cx + dx, cy + dy), ()))

    def is_near_crossing(self, road, x, y, room):
        for c in self.ground.crossings:
            if road in c["roads"]:
                a, b = c["roads"]
                other = b if a is road else a
                if math.dist(c["place"], (x, y)) < other.width / 2 + room:
                    return True
        return False


def _walk(curve, spacing):
    """Places along a curve, with the unit vector forward."""
    left = spacing / 2
    for a, b in zip(curve, curve[1:]):
        length = math.dist(a, b)
        left -= length
        if left <= 0 and length > 0:
            left += spacing
            yield b, (b[0] - a[0]) / length, (b[1] - a[1]) / length


def _light(planter, road):
    """Lamps at the kerbs, turned as the lane beside them; on a boulevard
    double ones between the palms of the median."""
    ground = planter.ground
    median = "boulevard" in road.words
    for n, ((x, y), dx, dy) in enumerate(_walk(road.curve, LAMPS / 2)):
        degrees = math.degrees(math.atan2(dy, dx))
        if median and not planter.is_near_crossing(road, x, y, 45):
            planter.add("lamp_double", x, y, degrees)
        if planter.is_near_crossing(road, x, y, JUNCTION):
            continue
        side = 1 if n % 2 else -1  # right of the way forward, then left
        off = (road.width / 2 + KERB) * side
        u, v = x - dy * off, y + dx * off
        land = ground.get_land(u, v)
        if (land and get_district(land, u, v) not in UNLIT
                and all(math.dist((u, v), q) >= r.width / 2 + KERB - 1
                        for r in planter.roads for q in r.near(u, v))):
            turned = side < 0 and "oneway" not in road.words
            planter.add("lamp", u, v, degrees + (180 if turned else 0))


def _line(planter, road):
    if "boulevard" in road.words:
        for (x, y), dx, dy in _walk(road.curve, 70):
            if not planter.is_near_crossing(road, x, y, 45):
                planter.add("palm", x, y)
    if road.name in AVENUES:
        kind, spacing, top = AVENUES[road.name]
        off = road.width / 2 + 10
        for (x, y), dx, dy in _walk(road.curve, spacing):
            for s in (off, -off):
                u, v = x - dy * s, y + dx * s
                if (v > top and planter.ground.get_land(u, v) == "Old Crust"
                        and not planter.is_near_crossing(road, u, v, JUNCTION)
                        and all(math.dist((u, v), q) >= r.width / 2 + 9
                                for r in planter.roads for q in r.near(u, v))):
                    planter.add(kind, u, v)


def _plant(planter):
    """Woods and gardens, wherever nothing else is."""
    for district, (spacing, chance, kinds) in WOODS.items():
        steps = int(SIZE / spacing)
        for row in range(-steps, steps):
            for col in range(-steps, steps):
                x = (col + _hash(col, row, 1)) * spacing
                y = (row + _hash(col, row, 2)) * spacing
                land = planter.ground.get_land(x, y)
                if (land and get_district(land, x, y) == district
                        and not planter.taken.get(x, y)
                        and _hash(col, row, 3) < chance):
                    n = int(_hash(col, row, 4) * len(kinds))
                    planter.add(kinds[n], x, y)
    water = [trace(p, True) for s, p in AREAS if s == "water"]
    walks = [p for s, w, q in PATHS if s == "gravel" for p in trace(q, False)]
    for surface, points in AREAS:  # parks
        if surface != "grass stone":
            continue
        park = trace(points, True)
        left, top, right, bottom = get_box(park)
        for i in range(int((right - left) * (bottom - top) / 2600)):
            x = left + _hash(i, left, 5) * (right - left)
            y = top + _hash(i, top, 6) * (bottom - top)
            if (all(is_inside(park, x + u, y + v)
                    for u, v in ((24, 0), (-24, 0), (0, 24), (0, -24)))
                    and not any(is_inside(w, x + u, y) for w in water
                                for u in (-14, 0, 14))
                    and all(math.dist((x, y), p) > 24 for p in walks)):
                planter.add("basil", x, y, apart=44)
    for i in range(26):  # around Dough Square, open where the boulder rolls
        t = 2 * math.pi * i / 26
        x = -13 + 285 * math.cos(t)
        y = 40 + (262 if math.sin(t) > 0 else 200) * math.sin(t)
        if not 140 < y < 260 and not planter.taken_by_wall(x, y):
            planter.add("basil", x, y)


def _furnish_beaches(planter):
    for coast in planter.ground.coasts.values():
        q = coast.curve
        for i in range(6, len(q) - 6, 6):
            depth = coast.beach[i]
            if depth < 30:
                continue
            a, b = q[i - 3], q[i + 3]
            length = math.dist(a, b)
            nx, ny = -(b[1] - a[1]) / length, (b[0] - a[0]) / length
            for row in range(max(1, int((depth - 30) / 38))):
                for side in (1, -1):  # one of them is the land
                    off = (44 + row * 38 + (_hash(i, row, 7) - 0.5) * 18)
                    x = q[i][0] + nx * side * off
                    y = q[i][1] + ny * side * off + (
                        _hash(i, row, 8) - 0.5) * 18
                    if (planter.ground.get_land(x, y) == coast.name
                            and _hash(i, row, 9) < 0.7
                            and all(math.dist((x, y), p) > r.width / 2 + 14
                                    for r in planter.roads
                                    for p in r.near(x, y))):
                        planter.add("parasol", x, y, apart=24)


def _furnish_piers(planter):
    get_land = planter.ground.get_land
    for _, width, (a, b) in PIERS:
        if not any(get_land(*p) in planter.lands
                   for p in trace([a, b], False)):
            continue
        length = math.dist(a, b)
        dx, dy = (b[0] - a[0]) / length, (b[1] - a[1]) / length
        degrees = math.degrees(math.atan2(dy, dx))
        cargo = width > 100
        small = width < 70
        step = 44 if small else 210 if cargo else 120
        off = width / 2 + (SIZES["boat"][0] / 2 + ROOM + 1 if small else 36)
        last = length - (0 if small else FEET[0])
        for i in range(int(length // step)):
            for side in (off, -off):
                s = (i + 0.6) * step
                x = a[0] + dx * s - dy * side
                y = a[1] + dy * s + dx * side
                reach = (0,) if small else (-110, -50, 0, 50, 110)
                if any(get_land(x + dx * u, y + dy * u) for u in reach):
                    continue
                for more in range(0, step, 4):  # there, or farther out
                    if s + more > last or planter.add(
                            "boat" if small else "ship",
                            x + dx * more, y + dy * more,
                            degrees + (90 if small else 0),
                            20 if small else 60, True):
                        break
        if cargo:
            for s in (0.3, 0.72):
                planter.add("crane", a[0] + dx * length * s,
                            a[1] + dy * length * s, degrees, 20, True)
    for i in range(40):  # at anchor in Crescent Bay
        x, y = 1333 + (_hash(i, 10) - 0.5) * 1800, 1600 + _hash(i, 11) * 300
        if (not any(get_land(x + u, y + v)
                    for u in (-70, 0, 70) for v in (-70, 0, 70))
                and all(math.dist((x, y), p) > 120 for r in planter.roads
                        for p in r.near(x, y, 160))
                and not planter.is_crowded(x, y, 110)):
            for k in range(40):  # there, or beside it
                u = x + 4 * k * math.cos(2.4 * k)
                v = y + 4 * k * math.sin(2.4 * k)
                if planter.add("boat", u, v, _hash(i, 12) * 360, 110, True):
                    break


class _Finder:
    """A road's samples near a point, without looking at all of them."""

    def __init__(self, road):
        self.width = road.width
        self.cells = {}
        for p in road.curve:
            self.cells.setdefault((int(p[0] // 80), int(p[1] // 80)),
                                  []).append(p)

    def near(self, x, y, reach=None):
        reach = reach or self.width / 2 + 20
        n = int(reach // 80) + 1
        cx, cy = int(x // 80), int(y // 80)
        for u in range(cx - n, cx + n + 1):
            for v in range(cy - n, cy + n + 1):
                yield from self.cells.get((u, v), ())


def place_props(ground, roads, buildings, taken, lands, ramps):
    """Returns kind, x, y and degrees of each on these lands."""
    planter = _Planter(ground, taken, lands, [r.get_box() for r in ramps],
                       Clearance(roads.values(), buildings))
    planter.harbour = Harbour(ground, roads.values())
    planter.pizzerias = [b.get_corners() for b in buildings
                         if b.kind == "pizzeria"]
    for way in get_ways():
        planter.harbour.keep_clear(way, BESIDE)
    planter.roads = [_Finder(r) for r in roads.values()]
    planter.taken_by_wall = lambda x, y: any(
        math.dist((x, y), p) < r.width / 2 + 12
        for r in planter.roads for p in r.near(x, y))
    for road in roads.values():
        _light(planter, road)
    for road in roads.values():
        _line(planter, road)
    _plant(planter)
    _furnish_beaches(planter)
    _furnish_piers(planter)
    return planter.props
