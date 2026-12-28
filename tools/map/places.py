"""
What lies on the land besides streets and rows of buildings, by hand: grounds,
piers, landmarks, parked vehicles, and which lands each stage has.
World pixels, y down; degrees clockwise on screen.
"""
import math

# Each stage has the lands of those before it as well. A road is in a stage
# if all the lands it touches are.
STAGES = [
    ("old_crust", ["Old Crust"]),
    ("keys", ["Shallot Key", "Pearl Key", "Caper Key", "Pepper Rock",
              "Sage Rock"]),
    ("wafer_field", ["Wafer Field"]),
    ("basil_heights", ["Basil Heights", "Olive Links"]),
    ("north", ["Saltine Bar", "Crouton", "Caraway"]),
]

# Roads that go on to another land but are needed before it: until then they
# end where they cross this one, keeping the side nearer to the start.
CUTS = {"Calzone Avenue": "Crust West", "Caraway Road": "Crust East"}


def _strip(x, y, length, width, surface, degrees):
    """A straight path about its middle."""
    dx = math.cos(math.radians(degrees)) * length / 2
    dy = math.sin(math.radians(degrees)) * length / 2
    return (surface, width, [(x - dx, y - dy), (x + dx, y + dy)])


def _ellipse(x, y, a, b, points=8):
    return [(x + a * math.cos(2 * math.pi * i / points),
             y + b * math.sin(2 * math.pi * i / points))
            for i in range(points)]


# Closed curves on the land: surface, points. The last one covers.
AREAS = [
    # The suburb's lawns; what is over the sea does not show, but on a beach it
    # would hide the sand: it stays behind the bay's.
    ("grass", [(-4400, 2050), (-3500, 1900), (-2900, 2060), (-2300, 1960),
               (-1800, 2220), (-1250, 2580), (-860, 2580), (-710, 2790),
               (-540, 2885), (-240, 2965), (30, 2850), (140, 2690),
               (440, 2690), (900, 2920), (1200, 3400), (1200, 4200),
               (-4400, 4200)]),
    ("asphalt", [(-300, -173), (0, -193), (273, -173), (300, 80), (287, 320),
                 (0, 349), (-320, 320), (-349, 27)]),  # Dough Square
    ("asphalt", [(-747, 513), (-587, 496), (-533, 587), (-573, 693),
                 (-733, 707)]),  # Basilico Square
    # Parks
    ("grass stone", [(-1693, -1773), (-1547, -1893), (-1333, -1747),
                     (-1107, -1493), (-1200, -1347), (-1413, -1387),
                     (-1600, -1480), (-1773, -1573)]),
    ("grass stone", [(-1200, -787), (-1040, -827), (-1013, -627),
                     (-1053, -560), (-1240, -573)]),
    ("grass stone", [(1873, -847), (1973, -867), (1993, -713), (1900, -693)]),
    ("grass stone", [(80, 653), (227, 667), (240, 933), (120, 920),
                     (27, 747)]),
    # Olive Links
    ("fairway", [(-3360, -3520), (-3227, -3600), (-3107, -3547),
                 (-3160, -3427), (-3253, -3307), (-3373, -3347)]),
    ("fairway", [(-2560, -3267), (-2453, -3320), (-2200, -3293),
                 (-2147, -3200), (-2320, -3160), (-2520, -3147)]),
    ("fairway", [(-1680, -3427), (-1507, -3467), (-1347, -3387),
                 (-1293, -3240), (-1413, -3187), (-1520, -3293),
                 (-1680, -3320)]),
    ("fairway", [(-1093, -3773), (-933, -3680), (-800, -3520), (-853, -3453),
                 (-987, -3533), (-1120, -3653)]),
    ("fairway", [(-2107, -3680), (-1933, -3733), (-1800, -3693),
                 (-1840, -3600), (-2000, -3587)]),
    ("fairway", [(-2787, -3587), (-2640, -3680), (-2467, -3680),
                 (-2440, -3587), (-2613, -3533)]),
] + [
    ("green", _ellipse(x, y, r, r)) for x, y, r in (
        (-3267, -3373, 46), (-2213, -3240, 44), (-1387, -3240, 46),
        (-867, -3493, 44), (-1853, -3667, 38), (-2493, -3627, 38))
] + [
    ("bunker", _ellipse(x, y, a, b)) for x, y, a, b in (
        (-3187, -3333, 44, 26), (-2293, -3200, 40, 24), (-1480, -3227, 46, 26),
        (-920, -3560, 42, 24), (-1920, -3640, 34, 20), (-2560, -3600, 36, 20),
        (-1333, -3320, 34, 20))
] + [
    ("water", points) for points in (
        # Lake Broth, then ponds: golf, golf, golf, farms, Basil Green
        [(-3107, 2293), (-2920, 2253), (-2733, 2360), (-2680, 2533),
         (-2747, 2707), (-2867, 2747), (-2947, 2867), (-3133, 2827),
         (-3240, 2653), (-3160, 2533), (-3227, 2413)],
        [(-2080, -3307), (-1973, -3373), (-1840, -3320), (-1827, -3213),
         (-1933, -3160), (-2053, -3200)],
        [(-2840, -3240), (-2747, -3307), (-2627, -3253), (-2653, -3160),
         (-2787, -3133)],
        [(-1453, -3800), (-1373, -3867), (-1267, -3813), (-1280, -3720),
         (-1400, -3707)],
        [(-3587, 600), (-3507, 560), (-3427, 613), (-3453, 693),
         (-3547, 693)],
        [(-1507, -1747), (-1440, -1787), (-1373, -1733), (-1400, -1667),
         (-1480, -1673)])
]


def _fields():
    """Strips side by side, each block of them at its own angle."""
    crops = ("wheat", "crop", "dirt", "crop")
    for x, y, degrees, count in (
            (-3107, 1040, 8, 6), (-3600, 1147, -9, 5), (-3107, 440, -20, 5),
            (-3573, 747, -6, 3), (-3107, 1573, 16, 4), (-3533, 27, -24, 3),
            (-3040, -160, -12, 3)):
        c = math.cos(math.radians(degrees))
        s = math.sin(math.radians(degrees))
        for i in range(count):
            off = (i - count / 2 + 0.5) * 62
            yield _strip(x + off * c, y + off * s, 190, 54,
                         crops[(i * 7 + count) % 4], degrees + 90)


# Piers, all of wood, reach out from the land; boats lie along them.
PIERS = [_strip(*p) for p in (
    (3808, -1781, 500, 120, "planks", 8), (3762, -1384, 430, 120, "planks", -6),
    (3722, -1036, 480, 110, "planks", -12), (1959, -2142, 345, 80, "planks", 14),
    (1868, -1842, 176, 80, "planks", 4), (1447, -1910, 210, 26, "planks", 10),
    (1405, -2066, 200, 26, "planks", -4), (1418, -2210, 200, 26, "planks", -12),
    (789, 1587, 560, 46, "planks", 84),  # Breadstick Pier
    (3408, -2875, 400, 34, "planks", 96), (3619, -2965, 340, 34, "planks", 76),
    (931, -3120, 245, 60, "planks", 86), (564, -3200, 245, 60, "planks", 98),
    (-335, 2190, 370, 34, "planks", 97), (4133, -3286, 310, 30, "planks", 18))]

# The promenade behind the Crescent's wall: nothing is painted there, but no
# building stands on it. Width, points.
PROMENADE = (24, [
    (2754, 1962), (2689, 1839), (2556, 1672), (2423, 1564), (2279, 1470),
    (2131, 1392), (1983, 1329), (1828, 1276), (1669, 1235), (1508, 1206),
    (1342, 1188), (1175, 1182), (1009, 1188), (838, 1208), (670, 1242),
    (508, 1290), (349, 1355), (196, 1436), (56, 1530)])

# The bridges that are clear spans, which boats pass under: street, from, to, as
# build_level.py's report names them. With these the open sea, the bays and the
# channels are one water, but for the cove by Shallot Key. The rest stand on
# supports.
SPANS = {
    ("Saltine Causeway", "Olive Links", "Saltine Bar"),
    ("Ferry Road", "Old Crust", "Saltine Bar"),
    ("Rosemary Road", "Old Crust", "Olive Links"),
    ("Calzone Avenue", "Basil Heights", "Old Crust"),
    ("Barley Road", "Old Crust", "Basil Heights"),
    ("Shallot Way", "Pearl Key", "Caper Key"),
    ("Shallot Way", "Caper Key", "Old Crust"),
    ("Cape Road", "Old Crust", "Wafer Field"),
}

# Junctions that split the green of the first street: the second one ends on it,
# and enough turn left into it to keep who comes against them for whole greens.
# Chosen by simulating them; not where lanes are short all round.
SPLITS = [
    ("Crust East", "Cardamom Street"),
    ("Crust North", "Baker Street"),
]

# Strips along a curve that are no streets: surface, width, points.
PATHS = [
    ("gravel", 18, [(-1690, -1660), (-1560, -1640), (-1440, -1610),
                    (-1330, -1560), (-1190, -1430)]),  # across Basil Green
    ("dirt", 20, [(-3180, -3440), (-2960, -3390), (-2700, -3400),
                  (-2400, -3390)]),  # for golf carts
    ("runway", 90, [(2143, 3939), (3351, 3661)]),
    ("runway", 150, [(1933, 3671), (4013, 3635)]),
    ("concrete", 120, [(2223, 3480), (3723, 3454)]),  # the apron
    _strip(2893, 747, 260, 130, "lot", -4),
    _strip(3227, 3053, 300, 130, "lot", -3),
    _strip(-2187, 3413, 200, 130, "lot", 24),
] + list(_fields()) + PIERS

# Buildings with a place of their own: type, near where, which way it faces.
LANDMARKS = [
    ("pizzeria", 133, -261, 0), ("arena", -2467, 3227, 24),
    ("clock", 747, -200, -7), ("market", -653, 607, -7),
    ("dancehall", 920, 1053, -14), ("pizzeria", 1347, 1040, 2),
    ("terminal", 2973, 3200, -1), ("tower", 3600, 3413, 0),
    ("hangar", 2267, 3493, -1), ("clubhouse", -1543, -3787, 8),
    ("lighthouse", 4173, -2200, 20), ("windmill", -3413, 1093, 15),
    ("windmill", -2933, 1720, 0), ("lighthouse", 3867, -3947, 10),
    ("pizzeria", -1773, 3067, 10), ("pizzeria", 3268, -3479, 0),
    ("market", -933, 3107, 6),
]

# Of the types that only have pictures facing south. These take the place of the
# building that the rules put at x, y, and its angle, the front at its line.
REBUILT = [
    ("barn", -2959, 1261), ("barn", -3649, 190), ("barn", -2199, 1785),
    ("barn", -2839, 1798), ("greenhouse", -3372, 1222),
    ("villa", 1084, 2165), ("villa", 1251, 2177), ("villa", 122, 2324),
    ("villa", -2179, -4021), ("villa", -3617, -1881),
]
# These go to a new place, where they face south: type, from, to, degrees.
MOVED = [
    ("greenhouse", (-3400, 1547), (-3009, 595), 350),
    ("greenhouse", (-2872, 1580), (-3136, 627), 344),
    ("greenhouse", (-3993, 1066), (-3734, 344), 331),
    ("greenhouse", (-3339, 1723), (-2524, 1535), 40),
]

# These take the place of the buildings in their way, on streets that let them
# face south: type, middle, degrees. FORECOURTS in buildings.py says how far
# they stand from the road.
SERVICES = [
    ("garage", -390, -605, 3), ("garage", 2835, -1688, 4),
    ("garage", 2818, 2775, 2), ("garage", -3548, 2388, 1),
    ("gas_station", -147, 893, 0), ("gas_station", 2819, -1386, 0),
    ("gas_station", -1036, 2746, 0),
]

# Down to the beaches: the middle of the upper end on the land, degrees
# downhill, clockwise from east, length, width.
RAMPS = [
    (-1580, -2460, 201, 160, 90), (3750, -58, 16, 160, 90),
    (2147, 1401, 112, 160, 90), (1438, 1197, 98, 160, 90),
    (548, 1281, 76, 160, 90), (-1972, 131, 194, 160, 90),
    (-2624, 831, 18, 160, 90), (-262, 2917, 265, 160, 90),
    (-4092, 447, 169, 160, 90), (-4084, 1179, 179, 160, 90),
    (-2297, -3147, 84, 160, 90), (-1600, -3222, 80, 160, 90),
    (2582, 2679, 259, 160, 90), (3846, -3235, 89, 160, 90),
    (-20, 2429, 152, 160, 90), (1375, 2241, 97, 160, 90),
]

# Mounds of sand up to it, as RAMPS: near the ends of the beaches and by the
# piers. On a new coast check_ramps says which no longer fit.
MOUNDS = [
    (689, 1253, 92, 130, 110), (872, 1220, 86, 150, 138),
    (1026, 1198, 92, 136, 122), (-1750, -2267, 220, 121, 96),
    (-1671, -2342, 220, 125, 96), (3712, 67, 15, 121, 115),
    (3681, 225, 26, 145, 140), (3599, 529, 44, 137, 109),
    (2307, 1483, 94, 138, 117), (-2051, 590, 185, 121, 96),
    (-2038, 473, 188, 138, 120), (-2007, 264, 172, 142, 123),
    (-2679, 315, 357, 136, 111), (-2692, 524, 1, 130, 112),
    (-2644, 705, 355, 127, 115), (-452, 2882, 264, 129, 130),
    (-3999, 1674, 197, 121, 96), (-4015, 1539, 194, 137, 121),
    (-4011, 852, 187, 138, 138), (-4094, 249, 190, 136, 122),
    (-1437, -3196, 84, 133, 119), (-1719, -3164, 77, 129, 116),
    (-2413, -3099, 88, 128, 116), (-2850, -2980, 126, 124, 117),
    (2458, 2748, 221, 133, 123), (3675, -3193, 65, 122, 117),
    (3513, -3118, 86, 126, 131), (1185, 2256, 94, 123, 115),
    (327, 1362, 73, 168, 117), (-95, 2349, 152, 121, 96),
    (3306, -3116, 50, 121, 80),  # between a bridge and a pier: narrow
]

PARKED = [  # kind, x, y, degrees
    ("delivery_a", -160, -140, 0), ("wagon", 2933, 747, 86),
    ("minivan", 3133, 3053, 87), ("familiar", -2220, 3393, 114),
    ("suv", -2153, 3427, 114),
    # Delivery vans beside each pizzeria, to take on foot.
    ("delivery_b", -53, -313, 270), ("delivery_d", -75, -287, 270),
    ("delivery_c", -97, -261, 270),  # and La Caja at the first one
    ("delivery_c", 1388, 730, 182), ("delivery_a", 1213, 756, 182),
    ("delivery_b", -1991, 3015, 100), ("delivery_d", -2134, 2919, 100),
    ("delivery_c", 3247, -3397, 0), ("delivery_a", 3257, -3361, 90),
]


def get_district(land, x, y):
    if land == "Old Crust":
        if y < -1200 and x > 1973:
            return "Brine Docks"
        if y > 1093 and x < 200:
            return "Dough Point"
        if x < -80 and y > -440:
            return "Old Quarter"
        if y > 460 or (x > 2267 and y > 333):
            return "The Crescent"
        if x > 573 and y > -1280:
            return "Downtown" if x < 2333 else "East Side"
        return "North Town"
    if land == "Basil Heights":
        return ("Hills" if y < 200 else "Farms" if y < 1893
                else "Cumin Hill")
    return land
