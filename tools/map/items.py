"""What the player picks up (docs/plans/map.md, "The format"), by rule."""
import math

from clearance import SOLID, get_distance_to_box
from curves import get_lengths

EVERY = 2600    # pixels of a road between two items
JUNCTION = 110  # and from an item to a crossing,
APART = 900     # to another item,
ROOM = 24       # and to anything solid
BEFORE = 40     # from a helm to its ramp's upper end, where nothing stands


def _is_free(x, y, buildings, props):
    return (all(get_distance_to_box((x, y), b.get_corners()) > ROOM
                for b in buildings if math.dist((b.x, b.y), (x, y)) < 260)
            and all(math.dist((u, v), (x, y)) > ROOM + SOLID.get(kind, 0)
                    for kind, u, v, _ in props))


def place_items(ground, roads, buildings, props, crossings, ramps):
    """Kind, x and y of each: fuel and wrenches by turns along the streets,
    in the middle of one half of the road, and a helm above each ramp."""
    items = [("helm", *map(round, r.get_place(-BEFORE)))
             for r in ramps if not r.sand]
    helms = len(items)
    for road in roads.values():
        far = get_lengths(road.curve)
        next_at = EVERY / 4
        for k in range(1, len(far)):
            if far[k] < next_at:
                continue
            (ax, ay), (bx, by) = road.curve[k - 1], road.curve[k]
            count = len(items) - helms
            side = (road.width / 4 if count % 4 < 2
                    else -road.width / 4) / math.dist((ax, ay), (bx, by))
            x = round(bx - (by - ay) * side)
            y = round(by + (bx - ax) * side)
            if (all(ground.get_land(x + u, y + v)
                    and not ground.is_low(x + u, y + v)
                    for u in (-40, 0, 40) for v in (-40, 0, 40))
                    and all(math.dist(c["place"], (x, y)) > JUNCTION
                            + max(r.width for r in c["roads"]) / 2
                            for c in crossings)
                    and all(math.dist(i[1:], (x, y)) > APART
                            for i in items[helms:])
                    and all(math.dist(i[1:], (x, y)) > 80
                            for i in items[:helms])
                    and _is_free(x, y, buildings, props)):
                items.append((("fuel", "wrench")[count % 2], x, y))
                next_at = far[k] + EVERY
    return items
