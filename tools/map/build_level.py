"""
Writes the level files of the big map, one for each stage of its building.

    python3 -B tools/map/build_level.py OUT_DIR [--buildings N] [--no-props]
        [--texels 2]

OUT_DIR gets stage_1_old_crust.txt to stage_5_north.txt; each has all of the
stage before. The last one is the whole map. building_sets.txt there lists the
pictures of buildings they use, all of them in assets/buildings/ (pictures.py).
--buildings keeps only the N most important ones (682). --texels 2 is only for
planning: it uses the sets that would fit if roofs had 2 texels per pixel, and
most of those do not exist. The format and the reasons are in docs/plans/map.md.
Needs only Python 3.8 and takes about half a minute.

What to edit: coasts.py (land; plots.py only to move buildings), streets.py
(roads), places.py (grounds, piers, ramps, landmarks, stages), sea_routes.py (the
boats' ways), and the tables at the tops of buildings.py, props.py and items.py.
Never the files it writes. It ends with status 1 if check_level.py finds
something wrong; then run the game's traffic tests on the result as well.
"""
import argparse
import os
import sys

from buildings import FORECOURTS, PAD, place_buildings, thin
from check_level import (check_buildings, check_counts,
                         check_crossings, check_forecourts,
                         check_props, check_roads, check_shores,
                         check_sides, find_beaches)
from curves import Road, find_crossings, trace
from ground import Ground, find_bridges, find_spans, get_lands
from items import place_items
from pictures import (check_sets, use_pictures, wish_pictures,
                      write_sets)
from places import AREAS, CUTS, PARKED, PATHS, SPANS, SPLITS, STAGES
from plots import PLOTS
from props import DRAWN, place_props
from ramps import check_ramps, get_ramps
from sea_routes import ROUTES, check_routes
from settle import settle
from streets import STREETS

TRAFFIC = 48  # around the player, not in the whole map
PEOPLE = 192  # pedestrians alive around the camera at most
# Of DESIGN.md's "People", at most 10: some 6 MB of pictures each, swimmer 9.5
# and the others in swimwear 19. Those three live on the beaches.
CAST = ("student sunhat kid scarf chef_man police_woman postal_man "
        "swimmer twopiece strawhat")


def cut_road(road, host, lands, ground):
    """The part of the road on one side of its crossing with the host that
    only touches these lands; None if neither does."""
    for c in find_crossings([road, host]):
        at = c["at"][c["roads"].index(road)]
        where = [min(range(len(road.curve)),
                     key=lambda i: abs(road.curve[i][0] - p[0])
                     + abs(road.curve[i][1] - p[1])) for p in road.points]
        before = [p for p, i in zip(road.points, where) if i < at]
        after = [p for p, i in zip(road.points, where) if i > at]
        for points in (before + [c["place"]], [c["place"]] + after):
            part = Road(road.name, road.words, points, False)
            if set(get_lands(part, ground)) <= lands:
                return part
    return None


def choose_roads(roads, lands, ground):
    out = {}
    for name, road in roads.items():
        if set(get_lands(road, ground)) <= lands:
            out[name] = road
        elif name in CUTS:
            part = cut_road(road, roads[CUTS[name]], lands, ground)
            if part:
                out[name] = part
    return out


def _write_points(out, points):
    out += [" ".join("%g" % round(v, 1) for v in p) for p in points]


def write_level(stage, lands, roads, buildings, props, ground, ramps, items):
    """The text of a level, and how much there is of everything."""
    def is_here(points, closed):
        return any(ground.get_land(x, y) in lands
                   for x, y in trace(points, closed, 40))

    coasts = [c for n, c in ground.coasts.items() if n in lands]
    areas = [a for a in AREAS if is_here(a[1], True)]
    paths = [p for p in PATHS if is_here(p[2], False)]
    paths += [("concrete", *b.get_apron()) for b in buildings
              if b.kind in FORECOURTS]
    out = ["# %s. Written by tools/map/build_level.py: do not edit." % stage,
           "# The format is in docs/plans/map.md. y down, 9 px = 1 m.",
           "", "traffic %d" % TRAFFIC, "people %d %s" % (PEOPLE, CAST), "events on",
           "sea", "", "# Land: x, y, beach"]
    for coast in coasts:
        out += ["# " + coast.name, "island " + coast.surface]
        _write_points(out, coast.points)
        out.append("close")
    out += ["", "# Grounds"]
    for surface, points in areas:
        out.append("area " + surface)
        _write_points(out, points)
        out.append("close")
    for surface, width, points in paths:
        out.append("path %d %s" % (width, surface))
        _write_points(out, points)
        out.append("end")
    out += ["", "# Streets"]
    for road in roads.values():
        out += ["# " + road.name, "road " + road.words]
        _write_points(out, road.points)
        out.append("close" if road.closed else "end")
    out += ["", "# Clear spans, for boats to pass under: a point on each bridge"]
    for (name, a, b), run in find_spans(roads.values(), ground):
        out.append("span %d %d  # %s, %s to %s" % (*run[len(run) // 2], name,
                                                   a, b))
    out += ["", "# Junctions where each way of a street has its own green"]
    for c in find_splits(ground.crossings):
        out.append("split %d %d  # %s, %s" % (*map(round, c["place"]),
                                              *get_split(c)))
    out += ["", "# Buildings: type, middle, angle (0 faces south, 90 west)"]
    for b in buildings:
        out.append("building %s %d %d angle %d" % (b.name, b.x, b.y, b.degrees))
    out += ["", "# Vehicles left standing"]
    parked = [p for p in PARKED if ground.get_land(p[1], p[2]) in lands]
    out += ["parked %s %d %d %d" % p for p in parked]
    if props:
        out += ["", "# Props"]
        out += ["prop %s %d %d" % p[:3] + (" %d" % p[3] if p[3] else "")
                for p in props]
    if ramps:
        out += ["", "# Ramps and mounds of sand down to the beaches"]
        out += map(str, ramps)
    out += ["", "# Boats that sail: which, how many, and their way"]
    for boat, count, points in ROUTES:
        out.append("route %s %d" % (boat, count))
        _write_points(out, points)
        out.append("close")
    if items:
        out += ["", "# Items for the player to take"]
        out += ["item %s %d %d" % i for i in items]
    text = "\n".join(out) + "\n"
    outlines = [c.points for c in coasts] + [a[1] for a in areas]
    counts = {"roads": len(roads), "islands": len(coasts),
              "areas": len(areas), "paths": len(paths),
              "points in a road": max(len(r.points) for r in roads.values()),
              "points in an outline": max(map(len, outlines)),
              "crossings": len(find_crossings(roads.values())),
              "buildings": len(buildings), "props": len(props),
              "items": len(items),
              "bytes": len(text)}
    return text, counts


def report(roads, buildings, props, ground):
    """What the plan's tables need, for the whole map."""
    def count(names):
        total = {}
        for n in names:
            total[n] = total.get(n, 0) + 1
        return ", ".join("%d %s" % (v, k) for k, v in sorted(
            total.items(), key=lambda t: -t[1]))

    print("types:", count(b.kind for b in buildings))
    print("districts:", count(b.district for b in buildings))
    print("props:", count(p[0] for p in props))
    print("props awaiting art:", count(p[0] for p in props
                                       if p[0] not in DRAWN))
    for land, (x, y), length, width in find_beaches(ground):
        print("beach: %s, middle %.0f %.0f, %.0f px long, at least %.0f "
              "deep" % (land, x, y, length, width))
    for road in roads.values():
        for a, b, run in find_bridges(road, ground):
            length = sum(abs(complex(q[0] - p[0], q[1] - p[1]))
                         for p, q in zip(run, run[1:]))
            print("bridge: %s, %s to %s, %.0f x %.0f px, %.0f %.0f to "
                  "%.0f %.0f, %s" % (
                      road.name, a, b, length, road.width, *run[0], *run[-1],
                      "a clear span" if (road.name, a, b) in SPANS
                      else "on supports"))


def get_split(crossing):
    """What SPLITS calls it, or None."""
    a, b = (r.name for r in crossing["roads"])
    return ((a, b) if (a, b) in SPLITS else
            (b, a) if (b, a) in SPLITS else None)


def find_splits(crossings):
    return [c for c in crossings if get_split(c)]


def main():
    parser = argparse.ArgumentParser(description="Writes the map's levels.")
    parser.add_argument("out_dir")
    parser.add_argument("--buildings", type=int, default=682, metavar="N")
    parser.add_argument("--no-props", action="store_true")
    parser.add_argument("--texels", type=int, choices=(2, 4), default=4)
    options = parser.parse_args()

    roads = settle(STREETS)
    ground = Ground(roads)
    buildings = place_buildings(Ground(roads, PLOTS), roads)
    taken = ground.taken
    for b in buildings:
        taken.fill(b.get_corners(PAD))
        if b.get_forecourt():
            taken.fill(b.get_forecourt())
    buildings = thin(buildings, options.buildings)
    if options.texels == 4:
        use_pictures(buildings)
    else:
        wish_pictures(buildings, options.texels)
    os.makedirs(options.out_dir, exist_ok=True)
    problems = list(check_buildings(buildings, roads))
    problems += check_crossings(ground.crossings, ground)
    problems += check_shores(ground, roads, buildings)
    problems += check_sides(roads, ground)
    if options.texels == 4:
        problems += check_sets(buildings)
    lands, stages = set(), []
    for number, (name, more) in enumerate(STAGES, 1):
        lands |= set(more)
        stages.append(set(lands))
        here = choose_roads(roads, lands, ground)
        ramps = get_ramps(lands, ground)
        crossings = ground.crossings = find_crossings(here.values())
        standing = [b for b in buildings if b.land in lands]
        props = ([] if options.no_props
                 else place_props(ground, here, standing, taken, lands,
                                  ramps))
        items = ([] if options.no_props
                 else place_items(ground, here, standing, props, crossings,
                                  ramps))
        text, counts = write_level(
            "Stage %d, %s" % (number, name.replace("_", " ")), lands, here,
            standing, props, ground, ramps, items)
        problems += ["stage %d: %s" % (number, p) for p in
                     (*check_roads(here, crossings), *check_counts(counts),
                      *check_props(props, here, standing, ground),
                      *check_forecourts(standing, here, props, PARKED),
                      *check_ramps(ramps, ground, here.values(), standing,
                                   props),
                      *check_routes(ground, here.values(), ramps, props))]
        path = os.path.join(options.out_dir,
                            "stage_%d_%s.txt" % (number, name))
        with open(path, "w", encoding="ascii", newline="\n") as file:
            file.write(text)
        print("%s: %s" % (os.path.basename(path), ", ".join(
            "%d %s" % (v, k) for k, v in counts.items())))
    lost = SPANS - {n for n, _ in find_spans(roads.values(), ground)}
    problems += ["no bridge is %s, %s to %s" % n for n in sorted(lost)]
    lost = set(SPLITS) - {get_split(c) for c in find_splits(ground.crossings)}
    problems += ["%s does not cross %s" % n for n in sorted(lost)]
    sets = write_sets(buildings, stages, options.texels)
    with open(os.path.join(options.out_dir, "building_sets.txt"), "w",
              encoding="ascii", newline="\n") as file:
        file.write(sets)
    print(sets, end="")
    report(roads, buildings, props, ground)
    for p in problems:
        print("wrong:", p, file=sys.stderr)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
