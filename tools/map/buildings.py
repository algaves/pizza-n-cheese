"""The types of building, and where they stand along the streets."""
import math
import random

from curves import make_box
from ground import SIZE, Mask
from places import LANDMARKS, MOVED, REBUILT, SERVICES, get_district

# Width and depth in pixels, floors, and the names it has: its colours.
# As in DESIGN.md, "Buildings".
TYPES = {
    "pizzeria": (140, 120, 2, ("pizzeria",)),
    "house": (100, 90, 1, ("house", "house_teal", "house_ochre")),
    "bakery": (84, 60, 1, ("bakery", "bakery_cafe", "bakery_sweets",
                           "bakery_flowers", "bakery_tools")),
    "office": (120, 120, 4, ("office", "office_burgundy", "office_navy")),
    "warehouse": (130, 150, 2, ("warehouse", "warehouse_green",
                                "warehouse_burgundy")),
    "clock": (120, 110, 4, ("clock",)),
    "market": (180, 150, 2, ("market",)),
    "flats": (120, 60, 2, ("flats", "flats_green")),
    "plain": (120, 100, 3, ("plain", "plain_butter", "plain_dusk")),
    "apartments": (110, 110, 3, ("apartments", "apartments_mint",
                                 "apartments_blue")),
    "terrace": (200, 84, 2, ("terrace", "terrace_slate", "terrace_ochre")),
    "dock": (150, 90, 2, ("dock", "dock_navy")),
    "hotel": (160, 120, 4, ("hotel", "hotel_rose", "hotel_green")),
    "containers": (90, 40, 2, ("containers", "containers_red",
                               "containers_green")),
    "gelateria": (84, 60, 1, ("bakery_gelato", "bakery_ices")),
    # With pictures that face south only.
    "windmill": (56, 56, 4, ("windmill",)),
    "lighthouse": (44, 44, 4, ("lighthouse",)),
    "hangar": (200, 150, 2, ("hangar",)),
    "terminal": (300, 110, 2, ("terminal",)),
    "clubhouse": (160, 100, 2, ("clubhouse",)),
    "dancehall": (150, 110, 2, ("dancehall",)),
    "arena": (340, 280, 4, ("arena",)),
    "tower": (60, 60, 4, ("tower",)),
    "barn": (130, 90, 2, ("barn",)),
    "greenhouse": (110, 60, 1, ("greenhouse",)),
    "villa": (130, 100, 1, ("villa",)),
    "garage": (140, 110, 2, ("garage",)),
    "gas_station": (100, 70, 1, ("gas_station",)),
}

# What cars drive in on, from the wall to the road's edge: how far that is, how
# wide it is paved, and how wide nothing may stand on it. The canopy that the
# game puts up before a gas_station is 130 x 80 px, its middle 100 px south of
# the building's.
FORECOURTS = {"garage": (26, 110, 124), "gas_station": (107, 150, 200)}

# For each district, in the order they are filled: the types in turn, the gap
# between two buildings, how often a place is used, and how much of it stays
# when there must be fewer.
MIXES = {
    "Downtown": ("office apartments plain office hotel bakery office "
                 "apartments",
                 16, 1, 3),
    "Old Quarter": ("terrace bakery house flats bakery house", 12, 1, 2),
    "The Crescent": ("hotel gelateria hotel flats bakery hotel gelateria "
                     "plain", 20, 1, 3),
    "Brine Docks": ("dock containers dock warehouse containers dock",
                    22, 1, 2),
    "East Side": ("apartments terrace office bakery terrace flats", 18, 1, 2),
    "North Town": ("terrace apartments bakery flats house terrace bakery",
                   18, 1, 1.3),
    "Dough Point": ("terrace house bakery house", 24, 1, 1.5),
    "Pearl Key": ("house house hotel", 60, 1, 9),
    "Shallot Key": ("house", 70, 1, 9),
    "Caper Key": ("house", 80, 1, 9),
    "Caraway": ("house bakery house house", 40, 0.95, 2),
    "Saltine Bar": ("dock containers warehouse containers",
                    50, 0.9, 1.5),
    "Cumin Hill": ("house house house bakery house flats", 64, 0.95, 1.2),
    "Wafer Field": ("warehouse dock containers", 60, 0.6, 1.5),
    "Farms": ("dock house warehouse house", 150, 1, 3),
    "Hills": ("house", 260, 0.8, 3),
    "Olive Links": ("house", 300, 0.6, 3),
    "Crouton": ("house", 200, 1, 9),
}
# What still fits between the first ones.
FILLERS = {"Downtown": "office flats bakery", "The Crescent":
           "flats gelateria bakery"}
SETBACK = 21  # from the road's edge to the wall
PAD = 5       # free ground around a building


class Building:
    def __init__(self, kind, x, y, degrees, land):
        self.kind, self.land = kind, land
        self.x, self.y = round(x), round(y)
        self.degrees = round(degrees) % 360  # 0 faces south, 90 west
        self.name, self.weight = kind, 0
        self.district = get_district(land, x, y)

    def get_corners(self, more=0):
        width, depth = TYPES[self.kind][:2]
        return make_box(self.x, self.y, width + 2 * more, depth + 2 * more,
                        self.degrees)

    def get_forecourt(self):
        """The corners of the ground to keep free before it, or None."""
        if self.kind not in FORECOURTS:
            return None
        length, _, width = FORECOURTS[self.kind]
        return make_box(*self._get_place_before(length / 2), width, length,
                        self.degrees)

    def get_apron(self):
        """The paved part of it: a path's width and its two ends."""
        length, width, _ = FORECOURTS[self.kind]
        return width, [self._get_place_before(s) for s in (0, length)]

    def _get_place_before(self, far):
        """The point this far before the middle of the front."""
        far += TYPES[self.kind][1] / 2
        a = math.radians(self.degrees)
        return self.x - far * math.sin(a), self.y + far * math.cos(a)


def overlap(p, q):
    """Whether two rectangles touch: no side of either parts them."""
    for corners in (p, q):
        for (ax, ay), (bx, by) in zip(corners, corners[1:3]):
            u, v = bx - ax, by - ay
            one = [x * u + y * v for x, y in p]
            two = [x * u + y * v for x, y in q]
            if max(one) <= min(two) or max(two) <= min(one):
                return False
    return True


class _Planner:
    def __init__(self, ground, roads):
        self.ground, self.roads = ground, roads
        self.taken = Mask(ground.taken)
        self.random = random.Random(5).random
        self.buildings = []

    def put(self, kind, x, y, degrees, pad=PAD):
        b = Building(kind, x, y, degrees, self.ground.get_land(x, y))
        if b.land is None or not self.taken.is_free(b.get_corners()):
            return None
        self.taken.fill(b.get_corners(pad))
        self.buildings.append(b)
        return b

    def put_near(self, kind, x, y, degrees):
        for r in range(0, 420, 14):
            for t in range(0, 360, 30):
                b = self.put(kind, x + r * math.cos(math.radians(t)),
                             y + r * math.sin(math.radians(t)), degrees, 8)
                if b:
                    b.weight = math.inf
                    return
        raise ValueError("no room for %s near %d %d" % (kind, x, y))

    def find_places(self):
        """Along both sides of every road, by the district beside it."""
        out = {}
        for road in self.roads.values():
            q, half = road.curve, road.width / 2
            for side in (1, -1):
                for i in range(2, len(q) - 2):
                    dx = q[i + 2][0] - q[i - 2][0]
                    dy = q[i + 2][1] - q[i - 2][1]
                    length = math.hypot(dx, dy) or 1
                    dx, dy = dx / length, dy / length
                    x = q[i][0] - dy * side * (half + 60)
                    y = q[i][1] + dx * side * (half + 60)
                    if max(abs(x), abs(y)) >= SIZE:
                        continue
                    land = self.ground.get_land(x, y)
                    if land:
                        out.setdefault(get_district(land, x, y), []).append(
                            ((road.name, side), q[i], (dx, dy), half))
        return out

    def fill_row(self, places, kinds, gap, chance):
        """The next type of the mix, or one after it that fits."""
        turn = int(self.random() * len(kinds))
        row = at = None
        skip = 0
        more = 0 if gap < 30 else 7 if gap < 100 else 30
        for here, place, (dx, dy), half in places:
            if here != row:
                row, at = here, None
            if at and math.dist(place, at) < skip:
                continue
            if gap > 30 and self.random() > chance:
                at, skip = place, gap
                continue
            nx, ny = -dy * here[1], dx * here[1]  # away from the road
            degrees = math.degrees(math.atan2(nx, -ny))
            for t in range(3 if gap < 100 else 1):
                kind = kinds[(turn + t) % len(kinds)]
                width, depth = TYPES[kind][:2]
                off = half + SETBACK + more + depth / 2
                if self.put(kind, place[0] + dx * width / 2 + nx * off,
                            place[1] + dy * width / 2 + ny * off, degrees):
                    turn += t + 1
                    at, skip = place, width + gap
                    break


def _choose_variants(buildings):
    """Each type's variants in turn, but never as the nearest of its type."""
    done = {}
    for b in buildings:
        variants = TYPES[b.kind][3]
        before = done.setdefault(b.kind, [])
        near = sorted(before, key=lambda o: math.dist((o.x, o.y), (b.x, b.y)))
        shun = {o.name for o in near[:min(2, len(variants) - 1)]}
        for i in range(len(variants)):
            b.name = variants[(len(before) + i) % len(variants)]
            if b.name not in shun:
                break
        before.append(b)


def _weigh(buildings):
    """Spreads the ones to leave out evenly over each district."""
    count = {}
    for b in buildings:
        if b.weight == 0:
            count[b.district] = count.get(b.district, 0) + 1
            b.weight = (count[b.district] * 0.618034 % 1) * MIXES[b.district][3]


def change_type(b, kind):
    """The front stays at the street."""
    back = (TYPES[b.kind][1] - TYPES[kind][1]) / 2
    a = math.radians(b.degrees)
    b.x = round(b.x - back * math.sin(a))
    b.y = round(b.y + back * math.cos(a))
    b.kind = b.name = kind


def _rebuild(planner):
    """The places that are chosen by hand."""
    def take(x, y):
        for b in planner.buildings:
            if math.dist((b.x, b.y), (x, y)) < 3:
                b.weight = math.inf
                return b
        raise ValueError("no building at %d %d" % (x, y))

    for kind, x, y in REBUILT:
        b = take(x, y)
        change_type(b, kind)
        planner.taken.fill(b.get_corners(PAD))
    for kind, place, (x, y), degrees in MOVED:
        b = take(*place)
        b.kind = b.name = kind
        b.x, b.y, b.degrees = x, y, degrees
        if not planner.taken.is_free(b.get_corners()):
            raise ValueError("no room for %s at %d %d" % (kind, x, y))
        planner.taken.fill(b.get_corners(PAD))


def _serve(planner):
    """Garages and gas stations, and nothing before them. Last, so that the
    other buildings stay as they were."""
    for kind, x, y, degrees in SERVICES:
        b = Building(kind, x, y, degrees, planner.ground.get_land(x, y))
        b.weight = math.inf
        if not planner.ground.taken.is_free(b.get_corners()):
            raise ValueError("no room for %s at %d %d" % (kind, x, y))
        for o in list(planner.buildings):
            if (overlap(o.get_corners(PAD), b.get_corners())
                    or overlap(o.get_corners(), b.get_forecourt())):
                if o.weight == math.inf:
                    raise ValueError("%s at %d %d is in the way of %s" % (
                        o.name, o.x, o.y, kind))
                planner.buildings.remove(o)
        planner.taken.fill(b.get_corners(PAD))
        planner.taken.fill(b.get_forecourt())
        planner.buildings.append(b)


def place_buildings(ground, roads):
    """Landmarks first, then rows, the densest districts first."""
    planner = _Planner(ground, roads)
    for kind, x, y, degrees in LANDMARKS:
        planner.put_near(kind, x, y, degrees)
    places = planner.find_places()
    for district, (kinds, gap, chance, _) in MIXES.items():
        planner.fill_row(places.get(district, []), kinds.split(), gap, chance)
    for district, kinds in FILLERS.items():
        planner.fill_row(places[district], kinds.split(), 5, 1)
    _rebuild(planner)
    _choose_variants(planner.buildings)
    _weigh(planner.buildings)
    _serve(planner)
    return planner.buildings, planner.taken


def thin(buildings, most):
    """The most important ones, in their old order."""
    kept = sorted(buildings, key=lambda b: -b.weight)[:most]
    return [b for b in buildings if b in kept]
