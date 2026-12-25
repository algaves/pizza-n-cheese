"""
Bends the sketched streets until every crossing is square.

The traffic can only follow turns of 45 px or more, and gets them where roads
cross at right angles, straight as far as their lanes' ends. So the streets
are treated as springy rods and each crossing as a rigid square cross that may
slide and turn, until all bend as gently as they can.
"""
import bisect
import math

from curves import Road, get_lengths

ROUNDS = 2500
CLEAR = 28  # a lane ends this far before the crossing road's edge
SPACE = 60  # pixels between the points of a rod


class Meeting:
    """A guest road that crosses a host; end is -1 where the guest starts
    there, 1 where it ends there and 0 where it goes through."""

    def __init__(self, guest, host, place, end):
        self.guest, self.host, self.place, self.end = guest, host, place, end


def _get_nearest(road, x, y):
    """The road's nearest place to a point, and the direction across it."""
    q, count = road.curve, len(road.curve)
    i = min(range(count), key=lambda k: (q[k][0] - x) ** 2 + (q[k][1] - y) ** 2)
    if road.closed:
        a, b = q[(i - 3) % (count - 1)], q[(i + 3) % (count - 1)]
    else:
        a, b = q[max(i - 3, 0)], q[min(i + 3, count - 1)]
    length = math.dist(a, b)
    j = i + 1 if i + 1 < count else i - 1
    # Off the sample: the game finds a crossing right on one twice.
    t = 0.37 if 0 < i < count - 1 or road.closed else 0
    return ((q[i][0] + (q[j][0] - q[i][0]) * t,
             q[i][1] + (q[j][1] - q[i][1]) * t),
            (-(b[1] - a[1]) / length, (b[0] - a[0]) / length))


def _get_arms(reach, gap, shared):
    """Where the road needs points beside a crossing to be straight there."""
    room = gap / 2 - 4 if shared else gap - 60
    if room > reach + 50:
        arms = (reach * 0.5, reach, reach + 50)
    elif room > reach + 4:
        arms = (reach * 0.55, reach + 4)
    else:
        arms = (room * 0.5, room)
    return [v for v in arms if v > 0]


def _lay(name, words, items, closed, roads, meetings):
    """The road with its crossings straight, as a first guess."""
    width = float(words.split()[0])
    found = {k: _get_nearest(roads[i[0]], i[1], i[2])
             for k, i in enumerate(items) if len(i) == 3}
    rough = [found[k][0] if k in found else i for k, i in enumerate(items)]
    points, last = [], len(items) - 1
    for k, item in enumerate(items):
        if k not in found:
            points.append(item)
            continue
        host = roads[item[0]]
        (x, y), (nx, ny) = found[k]
        a, b = rough[max(k - 1, 0)], rough[min(k + 1, last)]
        if (b[0] - a[0]) * nx + (b[1] - a[1]) * ny < 0:
            nx, ny = -nx, -ny
        end = -1 if k == 0 else 1 if k == last else 0
        meetings.append(Meeting(name, item[0], (x, y), end))
        reach = host.width / 2 + CLEAR
        # A wide end stays inside a narrow host.
        back = max(0, (width - host.width) / 2)
        at = []
        if end != -1:
            gap = math.dist((x, y), rough[k - 1])
            at += [-v - back
                   for v in reversed(_get_arms(reach, gap, k - 1 in found))]
        if end != 0:
            at.append(-back * end)
        if end != 1:
            gap = math.dist((x, y), rough[k + 1])
            at += [v + back for v in _get_arms(reach, gap, k + 1 in found)]
        points += [(x + nx * v, y + ny * v) for v in at]
    roads[name] = Road(name, words, points, closed)


class _Node:
    """A point of a rod; those of a cross know it, and their place on it."""

    def __init__(self, place, cross=None, arm=0.0, reach=0.0, back=0.0, end=0):
        self.x, self.y = place
        self.x0, self.y0 = place
        self.cross, self.arm, self.reach = cross, arm, reach
        self.back, self.end = back, end
        self.bend = (0.0, 0.0)


def _find_stops(road, roads, meetings):
    """The road's crossings along it: distance, index, reach, end, back."""
    q, lengths = road.curve, get_lengths(road.curve)
    stops = []
    for k, m in enumerate(meetings):
        if road.name not in (m.guest, m.host):
            continue
        other = roads[m.host if road.name == m.guest else m.guest]
        i = min(range(len(q)), key=lambda n: math.dist(q[n], m.place))
        end = m.end if road.name == m.guest else 0
        if road.name == m.host and not road.closed:
            end = (-1 if lengths[i] < 20
                   else 1 if lengths[-1] - lengths[i] < 20 else 0)
        stops.append([lengths[i], k, other.width / 2 + 56, end,
                      max(0, (road.width - other.width) / 2)])
    stops.sort()
    arms = []
    for j, stop in enumerate(stops):  # no longer than their half of the gap
        beside = []
        if j or road.closed:
            beside.append(stops[j - 1])
        if j + 1 < len(stops) or road.closed:
            beside.append(stops[(j + 1) % len(stops)])
        arm = 52
        for other in beside:
            gap = abs(other[0] - stop[0])
            if road.closed:
                gap = min(gap, lengths[-1] - gap)
            arm = min(arm, max(41, (gap - other[2] - stop[2] + 112) / 2 - 5))
        arms.append(arm)
    for stop, arm in zip(stops, arms):
        stop[2] += arm - 56
    return stops


def _make_rod(road, roads, meetings):
    q, lengths = road.curve, get_lengths(road.curve)
    stops = _find_stops(road, roads, meetings)
    rod = []

    def get_place(s):
        if road.closed:
            s %= lengths[-1]
        i = max(0, min(bisect.bisect(lengths, s) - 1, len(q) - 2))
        t = (s - lengths[i]) / (lengths[i + 1] - lengths[i] or 1)
        return (q[i][0] + (q[i + 1][0] - q[i][0]) * t,
                q[i][1] + (q[i + 1][1] - q[i][1]) * t)

    def fill(s, to):
        count = round((to - s) / SPACE)
        for j in range(1, count):
            rod.append(_Node(get_place(s + (to - s) * j / count)))

    for j, (s, k, reach, end, back) in enumerate(stops):
        if j:
            fill(stops[j - 1][0] + stops[j - 1][2], s - reach)
        arms = (-reach, -reach / 2, 0, reach / 2, reach)
        for arm in arms[2:] if end == -1 else arms[:3] if end == 1 else arms:
            rod.append(_Node(get_place(s + arm), k, arm, reach, back, end))
    if road.closed:
        fill(stops[-1][0] + stops[-1][2],
             stops[0][0] + lengths[-1] - stops[0][2])
    return rod


def _make_crosses(rods, meetings):
    """For each crossing its nodes, with their places on the square cross."""
    crosses = []
    for k, m in enumerate(meetings):
        own = [n for n in rods[m.guest] if n.cross == k]
        host = [n for n in rods[m.host] if n.cross == k]
        a = (own[-1].x - own[0].x, own[-1].y - own[0].y)
        b = (host[-1].x - host[0].x, host[-1].y - host[0].y)
        side = 1 if a[0] * b[1] - a[1] * b[0] > 0 else -1
        crosses.append([(n, n.arm, 0.0) for n in own]
                       + [(n, 0.0, n.arm * side) for n in host])
    return crosses


def _find_neighbours(rods, roads, meetings):
    """Crossings that follow each other on a road, and the room they need."""
    out = []
    for name, rod in rods.items():
        middles = [n for n in rod if n.cross is not None and n.arm == 0]
        pairs = list(zip(middles, middles[1:]))
        if roads[name].closed:
            pairs.append((middles[-1], middles[0]))
        for a, b in pairs:
            widths = 0
            for n in (a, b):
                m = meetings[n.cross]
                widths += roads[m.host if m.guest == name else m.guest].width
            out.append((a, b, widths / 2 + 95))
    return out


def _push_apart(neighbours, crosses):
    for a, b, need in neighbours:
        dx, dy = b.x - a.x, b.y - a.y
        length = math.hypot(dx, dy)
        if length < need:
            push = 0.3 * (need - length) / length
            for cross, s in ((a.cross, -push), (b.cross, push)):
                for n, _, _ in crosses[cross]:
                    n.x += dx * s
                    n.y += dy * s


def _straighten(rod, closed):
    count = len(rod)
    inner = range(0 if closed else 1, count if closed else count - 1)
    for i in inner:
        a, b, c = rod[i - 1], rod[i], rod[(i + 1) % count]
        u = math.hypot(b.x - a.x, b.y - a.y) + 1e-3
        v = math.hypot(c.x - b.x, c.y - b.y) + 1e-3
        w = u / (u + v)
        force = min(4, SPACE * SPACE / (u * v))  # bend, not sag
        b.bend = ((a.x + (c.x - a.x) * w - b.x) * force,
                  (a.y + (c.y - a.y) * w - b.y) * force)
    for i in inner:
        b = rod[i]
        if b.cross is None:  # evenly spaced along the rod
            a, c = rod[i - 1], rod[(i + 1) % count]
            u = math.hypot(b.x - a.x, b.y - a.y)
            v = math.hypot(c.x - b.x, c.y - b.y)
            s = 0.25 * (v - u) / (math.hypot(c.x - a.x, c.y - a.y) + 1)
            dx, dy = c.x - a.x, c.y - a.y
            b.x += dx * s
            b.y += dy * s
    for i, n in enumerate(rod):
        if closed or 0 < i < count - 1:
            p, o, k = rod[i - 1].bend, rod[(i + 1) % count].bend, 0.12
        else:
            p = o = rod[1].bend if i == 0 else rod[-2].bend
            k = 0.1
        # The last term keeps it near the sketch.
        n.x += k * (n.bend[0] - (p[0] + o[0]) / 2) + (n.x0 - n.x) * 0.0004
        n.y += k * (n.bend[1] - (p[1] + o[1]) / 2) + (n.y0 - n.y) * 0.0004


def _square(cross):
    """Moves the nodes to the nearest rigid copy of their cross."""
    count = len(cross)
    px = sum(n.x for n, _, _ in cross) / count
    py = sum(n.y for n, _, _ in cross) / count
    qx = sum(u for _, u, _ in cross) / count
    qy = sum(v for _, _, v in cross) / count
    s = t = 0.0
    for n, u, v in cross:
        x, y, u, v = n.x - px, n.y - py, u - qx, v - qy
        s += u * x + v * y
        t += u * y - v * x
    length = math.hypot(s, t)
    s, t = s / length, t / length
    for n, u, v in cross:
        u, v = u - qx, v - qy
        n.x = px + s * u - t * v
        n.y = py + t * u + s * v


def _write_points(road, rod):
    """The fewest points that say where the rod lies."""
    out = []  # place, whether it is free of a crossing
    for i, n in enumerate(rod):
        if n.cross is None:
            out.append(((n.x, n.y), True))
            continue
        if (n.arm == 0 and not n.end) or 0 < abs(n.arm) < n.reach:
            continue  # a sample right on a crossing is found twice
        if n.arm == 0:
            other, move = rod[i + 1] if n.end == -1 else rod[i - 1], n.back
        else:
            other, move = rod[i - 1] if n.arm > 0 else rod[i + 1], -2
        length = math.hypot(n.x - other.x, n.y - other.y)
        if n.arm < 0:
            move = 0
        out.append(((n.x + (other.x - n.x) * move / length,
                     n.y + (other.y - n.y) * move / length), False))
    for i in range(len(out) - 1, 0, -1):  # arms that nearly touch share an end
        (a, free_a), (b, free_b) = out[i - 1], out[i]
        if not free_a and not free_b and math.dist(a, b) < 45:
            out[i - 1:i + 1] = [
                (((a[0] + b[0]) / 2, (a[1] + b[1]) / 2), False)]
    i = 1
    while i < len(out) - 1:  # drop what a longer span says as well
        a, b, c = out[i - 1][0], out[i][0], out[i + 1][0]
        length = math.dist(a, c)
        off = abs((c[0] - a[0]) * (b[1] - a[1])
                  - (c[1] - a[1]) * (b[0] - a[0])) / length
        if out[i][1] and length < 260 and off < 3.5:
            del out[i]
        i += 1
    road.set_points([p for p, _ in out])


def settle(streets):
    """Takes the sketch of streets.py and returns the roads by name."""
    roads, meetings = {}, []
    for name, words, items, closed in streets:
        _lay(name, words, items, closed, roads, meetings)
    rods = {n: _make_rod(r, roads, meetings) for n, r in roads.items()}
    crosses = _make_crosses(rods, meetings)
    neighbours = _find_neighbours(rods, roads, meetings)
    for _ in range(ROUNDS):
        _push_apart(neighbours, crosses)
        for name, rod in rods.items():
            _straighten(rod, roads[name].closed)
        for cross in crosses:
            _square(cross)
    for name, rod in rods.items():
        _write_points(roads[name], rod)
    return roads
