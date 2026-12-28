"""
The streets as they are sketched: a name, the words of the level's road
statement, and the points of a curve. World pixels, y down.

    meet(road, x, y)

in place of a point makes the street cross that road, which must come before
it, squarely, at the place of it nearest to (x, y). Two roads may only touch
that way. settle.py bends the sketch until all these crossings are square.
"""


def meet(road, x, y):
    return (road, x, y)


STREETS = []


def street(name, words, points, closed=False):
    STREETS.append((name, words, points, closed))

# --- the coast highway of Old Crust, in three roads (one may not pass 16,384 px)

street("Crust East", "188 avenue lanes 4", [
    (2400, -693), (2360, -920), (2293, -1133), (2227, -1333), (2240, -1560),
    (2320, -1773), (2373, -2080), (2600, -2253), (2907, -2253), (3160, -2053),
    (3293, -1773), (3333, -1493), (3240, -1173), (3307, -747), (3473, -387),
    (3493, 27), (3360, 413), (3107, 747), (2933, 1147), (3000, 1387),
    (3147, 1613), (3173, 1827), (3067, 1987), (2920, 2040), (2760, 1987),
    (2640, 1827), (2533, 1533), (2320, 1173), (1960, 960), (1520, 873),
    (1067, 883), (667, 933), (307, 1067), (-27, 1133), (-267, 1107),
    (-427, 1107),
])
street("Crust North", "178 avenue lanes 4", [
    (-1147, -1640), (-1027, -1773), (-880, -1960), (-747, -2147),
    (-560, -2227), (-333, -2173), (-120, -2147), (200, -2233), (560, -2320),
    (853, -2387), (1040, -2213), (1067, -1947), (1133, -1627), (1293, -1360),
    (1600, -1267), (1920, -1347), meet("Crust East", 2227, -1373),
])
street("Crust West", "184 avenue lanes 4", [
    meet("Crust East", 0, 1133), (-40, 1400), (-253, 1653), (-560, 1833),
    (-853, 1847), (-1087, 1760), (-1200, 1453), (-1240, 1173), (-1507, 867),
    (-1773, 507), (-1753, 80), (-1853, -373), (-2000, -853), (-1893, -1200),
    (-1907, -1573), (-1733, -1867), (-1467, -2133), (-1173, -2240),
    (-987, -2187), meet("Crust North", -833, -2027),
])
street("Rosemary Road", "104 street", [
    meet("Crust West", -1280, -2220), (-1200, -2600), (-1147, -2933),
    (-1173, -3267), (-1400, -3547), (-1840, -3587), (-2267, -3427),
    (-2707, -3467), (-3067, -3333), (-3227, -3040), (-3173, -2600),
    (-3067, -2200), (-3107, -1840), (-3000, -1507), (-2960, -1267),
    (-3107, -1013), (-3040, -667), (-2960, -333), (-2813, 0), (-2907, 387),
    (-2840, 760), (-2893, 1147), (-2653, 1507), (-2360, 1813), (-2253, 2187),
    (-2000, 2600), (-1627, 2880), (-1200, 2947), (-800, 2920), (-467, 3053),
    (-133, 3107), (133, 2987), (400, 3020), (533, 3133), (560, 3320),
])

# --- avenues

street("Calzone Avenue", "176 avenue lanes 4", [
    meet("Rosemary Road", -2973, -387), (-2467, -253),
    meet("Crust West", -1853, -373), (-1333, -413), (-667, -427), (0, -427),
    (560, -400), (1067, -440), (1667, -560), meet("Crust East", 2400, -693),
    (2800, -760), meet("Crust East", 3293, -800),
])
street("Mozzarella Boulevard", "200 boulevard lanes 4", [
    meet("Crust North", 227, -2253), (333, -1733), (480, -1200),
    meet("Calzone Avenue", 573, -400), (627, 200),
    meet("Crust East", 707, 907),
])
street("Oregano Diagonal", "120 avenue lanes 2", [
    meet("Crust West", -1600, -2013), (-1400, -1853),
    meet("Crust North", -1147, -1640), (-933, -1400), (-640, -1147),
    (-307, -853), meet("Calzone Avenue", -147, -427),
])
street("Provolone Avenue", "344 avenue lanes 8", [
    meet("Crust North", 1653, -1260), (1653, -933),
    meet("Calzone Avenue", 1700, -573), (1744, -107), (1733, 333),
    meet("Crust East", 1660, 853),
])

# --- north town

street("Fennel Street", "104 street parking", [
    meet("Crust West", -1907, -1507), (-1573, -1347), (-1200, -1227),
    meet("Oregano Diagonal", -887, -1363), (-667, -1613), (-267, -1747),
    meet("Mozzarella Boulevard", 320, -1773), (747, -1800),
    meet("Crust North", 1093, -1773),
])
street("Chive Street", "120 street", [
    meet("Oregano Diagonal", -547, -1067), (-440, -1240), (-240, -1347),
    (0, -1347), meet("Mozzarella Boulevard", 453, -1320), (827, -1347),
    meet("Crust North", 1200, -1493),
])
street("Tarragon Street", "110 street", [
    meet("Oregano Diagonal", -227, -693), (-67, -827), (133, -880),
    meet("Mozzarella Boulevard", 520, -880), (1067, -920),
    meet("Provolone Avenue", 1600, -920), (1973, -1013),
    meet("Crust East", 2300, -1120), (2667, -1187),
    meet("Crust East", 3240, -1173),
])
street("Thyme Row", "98", [
    meet("Crust North", -440, -2200), meet("Fennel Street", -387, -1733),
    meet("Chive Street", -333, -1333),
])
street("Baker Street", "98", [
    meet("Crust North", -27, -2133), meet("Fennel Street", -27, -1760),
    meet("Chive Street", 27, -1347), meet("Tarragon Street", 120, -880),
])
street("Sorrel Street", "104 street parking", [
    meet("Crust North", 720, -2360), meet("Fennel Street", 747, -1800),
    meet("Chive Street", 813, -1347), meet("Tarragon Street", 920, -913),
    meet("Calzone Avenue", 987, -433), (1053, -80), (1107, 240),
    meet("Crust East", 1107, 827),
])
street("Crumb Alley", "64 street lanes 1 oneway", [
    meet("Baker Street", 0, -1553), meet("Mozzarella Boulevard", 393, -1547),
    meet("Sorrel Street", 780, -1573),
])
street("Dill Street", "98", [
    meet("Crust West", -1973, -933), (-1640, -867), (-1267, -853),
    (-933, -947), meet("Oregano Diagonal", -713, -1213),
])
street("Marjoram Lane", "98", [
    meet("Fennel Street", -1387, -1280), meet("Dill Street", -1400, -853),
    meet("Calzone Avenue", -1387, -491), (-1340, -80), (-1280, 200),
    (-1260, 447),
])
street("Mint Lane", "114", [
    meet("Dill Street", -987, -920), meet("Calzone Avenue", -980, -460),
    (-920, -173), (-873, 80), (-833, 400), (-853, 800), (-960, 1133),
    (-933, 1467), meet("Crust West", -907, 1860),
])

# --- old quarter

street("Nettle Lane", "108", [
    meet("Mint Lane", -960, -707), (-707, -747),
    meet("Oregano Diagonal", -400, -940),
])
street("Garlic Street", "110", [
    meet("Nettle Lane", -573, -800), meet("Calzone Avenue", -573, -433),
    (-527, -160), (-487, 40), (-427, 373), (-513, 747),
    meet("Crust East", -427, 1107), (-507, 1440),
    meet("Crust West", -493, 1773),
])
street("Sugar Lane", "112", [
    meet("Crust West", -1767, -40), meet("Marjoram Lane", -1333, -113),
    meet("Mint Lane", -920, -167), meet("Garlic Street", -533, -187),
])
street("Cellar Street", "98", [
    meet("Crust West", -1733, 187), meet("Marjoram Lane", -1287, 127),
    meet("Mint Lane", -873, 77), meet("Garlic Street", -487, 40),
])
street("Market Street", "104 street parking", [
    meet("Crust West", -1760, 487), meet("Marjoram Lane", -1260, 447),
    meet("Mint Lane", -833, 407), meet("Garlic Street", -429, 373), (0, 393),
    meet("Mozzarella Boulevard", 653, 440), meet("Sorrel Street", 1107, 440),
    meet("Provolone Avenue", 1680, 427), (2200, 333), (2733, 320),
    meet("Crust East", 3373, 360),
])
street("Tin Street", "114", [
    meet("Crust West", -1373, 987), meet("Mint Lane", -867, 787),
    meet("Garlic Street", -533, 787), (-200, 747), (107, 800),
    meet("Crust East", 240, 1093),
])
street("Saucer Alley", "64 street lanes 1 oneway", [
    meet("Calzone Avenue", -773, -433), meet("Sugar Lane", -727, -180),
    meet("Cellar Street", -680, 60), meet("Market Street", -633, 393),
])
street("Ladle Alley", "64 street lanes 1 oneway", [
    meet("Tin Street", -1067, 840), meet("Market Street", -1047, 429),
    meet("Cellar Street", -1080, 100), meet("Sugar Lane", -1127, -140),
    meet("Calzone Avenue", -1180, -467),
])
street("Caper Lane", "98", [
    meet("Fennel Street", -1667, -1387), meet("Dill Street", -1687, -873),
    meet("Calzone Avenue", -1620, -440),
])
street("Nutmeg Street", "98", [
    meet("Calzone Avenue", 287, -413), (340, 0),
    meet("Market Street", 333, 427), meet("Crust East", 380, 1027),
])

# --- downtown

street("Saffron Street", "196 avenue lanes 4 oneway", [
    meet("Mozzarella Boulevard", 607, 27), meet("Sorrel Street", 1067, 0),
    meet("Provolone Avenue", 1733, -67), (2200, -147), (2800, -193),
    meet("Crust East", 3493, -200),
])
street("Cocoa Lane", "98", [
    meet("Tarragon Street", 1260, -933), meet("Calzone Avenue", 1307, -487),
    meet("Saffron Street", 1360, -27), meet("Market Street", 1333, 447),
    (1307, 667), meet("Crust East", 1291, 867),
])
street("Vanilla Street", "104 street", [
    meet("Tarragon Street", 2020, -1033), meet("Calzone Avenue", 2087, -627),
    meet("Saffron Street", 2144, -153), meet("Market Street", 2133, 353),
    meet("Crust East", 2060, 987),
])
street("Cardamom Street", "98", [
    meet("Saffron Street", 2467, -200), meet("Market Street", 2467, 327),
    (2493, 693), meet("Crust East", 2520, 1387),
])

# --- port

street("Anchovy Road", "104 street", [
    meet("Crust East", 2340, -1867), meet("Crust East", 3253, -1867),
])
street("Brine Lane", "110", [
    meet("Crust East", 2267, -1653), (2680, -1567),
    meet("Crust East", 3327, -1533),
])
street("Net Loop", "98", [
    (3080, -3360), (2920, -3520), (3000, -3747), (3280, -3893), (3627, -3840),
    (3800, -3667), (3840, -3467), (3720, -3307), (3493, -3227), (3200, -3253),
], closed=True)
street("Caraway Road", "104 street", [
    meet("Market Street", 2813, 320), meet("Saffron Street", 2787, -227),
    meet("Calzone Avenue", 2720, -747), meet("Tarragon Street", 2667, -1187),
    meet("Brine Lane", 2680, -1553), meet("Anchovy Road", 2693, -1867),
    meet("Crust East", 2747, -2260), (2787, -2600), (2840, -2840),
    (3040, -3053), meet("Net Loop", 3240, -3240),
])
street("Ginger Lane", "108", [
    meet("Crust East", 3013, -2187), meet("Anchovy Road", 3000, -1853),
    meet("Brine Lane", 3000, -1540), meet("Tarragon Street", 2973, -1187),
    meet("Calzone Avenue", 3013, -780), meet("Saffron Street", 3120, -240),
    meet("Market Street", 3093, 333),
])
street("Parfait Street", "98", [
    meet("Nutmeg Street", 333, 720), meet("Mozzarella Boulevard", 687, 653),
    meet("Sorrel Street", 1107, 624), meet("Cocoa Lane", 1293, 607),
])
street("Gelato Street", "98", [
    meet("Vanilla Street", 2067, 667), meet("Cardamom Street", 2480, 587),
    (2840, 560), meet("Crust East", 3200, 627),
])

# --- Caraway village

street("Oar Lane", "122", [
    meet("Net Loop", 3453, -3247), (3413, -3533),
    meet("Net Loop", 3467, -3853),
])
street("Rope Lane", "120", [
    meet("Oar Lane", 3413, -3587), meet("Net Loop", 3813, -3627),
])

# --- Olive Links

street("Fairway Lane", "98", [
    meet("Rosemary Road", -2933, -3413), (-2867, -3680), (-2467, -3800),
    (-2067, -3893), (-1773, -3813), meet("Rosemary Road", -1667, -3600),
])
street("Bunker Lane", "98", [
    meet("Rosemary Road", -2293, -3427), (-2267, -3627),
    meet("Fairway Lane", -2320, -3833),
])

# --- Saltine Bar

street("Saltine Causeway", "104 street", [
    meet("Rosemary Road", -1173, -3280), (-867, -3373), (-467, -3547),
    (0, -3467), (467, -3453), (933, -3533), (1400, -3493), (1867, -3467),
    (2333, -3547), (2667, -3587), meet("Net Loop", 2920, -3547),
])
street("Ferry Road", "104 street", [
    meet("Crust North", 480, -2313), (560, -2667), (747, -3000),
    meet("Saltine Causeway", 800, -3520),
])
street("Crane Lane", "98", [
    meet("Saltine Causeway", 267, -3453), (293, -3600), (413, -3700),
    (800, -3733), (1173, -3700), (1313, -3613),
    meet("Saltine Causeway", 1333, -3500),
])

# --- Basil Heights

street("Basil Drive", "104 street", [
    meet("Rosemary Road", -3100, -1893), (-3413, -1867), (-3653, -1640),
    (-3707, -1333), (-3840, -987), (-3853, -507), (-3693, -80), (-3907, 333),
    (-3813, 747), (-3880, 1173), (-3787, 1600), (-3587, 2000), (-3720, 2400),
    (-3680, 2747), (-3387, 3067), (-3227, 3360), (-2933, 3520), (-2453, 3627),
    (-2053, 3813), (-1653, 3707), (-1280, 3653), (-1013, 3720), (-747, 3693),
    (-533, 3653), (-320, 3573), (-120, 3507), (80, 3520), (307, 3613),
    (547, 3627), (733, 3533), (800, 3387),
])
street("Spoon Road", "110 street", [
    meet("Crust West", -720, 1847), (-720, 2267), (-853, 2600),
    meet("Rosemary Road", -800, 2920), (-747, 3267),
    meet("Basil Drive", -747, 3693),
])
street("Thyme Pass", "98", [
    meet("Rosemary Road", -3053, -1093), (-3293, -1187), (-3360, -1333),
    (-3467, -1413), (-3573, -1333), (-3613, -1147), (-3693, -987),
    meet("Basil Drive", -3840, -907),
])
street("Sage Road", "104 street", [
    meet("Rosemary Road", -2840, 80), (-3133, 53), (-3413, 227), (-3627, 440),
    meet("Basil Drive", -3867, 507),
])
street("Juniper Lane", "98", [
    meet("Thyme Pass", -3293, -1187), (-3387, -920), (-3547, -747),
    (-3493, -533), (-3307, -387), (-3267, -173), meet("Sage Road", -3240, 107),
])
street("Barley Road", "104 street", [
    meet("Crust West", -1640, 693), (-2000, 960), (-2400, 1333),
    meet("Rosemary Road", -2773, 1333), (-3133, 1387), (-3467, 1333),
    meet("Basil Drive", -3840, 1413),
])
street("Millet Lane", "98", [
    meet("Rosemary Road", -2867, 667), (-3200, 747), (-3533, 853),
    meet("Basil Drive", -3840, 920),
])
street("Lake Loop", "98", [
    (-3040, 2080), (-2773, 2120), (-2560, 2293), (-2507, 2560), (-2613, 2853),
    (-2867, 3027), (-3173, 2973), (-3360, 2747), (-3387, 2453), (-3253, 2200),
], closed=True)
street("Oat Lane", "98", [
    meet("Sage Road", -3453, 267), meet("Millet Lane", -3333, 787),
    meet("Barley Road", -3267, 1373), (-3147, 1773),
    meet("Lake Loop", -2920, 2080),
])
street("Rye Lane", "98", [
    meet("Barley Road", -3573, 1360), (-3587, 1667), (-3440, 1973),
    meet("Lake Loop", -3240, 2213),
])
street("Quince Lane", "98", [
    meet("Basil Drive", -3720, 2507), meet("Lake Loop", -3387, 2533),
])
street("Plum Lane", "98", [
    meet("Lake Loop", -2560, 2347), meet("Rosemary Road", -2213, 2253),
])
street("Pear Lane", "98", [
    meet("Lake Loop", -2933, 3027), meet("Basil Drive", -2867, 3533),
])
street("Air Loop", "104 street", [
    (2007, 3187), (2107, 3027), (2293, 2933), (2600, 2893), (3067, 2920),
    (3600, 2853), (3893, 2920), (4053, 3080), (4013, 3240), (3813, 3320),
    (3333, 3307), (2667, 3347), (2240, 3373), (2067, 3320),
], closed=True)
street("Cumin Road", "104 street", [
    meet("Lake Loop", -2573, 2787), (-2267, 2947), (-1933, 3173),
    (-1600, 3293), (-1200, 3267), meet("Spoon Road", -747, 3240), (-333, 3300),
    (80, 3253), meet("Rosemary Road", 560, 3307),
    meet("Basil Drive", 800, 3387), (1040, 3413), (1400, 3360), (1733, 3240),
    meet("Air Loop", 2027, 3200),
])
street("Apricot Lane", "98", [
    meet("Rosemary Road", -1893, 2707), meet("Cumin Road", -1893, 3193),
    (-1907, 3467), meet("Basil Drive", -1893, 3773),
])
street("Loquat Lane", "98", [
    meet("Rosemary Road", -2107, 2427), (-2333, 2573),
    meet("Cumin Road", -2253, 2953),
])
street("Medlar Lane", "98", [
    meet("Rosemary Road", -1667, 2853), meet("Cumin Road", -1667, 3273),
    meet("Basil Drive", -1673, 3713),
])
street("Date Lane", "98", [
    meet("Rosemary Road", -167, 3107), meet("Cumin Road", -167, 3280),
    meet("Basil Drive", -160, 3500),
])
street("Cherry Lane", "98", [
    meet("Rosemary Road", -1440, 2920), meet("Cumin Road", -1440, 3287),
    meet("Basil Drive", -1453, 3660),
])
street("Peach Crescent", "98", [
    meet("Rosemary Road", -1133, 2944), meet("Cumin Road", -1093, 3260),
    meet("Basil Drive", -1080, 3600),
])
street("Fig Lane", "98", [
    meet("Rosemary Road", -400, 3073), meet("Cumin Road", -400, 3307),
    meet("Basil Drive", -347, 3587),
])
street("Lime Lane", "98", [
    meet("Rosemary Road", 53, 3020), meet("Cumin Road", 80, 3267),
    meet("Basil Drive", 80, 3520),
])

# --- the bay's keys and the airfield

street("Shallot Way", "104 street", [
    meet("Crust West", -1213, 1333), meet("Mint Lane", -940, 1373),
    meet("Garlic Street", -493, 1400), meet("Crust West", -120, 1507),
    (93, 1800), (227, 2080), (387, 2253), (573, 2280), (747, 2187),
    (960, 2067), (1227, 2013), (1493, 2053), (1773, 2240), (2027, 2293),
    (2293, 2133), (2507, 1960), meet("Crust East", 2707, 1773),
])
street("Key Link", "98", [
    meet("Shallot Way", 293, 2200), (227, 2533),
    meet("Rosemary Road", 267, 2987),
])
street("Pearl Crescent", "98", [
    meet("Shallot Way", 1040, 2040), (1033, 1907), (1107, 1833), (1240, 1807),
    (1373, 1840), (1453, 1920), meet("Shallot Way", 1467, 2040),
])
street("Cape Road", "104 street", [
    meet("Crust East", 2947, 1973), (2960, 2400), meet("Air Loop", 2973, 2920),
])
street("Arrivals Way", "70 street lanes 1 oneway", [
    meet("Air Loop", 3520, 2853), (3493, 3067), meet("Air Loop", 3520, 3320),
])
street("Hangar Lane", "98", [
    meet("Air Loop", 2613, 2893), meet("Air Loop", 2600, 3347),
])
