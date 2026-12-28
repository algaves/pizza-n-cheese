"""
The ways of the boats that sail by themselves: closed curves over open water, by
hand. World pixels, y down. They pass under the clear spans (SPANS in places.py);
the other bridges have supports, and no boat gets past one.
"""
import math

from afloat import SIZES, WANDER, get_outline
from clearance import get_distance_to_box
from curves import make_box, trace
from ground import find_spans
from places import PIERS

# From the way to whatever is not water: half a boat, what it moves aside for
# another (src/game/boat_sense.c) and some more. And the tightest bend.
ROOM = {"boat_cutter": (110, 80), "boat_trawler": (110, 80),
        "boat_patrol": (72, 50)}
USUAL = 62, 30
APART = 180    # between two ways
BESIDE = 48    # from a way to a boat that lies still
RAIL = 6
STEP = 24      # between the places looked at
EDGE = 4480

# Boat, how many, points
ROUTES = [
    # West channel, around Sage Rock and under Calzone Avenue
    ("boat_patrol", 1, [(-2560, -2620), (-2471, -2655), (-2364, -2688),
        (-2254, -2677), (-2158, -2620), (-2100, -2527), (-2110, -2416),
        (-2136, -2307), (-2172, -2201), (-2221, -2101), (-2289, -2012),
        (-2347, -1916), (-2388, -1812), (-2419, -1704), (-2435, -1594),
        (-2440, -1498), (-2437, -1386), (-2426, -1274), (-2419, -1163),
        (-2417, -1051), (-2415, -939), (-2402, -820), (-2375, -700),
        (-2335, -570), (-2300, -430), (-2285, -290), (-2285, -140),
        (-2292, 0), (-2293, 118), (-2312, 163), (-2356, 182), (-2400, 163),
        (-2419, 118), (-2419, 0), (-2425, -140), (-2450, -290), (-2490, -430),
        (-2540, -570), (-2590, -700), (-2617, -802), (-2624, -914),
        (-2614, -1025),
        (-2591, -1135), (-2576, -1246), (-2573, -1342), (-2570, -1454),
        (-2562, -1565), (-2559, -1677), (-2570, -1789), (-2593, -1898),
        (-2634, -2002), (-2692, -2098), (-2742, -2198), (-2783, -2302),
        (-2787, -2414), (-2754, -2520), (-2667, -2586)]),
    # North bay, Olive Links to Saltine Bar
    ("boat_fishing", 2, [(-815, -2919), (-787, -3024), (-718, -3112),
        (-632, -3183), (-530, -3228), (-419, -3240), (-309, -3223),
        (-220, -3157), (-130, -3091), (-23, -3062), (89, -3049), (200, -3059),
        (295, -3010), (331, -2906), (297, -2801), (203, -2747), (93, -2725),
        (-7, -2674), (-111, -2634), (-221, -2620), (-323, -2664),
        (-417, -2725), (-505, -2795), (-603, -2846), (-713, -2870)]),
    # North east bay
    ("boat_speed", 2, [(1253, -2996), (1314, -3068), (1415, -3117),
        (1523, -3145), (1634, -3149), (1746, -3150), (1858, -3145),
        (1970, -3154), (2077, -3186), (2182, -3224), (2288, -3261),
        (2395, -3292), (2493, -3248), (2520, -3144), (2480, -3040),
        (2411, -2952), (2337, -2891), (2235, -2845), (2138, -2790),
        (2062, -2708), (2000, -2615), (1955, -2512), (1871, -2441),
        (1763, -2423), (1665, -2475), (1606, -2568), (1565, -2672),
        (1485, -2750), (1399, -2821), (1317, -2897)]),
    # South west channel
    ("boat_launch", 2, [(-1980, 1350), (-1900, 1300), (-1790, 1293),
        (-1709, 1368), (-1666, 1470), (-1662, 1582), (-1658, 1694),
        (-1654, 1806), (-1627, 1914), (-1573, 2012), (-1502, 2099),
        (-1417, 2172), (-1324, 2234), (-1222, 2278), (-1122, 2328),
        (-1058, 2415), (-1104, 2482), (-1212, 2512), (-1323, 2511),
        (-1433, 2486), (-1534, 2439), (-1626, 2375), (-1705, 2296),
        (-1768, 2204), (-1807, 2099), (-1828, 1989), (-1837, 1878),
        (-1846, 1766), (-1894, 1666), (-1952, 1570), (-1984, 1463)]),
    # South bay
    ("boat_speed", 2, [(809, 2723), (860, 2648), (959, 2597), (1070, 2586),
        (1182, 2590), (1294, 2591), (1406, 2592), (1502, 2594), (1613, 2605),
        (1720, 2640), (1795, 2700), (1810, 2770), (1775, 2830), (1721, 2892), (1669, 2975), (1592, 3055), (1496, 3112), (1389, 3145),
        (1293, 3149), (1186, 3120), (1097, 3054), (1044, 2955), (969, 2874),
        (881, 2804)]),
    # Crescent Bay, around Caper Key and under both of its bridges
    ("boat_launch", 1, [(1028, 1608), (1062, 1529), (1173, 1520), (1285, 1518),
        (1396, 1520), (1492, 1528), (1601, 1552), (1702, 1601), (1804, 1646),
        (1892, 1686), (1993, 1734), (2091, 1788), (2182, 1853), (2262, 1925),
        (2318, 2005), (2345, 2095), (2350, 2190), (2335, 2290), (2285, 2390),
        (2200, 2475), (2090, 2525), (1970, 2532), (1845, 2494), (1750, 2408),
        (1702, 2290), (1700, 2150), (1712, 2030), (1712, 1920), (1690, 1820),
        (1625, 1735), (1537, 1671), (1446, 1639), (1335, 1628), (1224, 1639),
        (1114, 1661)]),
    # North of Saltine Bar
    ("boat_trawler", 1, [(-438, -4140), (-311, -4088), (-109, -4128),
        (77, -4176), (279, -4226), (484, -4261), (675, -4284), (883, -4289),
        (1090, -4272), (1280, -4244), (1482, -4196), (1666, -4142),
        (1869, -4096), (2074, -4060), (2264, -4072), (2436, -4171),
        (2421, -4354), (2251, -4423), (2044, -4438), (1852, -4432),
        (1644, -4431), (1436, -4438), (1244, -4444), (1036, -4447),
        (828, -4446), (636, -4444), (428, -4439), (236, -4432), (28, -4428),
        (-179, -4422), (-365, -4378), (-469, -4261)]),
    # East of Old Crust
    ("boat_cutter", 1, [(4204, 418), (4115, 491), (4037, 655), (3905, 793),
        (3757, 939), (3658, 1104), (3627, 1288), (3725, 1453), (3802, 1645),
        (3859, 1829), (3906, 2015), (4017, 2167), (4201, 2237), (4350, 2133),
        (4425, 1959), (4430, 1767), (4432, 1559), (4431, 1367), (4430, 1175),
        (4431, 983), (4431, 775), (4431, 585), (4385, 463), (4304, 414)]),
    # Between Crouton and Pepper Rock
    ("boat_fishing", 1, [(3560, -2400), (3621, -2472), (3718, -2527),
        (3827, -2549), (3937, -2569), (4030, -2592), (4139, -2618),
        (4248, -2645), (4358, -2646), (4405, -2576), (4339, -2513),
        (4230, -2486), (4118, -2485), (4023, -2478), (3931, -2416),
        (3867, -2325), (3844, -2216), (3787, -2159), (3686, -2201),
        (3620, -2291)]),
    # North west corner
    ("boat_trawler", 1, [(-4350, -4294), (-4165, -4334), (-3973, -4331),
        (-3781, -4327), (-3573, -4332), (-3383, -4361), (-3194, -4394),
        (-3001, -4414), (-2916, -4372), (-2880, -4306), (-2888, -4221),
        (-2983, -4128), (-3145, -4026), (-3326, -3967), (-3534, -3963),
        (-3720, -3916), (-3882, -3818), (-3987, -3638), (-4129, -3516),
        (-4303, -3540), (-4406, -3718), (-4428, -3908), (-4415, -4099)]),
]


def get_ways():
    return [trace(points, True) for _, _, points in ROUTES]


def _get_dry(ground, roads, ramps, props):
    """Outlines and edges of what is not open water: place, reach, name."""
    for coast in ground.coasts.values():
        for p, beach in zip(coast.curve, coast.beach):
            yield p, WANDER if beach > 0 else 0, coast.name
    spans = {p for _, run in find_spans(roads, ground) for p in run}
    for road in roads:
        for p in road.curve:
            if p not in spans and ground.get_land(*p) is None:
                yield p, road.width / 2 + RAIL, road.name
    boxes = [(r.get_box(), str(r)) for r in ramps]
    for _, width, (a, b) in PIERS:
        boxes.append((make_box((a[0] + b[0]) / 2, (a[1] + b[1]) / 2,
                               math.dist(a, b), width,
                               math.degrees(math.atan2(b[1] - a[1],
                                                       b[0] - a[0]))),
                      "a pier"))
    for kind, x, y, degrees in props:
        if kind == "ship":
            boxes.append((get_outline(kind, x, y, degrees), "a ship"))
    for box, name in boxes:
        for a, b in zip(box, box[1:] + box[:1]):
            n = max(1, int(math.dist(a, b) // 12))
            for i in range(n):
                yield ((a[0] + (b[0] - a[0]) * i / n,
                        a[1] + (b[1] - a[1]) * i / n), 0, name)


def _get_radius(way, i, reach):
    """Of the bend about a place of a closed way, from two others."""
    q = way[:-1]
    a, b, c = q[i - reach], q[i], q[(i + reach) % len(q)]
    area = abs((b[0] - a[0]) * (c[1] - a[1])
               - (b[1] - a[1]) * (c[0] - a[0])) / 2
    return (math.dist(a, b) * math.dist(b, c) * math.dist(a, c) / 4 / area
            if area > 1 else math.inf)


def check_routes(ground, roads, ramps, props):
    """Where a boat would run aground, turn too sharply or meet others."""
    cells = {}
    for p, reach, name in _get_dry(ground, roads, ramps, props):
        cells.setdefault((p[0] // 200, p[1] // 200), []).append(
            (p, reach, name))
    ways = get_ways()
    for (boat, _, _), way in zip(ROUTES, ways):
        room, bend = ROOM.get(boat, USUAL)
        for i in range(0, len(way) - 1, STEP // 8):
            x, y = way[i]
            near = [name for u in (-1, 0, 1) for v in (-1, 0, 1)
                    for p, reach, name in cells.get(
                        (x // 200 + u, y // 200 + v), ())
                    if math.dist(p, (x, y)) < room + reach]
            if near or ground.get_land(x, y):
                yield "the %s passes too near %s at %.0f %.0f" % (
                    boat, near[0] if near else "the land", x, y)
            if max(abs(x), abs(y)) > EDGE:
                yield "the %s leaves the map at %.0f %.0f" % (boat, x, y)
            if _get_radius(way, i, max(2, int(bend * 0.4 / 8))) < bend:
                yield "the %s turns too sharply at %.0f %.0f" % (boat, x, y)
    for i, a in enumerate(ways):
        for b in ways[:i]:
            if any(math.dist(p, q) < APART for p in a[::4] for q in b[::4]):
                yield "the ways of the %s and the %s are too near" % (
                    ROUTES[i][0], ROUTES[ways.index(b)][0])
    for kind, x, y, degrees in props:
        if kind in SIZES:
            box = get_outline(kind, x, y, degrees)
            if any(get_distance_to_box(p, box) < BESIDE - 8
                   for way in ways for p in way
                   if math.dist(p, (x, y)) < 200):
                yield "%s at %d %d is in the way of a boat" % (kind, x, y)
