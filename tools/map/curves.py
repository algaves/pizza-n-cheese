"""Curves as the game draws them, and how they lie on each other."""
import math

CELL = 40  # pixels; two crossing segments share or touch one


def trace(points, closed, step=8.0):
    """A centripetal Catmull-Rom curve, as src/game/road_curve.c."""
    count = len(points)

    def get(i):
        if closed or 0 <= i < count:
            return points[i % count]
        a, b = (points[0], points[1]) if i < 0 else (points[-1], points[-2])
        return (2 * a[0] - b[0], 2 * a[1] - b[1])

    def knot(a, b):
        return max(math.sqrt(math.dist(a, b)), 1e-3)

    out = []
    for i in range(count if closed else count - 1):
        a, b, c, d = get(i - 1), get(i), get(i + 1), get(i + 2)
        x, y, z = knot(a, b), knot(b, c), knot(c, d)
        leave, arrive = [], []
        for q in (0, 1):
            slope = (c[q] - b[q]) / y
            leave.append(y * ((b[q] - a[q]) / x + slope
                              - (c[q] - a[q]) / (x + y)))
            arrive.append(y * (slope + (d[q] - c[q]) / z
                               - (d[q] - b[q]) / (y + z)))
        parts = max(1, int(math.dist(b, c) / step))
        for j in range(parts):
            t = j / parts
            s = 1 - t
            out.append(tuple(
                s * s * ((1 + 2 * t) * b[q] + t * leave[q])
                + t * t * ((3 - 2 * t) * c[q] - s * arrive[q])
                for q in (0, 1)))
    out.append(points[0] if closed else points[-1])
    return out


def get_lengths(curve):
    """The distance along the curve to each of its samples."""
    out = [0.0]
    for a, b in zip(curve, curve[1:]):
        out.append(out[-1] + math.dist(a, b))
    return out


def get_box(curve):
    return (min(x for x, _ in curve), min(y for _, y in curve),
            max(x for x, _ in curve), max(y for _, y in curve))


def is_inside(curve, x, y):
    """Whether the point is inside a closed curve."""
    inside = False
    for (ax, ay), (bx, by) in zip(curve, curve[1:]):
        if (ay > y) != (by > y) and x < (bx - ax) * (y - ay) / (by - ay) + ax:
            inside = not inside
    return inside


def make_box(x, y, width, height, degrees=0.0):
    """Corners of a rectangle about its middle, turned clockwise on screen."""
    c = math.cos(math.radians(degrees))
    s = math.sin(math.radians(degrees))
    w, h = width / 2, height / 2
    return [(x + u * c - v * s, y + u * s + v * c)
            for u, v in ((-w, -h), (w, -h), (w, h), (-w, h))]


class Road:
    """A street with its curve, as wide as the first of its words."""

    def __init__(self, name, words, points, closed):
        self.name, self.words, self.closed = name, words, closed
        self.width = float(words.split()[0])
        self.set_points(points)

    def set_points(self, points):
        self.points = [(round(x, 1), round(y, 1)) for x, y in points]
        self.curve = trace(self.points, self.closed)


def _get_segment(road, k):
    """Its two ends and the part of it that counts: open ends reach on by
    half the road's width, as in src/game/traffic_cross.c."""
    a, b = road.curve[k], road.curve[k + 1]
    more = road.width / 2 / (math.dist(a, b) or 1)
    first = not road.closed and k == 0
    last = not road.closed and k == len(road.curve) - 2
    return a, b, -more if first else 0, 1 + more if last else 1


def _cross(a, i, b, j):
    """Where segment i of road a meets segment j of road b, or None."""
    p, p2, low, high = _get_segment(a, i)
    r, r2, low2, high2 = _get_segment(b, j)
    dx, dy = p2[0] - p[0], p2[1] - p[1]
    ex, ey = r2[0] - r[0], r2[1] - r[1]
    s = dx * ey - dy * ex
    if abs(s) < 1e-6:
        return None
    t = ((r[0] - p[0]) * ey - (r[1] - p[1]) * ex) / s
    u = ((r[0] - p[0]) * dy - (r[1] - p[1]) * dx) / s
    if not (low <= t < high and low2 <= u < high2):
        return None
    return {"roads": (a, b), "at": (i + t, j + u),
            "place": (p[0] + t * dx, p[1] + t * dy),
            "sine": abs(s) / math.hypot(dx, dy) / math.hypot(ex, ey)}


def find_crossings(roads):
    """Every place where the middles of two roads cross."""
    cells = {}
    for road in roads:
        q = road.curve
        for i in range(len(q) - 1):
            a, b, low, high = _get_segment(road, i)
            steps = max(1, int(math.dist(a, b) * (high - low) / CELL) + 1)
            seen = set()
            for k in range(steps + 1):
                t = low + (high - low) * k / steps
                seen.add((int((a[0] + (b[0] - a[0]) * t) // CELL),
                          int((a[1] + (b[1] - a[1]) * t) // CELL)))
            for cell in seen:
                cells.setdefault(cell, []).append((road, i))
    out, seen = [], set()
    for (cx, cy), here in cells.items():
        near = [v for dx in (-1, 0, 1) for dy in (-1, 0, 1)
                for v in cells.get((cx + dx, cy + dy), ())]
        for a, i in here:
            for b, j in near:
                key = (a.name, i, b.name, j)
                if a.name < b.name and key not in seen:
                    seen.add(key)
                    found = _cross(a, i, b, j)
                    if found:
                        out.append(found)
    out.sort(key=lambda c: c["place"])
    return out
