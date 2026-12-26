"""
Which pictures of buildings a level needs, and how to need fewer.

A set is the pictures of one name (type and colours) in one of four facings;
the game draws a building with the nearest. All sets together may take 100 MB
decoded and 25 MB of download.

The levels only use sets that are in assets/buildings/: SHOWN has them, and
REPLACED what stands where a type has none. With --texels 2 instead, nothing is
given and sets are dropped until the rest fits: a wish list, for smaller roofs.
"""
import math
import os
import struct

from buildings import TYPES, change_type

DECODED, DOWNLOAD = 100, 25   # MB, for all sets
MARGIN = 0.97                 # of them, where the sizes are only estimates
FOLDER = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                      "..", "..", "assets", "buildings")
# Those without an awning.
BARE = ("containers", "containers_green", "containers_red", "hangar")
PARTS = ("roof", "wallS", "wallE", "wallN", "wallW", "awning")

# The facings that each name is used in.
SHOWN = {
    "pizzeria": "S", "clock": "S", "market": "S",
    "house": "NE", "house_teal": "SN", "house_ochre": "W",
    "bakery": "E", "bakery_cafe": "E", "bakery_flowers": "SN",
    "bakery_sweets": "WN", "bakery_tools": "SW",
    "bakery_gelato": "W", "bakery_ices": "N",
    "office": "N", "office_burgundy": "E", "office_navy": "S",
    "plain_butter": "N",
    "apartments": "E", "apartments_blue": "W", "apartments_mint": "S",
    "flats": "SN", "flats_green": "WE",
    "terrace": "E", "terrace_ochre": "W", "terrace_slate": "S",
    "hotel": "W", "dock": "S", "dock_navy": "W",
    "containers": "SE", "containers_green": "N", "containers_red": "SW",
    "windmill": "S", "lighthouse": "S", "hangar": "S", "terminal": "S",
    "clubhouse": "S", "dancehall": "S", "arena": "S", "tower": "S",
    "barn": "S", "greenhouse": "S", "villa": "S",
    "garage": "S", "gas_station": "S",
}
# A type in a facing that it has no set for, and the type that stands there.
REPLACED = {
    ("hotel", "S"): "office", ("hotel", "N"): "office",
    ("hotel", "E"): "office", ("office", "W"): "apartments",
    ("apartments", "N"): "plain", ("plain", "W"): "apartments",
    ("plain", "S"): "apartments", ("plain", "E"): "apartments",
    ("terrace", "N"): "flats",
    ("warehouse", "S"): "apartments", ("warehouse", "N"): "plain",
    ("warehouse", "E"): "apartments", ("warehouse", "W"): "dock",
    ("dock", "N"): "containers", ("dock", "E"): "containers",
    ("gelateria", "S"): "bakery", ("gelateria", "E"): "bakery",
}

# MB of a set: the roof's download, the rest's, and the same decoded. Measured
# on one name of each type; roofs of 4 texels per pixel, or as COARSE says.
SIZES = {
    "pizzeria": (0.53, 0.28, 1.25, 0.74), "house": (0.28, 0.09, 0.73, 0.23),
    "bakery": (0.16, 0.09, 0.40, 0.23), "office": (0.37, 0.35, 1.05, 0.98),
    "warehouse": (0.50, 0.26, 1.40, 0.66), "clock": (0.38, 0.35, 1.00, 0.95),
    "market": (0.71, 0.47, 1.95, 1.23), "flats": (0.21, 0.17, 0.56, 0.42),
    "plain": (0.32, 0.26, 0.92, 0.69), "apartments": (0.36, 0.30, 0.89, 0.69),
    "terrace": (0.54, 0.27, 1.26, 0.63), "dock": (0.41, 0.24, 0.98, 0.61),
    "hotel": (0.55, 0.49, 1.38, 1.13), "containers": (0.10, 0.09, 0.23, 0.21),
    "gelateria": (0.17, 0.10, 0.40, 0.23),
    "windmill": (0.13, 0.15, 0.33, 0.44),
    "lighthouse": (0.08, 0.13, 0.22, 0.38),
    "hangar": (0.20, 0.23, 0.53, 0.64), "terminal": (0.21, 0.34, 0.60, 0.97),
    "clubhouse": (0.41, 0.26, 1.20, 0.66),
    "dancehall": (0.45, 0.24, 1.23, 0.61), "arena": (0.53, 0.64, 1.65, 1.72),
    "tower": (0.12, 0.18, 0.37, 0.50), "barn": (0.31, 0.17, 0.93, 0.44),
    "greenhouse": (0.20, 0.08, 0.51, 0.20), "villa": (0.35, 0.12, 0.99, 0.30),
    "garage": (0.41, 0.24, 1.22, 0.57), "gas_station": (0.21, 0.11, 0.57, 0.24),
}
COARSE = ("arena", "terminal", "hangar")  # roofs of 2 texels at most
SOUTH_ONLY = ("windmill", "lighthouse", "hangar", "terminal", "clubhouse",
              "dancehall", "arena", "tower", "barn", "greenhouse", "villa",
              "garage", "gas_station")
# What may stand in for a type where its set is dropped: no larger, or it
# would not fit. In order of likeness.
LIKE = {
    "hotel": ("office", "plain", "apartments"),
    "office": ("apartments", "plain", "flats"),
    "plain": ("apartments", "flats", "house"),
    "apartments": ("house", "bakery"),
    "terrace": ("flats", "house", "bakery"),
    "warehouse": ("plain", "apartments"),
    "dock": ("flats", "containers"),
    "house": ("bakery", "gelateria"),
    "flats": ("bakery", "gelateria"),
    "gelateria": ("bakery",), "bakery": ("gelateria",),
}
OTHER_COLOUR, OTHER_TYPE = 1, 15  # how bad a change is, for one building


def get_facing(degrees):
    return "SWNE"[(degrees + 45) // 90 % 4]


def get_set(b):
    return b.name, "S" if b.kind in SOUTH_ONLY else get_facing(b.degrees)


def get_megabytes(kind, texels):
    """Of one set: to download and decoded; a half roof is a quarter as big."""
    roof, rest, roof_decoded, rest_decoded = SIZES[kind]
    part = 1 if kind in COARSE else (texels / 4) ** 2
    return roof * part + rest, roof_decoded * part + rest_decoded


def count_sets(buildings):
    """(name, facing): its type and the buildings that use it."""
    sets = {}
    for b in buildings:
        sets.setdefault(get_set(b), (b.kind, []))[1].append(b)
    return sets


def add_up(sets, texels):
    sizes = [get_megabytes(kind, texels) for kind, _ in sets.values()]
    return sum(s[0] for s in sizes), sum(s[1] for s in sizes)


def _find_change(key, sets):
    """The set that can best stand in for this one, and how bad that is."""
    (_, facing), (kind, users) = key, sets[key]
    if any(b.weight == math.inf for b in users):
        return None  # a landmark
    others = [(k, v) for k, v in sets.items() if k != key and k[1] == facing]
    for bad, kinds in ((OTHER_COLOUR, (kind,)),
                       *((OTHER_TYPE + i, (k,))
                         for i, k in enumerate(LIKE.get(kind, ())))):
        same = [(len(v[1]), k) for k, v in others if v[0] in kinds]
        if same:
            count, new = min(same)
            # A colour matters less where few of its type would look alike.
            alike = (len(users) + count) / 2
            return bad * (alike if kinds == (kind,) else len(users)), new
    return None


def measure(name, facing):
    """MB of a set in assets/buildings/, to download and decoded; None if it
    is not whole."""
    base = os.path.join(FOLDER, name + ("" if facing == "S" else "_" + facing))
    download = decoded = 0
    for part in PARTS:
        try:
            with open("%s_%s.png" % (base, part), "rb") as file:
                data = file.read()
        except FileNotFoundError:
            if part == "awning" and name in BARE:
                continue
            return None
        width, height = struct.unpack(">II", data[16:24])
        download += len(data) / 1e6
        decoded += width * height * 4 / 1e6
    return download, decoded


def use_pictures(buildings):
    """Gives every building a name that has a set for its facing."""
    for b in buildings:
        kind = REPLACED.get((b.kind, get_facing(b.degrees)))
        if kind:
            change_type(b, kind)
    left = {}
    for kind, (_, _, _, names) in TYPES.items():
        for facing in "SWNE":
            left[kind, facing] = [n for n in names
                                  if facing in SHOWN.get(n, "")]
        if kind in SOUTH_ONLY:
            left.update({(kind, f): names for f in "WNE"})
    _name(buildings, left)


def check_sets(buildings):
    """Sets that are not there, and the limits, as the files measure."""
    sizes = []
    for (name, facing) in count_sets(buildings):
        size = measure(name, facing)
        if size:
            sizes.append(size)
        else:
            yield "no pictures of %s facing %s" % (name, facing)
    for k, most in enumerate((DOWNLOAD, DECODED)):
        if sum(s[k] for s in sizes) > most:
            yield "the pictures take %.2f MB, more than %d" % (
                sum(s[k] for s in sizes), most)


def wish_pictures(buildings, texels):
    """Drops the sets that serve fewest for their size, until all fit."""
    while True:
        sets = count_sets(buildings)
        download, decoded = add_up(sets, texels)
        if download <= DOWNLOAD * MARGIN and decoded <= DECODED * MARGIN:
            break
        changes = []
        for key, (kind, users) in sets.items():
            change = _find_change(key, sets)
            if change:
                changes.append((change[0] / get_megabytes(kind, texels)[0],
                                key, change[1]))
        if not changes:
            break
        _, key, new = min(changes)
        for b in sets[key][1]:
            change_type(b, sets[new][0])
            b.name = new[0]
    _share_colours(buildings)


def _share_colours(buildings):
    """As many colours in each facing as are left, but not the same ones in
    all."""
    room, served, left = {}, {}, {}
    for (_, facing), (kind, users) in sorted(count_sets(buildings).items()):
        count, total = room.get((kind, facing), (0, 0))
        room[kind, facing] = count + 1, total + len(users)
    for (kind, facing), (count, total) in sorted(
            room.items(), key=lambda t: (-t[1][1], t[0])):
        names = sorted(TYPES[kind][3], key=lambda n: served.get(n, 0))[:count]
        for n in names:
            served[n] = served.get(n, 0) + total / count
        left[kind, facing] = names
        if kind in SOUTH_ONLY:
            left.update({(kind, f): names for f in "WNE"})
    _name(buildings, left)


def _name(buildings, left):
    """One of the names that its type and facing have left, and never that of
    the nearest alike."""
    done = {}
    for b in buildings:
        names = left[b.kind, get_facing(b.degrees)]
        before = done.setdefault(b.kind, [])
        near = sorted(before, key=lambda o: math.dist((o.x, o.y), (b.x, b.y)))
        shun = [o.name for o in near[:2]]
        uses = {n: sum(get_set(o) == (n, get_facing(b.degrees))
                       for o in before) for n in names}
        b.name = min(names, key=lambda n: (shun.count(n), uses[n], n))
        before.append(b)


def write_sets(buildings, stages, texels):
    """What the levels use, the most used first."""
    sets, rows = count_sets(buildings), []
    for (name, facing), (kind, users) in sorted(
            sets.items(), key=lambda t: (-len(t[1][1]), t[0])):
        found = measure(name, facing) if texels == 4 else None
        rows.append((name, facing, len(users),
                     min(i for i, lands in enumerate(stages, 1)
                         for b in users if b.land in lands),
                     "yes" if measure(name, facing) else "no",
                     *(found or get_megabytes(kind, texels))))
    return "\n".join(
        ["# The sets of pictures that the levels use, by tools/map. A facing "
         "is the wall",
         "# with the door; stage is the first level that needs the set. MB "
         "to download and",
         "# decoded, " + ("measured on the files." if texels == 4 else
                          "estimated for roofs of 2 texels per pixel: a wish "
                          "list, not what"),
         *([] if texels == 4 else ["# the levels use."]),
         "# name facing buildings stage in-assets MB decoded"]
        + ["%-17s %s %3d %d %-3s  %.3f %.2f" % row for row in rows]
        + ["# %d sets of %d names, %d buildings: %.2f MB to download, %.1f "
           "MB decoded" % (len(rows), len({n for n, _ in sets}),
                           len(buildings), sum(r[5] for r in rows),
                           sum(r[6] for r in rows))]) + "\n"
