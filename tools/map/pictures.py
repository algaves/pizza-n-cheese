"""
Which pictures of buildings a level needs, and how to need fewer.

A set is the pictures of one name (type and colours) in one of four facings;
the game draws a building with the nearest. All sets together may take 100 MB
decoded and 25 MB of download.
"""
import math

DECODED, DOWNLOAD = 97, 24.3  # MB, for all sets: a little under the limits

# MB of a set: the roof's download, the rest's, and the same decoded. Measured
# on the pictures in assets/buildings/ and, from apartments on, on the proposed
# ones; roofs of 4 texels per pixel.
SIZES = {
    "pizzeria": (0.53, 0.28, 1.25, 0.74), "house": (0.28, 0.09, 0.73, 0.23),
    "bakery": (0.16, 0.09, 0.40, 0.23), "office": (0.37, 0.35, 1.05, 0.98),
    "warehouse": (0.50, 0.26, 1.40, 0.66), "clock": (0.38, 0.35, 1.00, 0.95),
    "market": (0.71, 0.47, 1.95, 1.23), "flats": (0.21, 0.17, 0.56, 0.42),
    "plain": (0.32, 0.26, 0.92, 0.69), "apartments": (0.36, 0.30, 0.89, 0.69),
    "terrace": (0.54, 0.27, 1.26, 0.63), "dock": (0.41, 0.24, 0.98, 0.61),
    "hotel": (0.55, 0.49, 1.38, 1.13), "containers": (0.10, 0.09, 0.23, 0.21),
    "gelateria": (0.17, 0.10, 0.40, 0.23),
}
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
    return b.name, get_facing(b.degrees)


def get_megabytes(kind, texels):
    """Of one set: to download and decoded; a half roof is a quarter as big."""
    roof, rest, roof_decoded, rest_decoded = SIZES[kind]
    part = (texels / 4) ** 2
    return roof * part + rest, roof_decoded * part + rest_decoded


def count_sets(buildings):
    """(name, facing): its type and the buildings that use it. Only of the
    types that have a design."""
    sets = {}
    for b in buildings:
        if b.kind in SIZES:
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


def save_pictures(buildings, types, texels):
    """Drops the sets that serve fewest for their size, until all fit."""
    while True:
        sets = count_sets(buildings)
        download, decoded = add_up(sets, texels)
        if download <= DOWNLOAD and decoded <= DECODED:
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
            _change(b, sets[new][0], new[0], types)
    _mix_colours(buildings, types)


def _change(b, kind, name, types):
    """The front stays at the street, and the walls inside the old ones."""
    back = (types[b.kind][1] - types[kind][1]) / 2
    a = math.radians(b.degrees)
    b.x = round(b.x - back * math.sin(a))
    b.y = round(b.y + back * math.cos(a))
    b.kind, b.name = kind, name


def _mix_colours(buildings, types):
    """As many colours in each facing as are left, but not the same ones in
    all, and never those of the nearest alike."""
    room, served, left, done = {}, {}, {}, {}
    for (_, facing), (kind, users) in sorted(count_sets(buildings).items()):
        count, total = room.get((kind, facing), (0, 0))
        room[kind, facing] = count + 1, total + len(users)
    for (kind, facing), (count, total) in sorted(
            room.items(), key=lambda t: (-t[1][1], t[0])):
        names = sorted(types[kind][3], key=lambda n: served.get(n, 0))[:count]
        for n in names:
            served[n] = served.get(n, 0) + total / count
        left[kind, facing] = names
    for b in buildings:
        names = left.get((b.kind, get_facing(b.degrees)), (b.name,))
        before = done.setdefault(b.kind, [])
        near = sorted(before, key=lambda o: math.dist((o.x, o.y), (b.x, b.y)))
        shun = [o.name for o in near[:2]]
        uses = {n: sum(get_set(o) == (n, get_facing(b.degrees))
                       for o in before) for n in names}
        b.name = min(names, key=lambda n: (shun.count(n), uses[n], n))
        before.append(b)


def write_sets(buildings, stages, proposed):
    """The list for who renders them: the most used first."""
    sets = count_sets(buildings)
    out = ["# The sets of pictures that the levels use, by tools/map. A "
           "facing is the wall",
           "# with the door; stage is the first level that needs the set. MB "
           "to download and",
           "# decoded, with roofs of 4 texels per pixel, then of 2.",
           "# name facing buildings stage design  4: MB decoded  2: MB decoded"]
    for (name, facing), (kind, users) in sorted(
            sets.items(), key=lambda t: (-len(t[1][1]), t[0])):
        out.append("%-16s %s %3d %d %-8s  %.2f %.2f  %.2f %.2f" % (
            name, facing, len(users),
            min(i for i, lands in enumerate(stages, 1)
                for b in users if b.land in lands),
            "proposed" if name in proposed else "finished",
            *get_megabytes(kind, 4), *get_megabytes(kind, 2)))
    names = {n for n, _ in sets}
    four, two = add_up(sets, 4), add_up(sets, 2)
    out += ["# %d sets of %d names, %d buildings" % (
                len(sets), len(names), sum(len(u) for _, u in sets.values())),
            "# 4 texels per pixel: %.1f MB to download, %.1f MB decoded" % four,
            "# 2 texels per pixel: %.1f MB to download, %.1f MB decoded" % two]
    rest = {}
    for b in buildings:
        if b.kind not in SIZES:
            rest[b.kind] = rest.get(b.kind, 0) + 1
    out.append("# no design yet, drawn as a stretched plain, not counted: " + ", ".join(
        "%d %s" % (n, k) for k, n in sorted(rest.items())))
    return "\n".join(out) + "\n"
