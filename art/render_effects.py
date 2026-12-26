"""Writes the pictures of DESIGN.md "Tracks and wakes": tracks.png and spray.png.

    python3 art/render_effects.py [OUT_DIR] [tracks] [spray]   # assets/sprites

Plain python3, no modules beyond the standard library; the same bytes each
time. About two minutes. Straight alpha, and every texel carries a colour of
its row, also the transparent ones, so that filtering leaves no rim. Nothing is
lit from a side: tracks turn, and what is thrown stays upright on the screen.
"""

import math
import os
import random
import struct
import sys
import zlib

TAU = 2 * math.pi


def smooth(a, b, x):
    t = min(max((x - a) / (b - a), 0.0), 1.0)
    return t * t * (3 - 2 * t)


def mix(a, b, t):
    return tuple(p + (q - p) * t for p, q in zip(a, b))


def rgb(text):
    return tuple(int(text[i:i + 2], 16) for i in (0, 2, 4))


class Noise:
    """Smooth value noise in 3D, 0 to 1; it repeats along x every `period`."""

    def __init__(self, seed, period=4096):
        r = random.Random(seed)
        self.v = [r.random() for _ in range(4096)]
        self.period = period

    def __call__(self, x, y, z=0.0):
        i, j, k = math.floor(x), math.floor(y), math.floor(z)
        a, b, c = (t * t * (3 - 2 * t) for t in (x - i, y - j, z - k))
        v, p = self.v, self.period
        i0, i1 = i % p * 73, (i + 1) % p * 73
        j0, j1 = j * 179, j * 179 + 179
        k0, k1 = k * 283, k * 283 + 283

        def plane(m):
            top = v[(i0 + j0 + m) & 4095] * (1 - a) + v[(i1 + j0 + m) & 4095] * a
            low = v[(i0 + j1 + m) & 4095] * (1 - a) + v[(i1 + j1 + m) & 4095] * a
            return top + (low - top) * b
        return plane(k0) * (1 - c) + plane(k1) * c


class Layers:
    """One texel, painted from the bottom up."""

    def __init__(self, colour):
        self.colour, self.alpha = colour, 0.0

    def add(self, colour, alpha):
        alpha = min(max(alpha, 0.0), 1.0)
        if alpha <= 0:
            return
        total = alpha + self.alpha * (1 - alpha)
        self.colour = mix(self.colour, colour, alpha / total)
        self.alpha = total


def write_png(path, width, height, texels):
    def chunk(kind, body):
        return (struct.pack(">I", len(body)) + kind + body +
                struct.pack(">I", zlib.crc32(kind + body)))
    raw = bytearray()
    for y in range(height):
        # each byte less the one above it, or beside it: smaller files
        row = texels[y * width * 4:(y + 1) * width * 4]
        up = texels[(y - 1) * width * 4:y * width * 4] if y else bytes(len(row))
        left = bytes(4) + row[:-4]
        ways = [bytes((a - b) & 255 for a, b in zip(row, o))
                for o in (bytes(len(row)), left, up)]
        best = min(range(3), key=lambda i: sum(min(b, 256 - b) for b in ways[i]))
        raw += bytes((best,)) + ways[best]
    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(
            ">IIBBBBB", width, height, 8, 6, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b""))


# ---------------------------------------------------------------- the tracks
# A row is one strip, 96 texels (48 px) long and 8 px wide, whose ends join;
# a piece of track takes the next quarter of it. s runs along, y across, both
# in texels, y from the middle.

LONG, HIGH = 96, 16


def bars(s, every, y, slant):
    """Tread: 1 on a lug, 0 between two; symmetric about the middle."""
    t = ((s + slant * abs(y)) / every) % 1.0
    return smooth(.10, .28, t) * smooth(.90, .72, t)


class Strips:
    def __init__(self):
        self.fine = Noise(5, 24)    # of 4 texels
        self.mid = Noise(6, 12)     # of 8
        self.long = Noise(7, 6)     # of 16 along, thin across

    def noises(self, s, y):
        return (self.fine(s / 4, y / 4 + 50), self.mid(s / 8, y / 6 + 90),
                self.long(s / 16, y / 1.7 + 200))

    def rubber(self, p, s, y, n):
        # denser at the tyre's two shoulders, in long streaks
        a = abs(y)
        body = smooth(4.4, 3.0, a) * (.62 + .30 * smooth(1.0, 3.0, a))
        p.add(rgb("1B1C21"), body * (.72 + .5 * (n[2] - .5)))

    def sand(self, p, s, y, n):
        a = abs(y) + 1.2 * (n[1] - .5)
        p.add(rgb("F9EBC9"), .78 * smooth(6.9, 5.4, a) * smooth(2.8, 4.4, a))
        p.add(rgb("9A7A49"), .58 * smooth(4.3, 2.4, a))
        p.add(rgb("7F6239"), .30 * smooth(3.2, 2.2, a) *
              (1 - bars(s, 8, y, .8)))

    def sand_deep(self, p, s, y, n):
        a = abs(y) + 2.6 * (n[1] - .5) + 1.0 * (n[0] - .5)
        p.add(rgb("FBEFD0"), .88 * smooth(7.4, 6.0, a) * smooth(3.4, 5.0, a))
        p.add(rgb("8C6C3E"), .74 * smooth(5.0, 3.0, a))
        p.add(rgb("6C5230"), .45 * smooth(2.6, .4, a) * (.4 + n[2]))

    def grass(self, p, s, y, n):
        a = abs(y) + 1.4 * (n[1] - .5)
        p.add(rgb("41602C"), .34 * smooth(5.6, 4.4, a) * smooth(2.4, 3.8, a))
        p.add(rgb("B4C784"), .60 * smooth(4.4, 2.6, a) * (.62 + .7 * (n[2] - .2)))

    def torn(self, p, s, y, n):
        a = abs(y) + 3.4 * (n[1] - .5) + 1.6 * (n[0] - .5)
        p.add(rgb("3F5A2A"), .60 * smooth(7.2, 5.6, a))
        p.add(rgb("6E4C31"), .92 * smooth(5.6, 4.0, a))
        p.add(rgb("96704B"), .75 * smooth(.56, .74, n[0]) * smooth(4.6, 3.0, a))
        p.add(rgb("442D1D"), .55 * smooth(.5, .28, n[2]) * smooth(4.0, 2.0, a))

    def dirt(self, p, s, y, n):
        a = abs(y) + 1.2 * (n[1] - .5)
        p.add(rgb("BE9B75"), .62 * smooth(6.6, 5.2, a) * smooth(3.0, 4.4, a))
        p.add(rgb("6B4C33"), .46 * smooth(4.4, 2.8, a))
        p.add(rgb("4E3624"), .46 * smooth(4.0, 3.0, a) * bars(s, 8, y, .9))

    def mud(self, p, s, y, n):
        a = abs(y) + 1.8 * (n[1] - .5)
        p.add(rgb("8A6850"), .74 * smooth(7.2, 5.8, a) * smooth(3.4, 4.8, a))
        p.add(rgb("33231A"), .84 * smooth(4.9, 3.4, a))
        p.add(rgb("7A5C46"), .66 * smooth(3.8, 2.8, a) * bars(s, 12, y, 1.1))
        p.add(rgb("A9B4B4"), .40 * smooth(1.5, .3, abs(y)) *
              smooth(.52, .72, n[1]))

    def gravel(self, p, s, y, n):
        a = abs(y) + 2.4 * (n[1] - .5)
        p.add(rgb("55524F"), .55 * smooth(4.8, 3.2, a))
        p.add(rgb("D8D4CC"), .80 * smooth(6.8, 5.0, a) * smooth(3.0, 4.6, a) *
              smooth(.38, .56, n[0]))
        p.add(rgb("A5A19B"), .55 * smooth(3.4, 2.0, a) * smooth(.5, .66, n[0]))

    def ice(self, p, s, y, n):
        a = abs(abs(y) - 2.1)
        p.add(rgb("FFFFFF"), .30 * smooth(5.2, 2.5, abs(y)) * (.5 + n[0]))
        p.add(rgb("7FA6BC"), .45 * smooth(1.9, 1.1, a))
        p.add(rgb("FFFFFF"), .90 * smooth(1.2, .5, a) * (.55 + .6 * n[2]))

    def wet(self, p, s, y, n):
        a = abs(y) + 1.6 * (n[1] - .5)
        p.add(rgb("23272E"), .44 * smooth(4.8, 3.2, a) * (.75 + .4 * n[2]))
        p.add(rgb("23272E"), .22 * smooth(3.6, 2.6, a) * bars(s, 8, y, .9))

    def dirty(self, p, s, y, n):
        a = abs(y) + 1.4 * (n[1] - .5)
        p.add(rgb("5D4331"), .72 * smooth(4.3, 3.2, a) * bars(s, 8, y, .9) *
              smooth(.30, .52, n[1] * .6 + n[0] * .4))
        p.add(rgb("5D4331"), .24 * smooth(4.6, 3.2, a))

    def foam(self, p, s, y, n):
        # the crest of a bow wave: its front, crisp, is at the top (y < 0)
        edge = -4.6 + 2.0 * (n[1] - .5)
        back = smooth(6.6, -2.0, y)
        lace = smooth(.30 + .36 * smooth(-3, 6, y), .62 + .30 * smooth(-3, 6, y),
                      .6 * n[0] + .4 * n[1] + .12)
        p.add(rgb("6DB9C2"), .50 * smooth(edge - .5, edge + 1.6, y) * back)
        p.add(rgb("F2F8F4"), .95 * smooth(edge, edge + 1.1, y) *
              max(smooth(edge + 4.6, edge + 1.8, y), lace * back))

    def ripple(self, p, s, y, n):
        # the same in calm water: a pale back and a dark trough behind it
        m = y + 1.4 * (n[1] - .5)
        p.add(rgb("123F58"), .40 * math.exp(-((m - 2.6) / 1.9) ** 2))
        p.add(rgb("D3EDF0"), .74 * math.exp(-((m + 1.6) / 1.25) ** 2) *
              (.6 + .6 * n[2]))


STRIPS = ("rubber sand sand_deep grass torn dirt mud gravel ice wet dirty foam "
          "ripple").split()


def tracks(path):
    paint, texels = Strips(), bytearray()
    height = 16 * HIGH      # three rows are left empty
    for row in range(16):
        name = STRIPS[row] if row < len(STRIPS) else None
        base = {"foam": "F2F8F4", "ripple": "D3EDF0"}.get(name)
        for y in range(HIGH):
            for s in range(LONG):
                total, colours, weight = 0.0, [0.0] * 3, 1e-9
                if name:
                    for k in range(4):   # four samples a texel
                        px, py = s + .25 + .5 * (k & 1), y - 7.75 + .5 * (k >> 1)
                        p = Layers(rgb(base) if base else (128, 128, 128))
                        getattr(paint, name)(p, px, py, paint.noises(px, py))
                        # the outermost texels are empty, or rows would mix
                        a = p.alpha * smooth(7.6, 6.4, abs(py))
                        total += a / 4
                        w = a + 1e-6
                        colours = [c + w * q for c, q in zip(colours, p.colour)]
                        weight += w
                texels += bytes(int(c / weight + .5) for c in colours)
                texels.append(int(total * 255 + .5))
    bleed(texels, LONG, height, LONG, HIGH)
    write_png(path, LONG, height, bytes(texels))


def bleed(texels, width, height, cell_w, cell_h):
    """Gives the empty texels of a cell the colour of the nearest visible one,
    found by growing it a texel at a time; then, its mean."""
    for top in range(0, height, cell_h):
        for left in range(0, width, cell_w):
            at = {(x, y): 4 * ((top + y) * width + left + x)
                  for y in range(cell_h) for x in range(cell_w)}
            known = {k for k, i in at.items() if texels[i + 3] > 2}
            if not known:
                continue
            mean = [sum(texels[at[k] + c] for k in known) / len(known)
                    for c in range(3)]
            edge = known
            for _ in range(4):
                grown = {}
                for x, y in edge:
                    for q in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                        if q in at and q not in known:
                            grown.setdefault(q, texels[at[(x, y)]:at[(x, y)] + 3])
                for q, c in grown.items():
                    texels[at[q]:at[q] + 3] = c
                known, edge = known | set(grown), set(grown)
            for k in set(at) - known:
                texels[at[k]:at[k] + 3] = bytes(int(m + .5) for m in mean)


# ---------------------------------------------------- what flies, and foam
# 12 ages (columns, 0 to 1) by 16 rows of 64 texel cells.

CELL, AGES, REACH = 64, 12, 30.0


def bits(seed, count, spread, size, colours, haze, haze_alpha, grow=1.0,
         start=.25):
    """Pieces thrown out from the middle, each a small rounded body lit from
    overhead, in a cloud of their own dust."""
    r = random.Random(seed)
    pieces = []
    for i in range(count):
        a = i * 2.39996 + r.uniform(-.5, .5)     # evenly round
        pieces.append((a, math.sqrt(r.uniform(.03, 1)), r.uniform(*size),
                       r.choice(colours), r.uniform(.75, 1.25), r.random()))
    noise = Noise(seed + 1)

    def paint(p, x, y, age):
        d = math.hypot(x, y)
        go = start + (1 - start) * (1 - (1 - age) ** 2)
        if haze_alpha:
            n = noise(x / 11, y / 11, age * 2)
            wide = 12 + 17 * go
            p.add(haze, haze_alpha * smooth(wide, wide * .15, d) *
                  (.45 + n) * (1 - smooth(.25, 1, age)))
        for a, far, big, colour, pace, late in pieces:
            f = far * spread * go * pace
            f = min(f, REACH - big - 1)
            cx, cy = f * math.cos(a), f * math.sin(a)
            # up and down again: largest in the middle of its flight
            s = big * (1 + .35 * math.sin(math.pi * age)) * grow
            if abs(x - cx) > s + 1 or abs(y - cy) > s + 1:
                continue
            q = math.hypot(x - cx, y - cy)
            gone = 1 - smooth(.55 + .3 * late, .75 + .25 * late, age)
            light = .80 + .30 * smooth(s * 1.1, s * .2, q)
            p.add(tuple(min(c * light, 255) for c in colour),
                  smooth(s + .6, s - .6, q) * gone)
    return paint


def cloud(seed, colour, peak):
    """Dust, smoke and powder: soft, breaking up as it grows old."""
    noise, r = Noise(seed), random.Random(seed)
    lobes = [(0, 0, 21, .9)] + [
        (13 * math.cos(a), 13 * math.sin(a), r.uniform(10, 13), .65)
        for a in (i * TAU / 6 + r.uniform(-.3, .3) for i in range(6))]

    def paint(p, x, y, age):
        d = math.hypot(x, y)
        wx = x + 7 * (noise(x / 15 + 9, y / 15, age * 2) - .5)
        wy = y + 7 * (noise(x / 15, y / 15 + 9, age * 2) - .5)
        clear = 1.0
        for lx, ly, size, weight in lobes:
            clear *= 1 - weight * smooth(1.3, 0, math.hypot(wx - lx, wy - ly) / size)
        n = noise(wx / 10, wy / 10, 3 + age * 2) - .5
        body = smooth(.05 + .25 * age, 1.05, (1 - clear) * (1 + (1.2 + age) * n))
        p.add(colour, peak * body * (1 - .94 * smooth(.1, 1, age)) *
              smooth(REACH, REACH - 13, d + 5 * n))
    return paint


class Lace:
    """Foam: threads round bubbles that grow, burst and leave holes."""

    def __init__(self, seed, pitch):
        r = random.Random(seed)
        self.points = [(r.uniform(-.5, .5), r.uniform(-.5, .5)) for _ in range(1024)]
        self.pitch, self.noise = pitch, Noise(seed + 1)

    def __call__(self, x, y):
        """0 on a thread to about 1 in the middle of a bubble."""
        x, y = x / self.pitch, y / self.pitch
        i, j = round(x), round(y)
        one = two = 9.0
        for b in range(j - 1, j + 2):
            for a in range(i - 1, i + 2):
                px, py = self.points[(a * 57 + b * 131) & 1023]
                d = math.hypot(x - a - px * .8, y - b - py * .8)
                if d < one:
                    one, two = d, one
                elif d < two:
                    two = d
        return two - one


FOAM, FOAM_LOW, AIRY = rgb("F4F9F5"), rgb("B9DBDD"), rgb("66B4BE")


def churn(seed, airy, dense, wide=29.0):
    """Water a propeller or a wheel has beaten: white, then a net of foam over
    paler water, then a few threads."""
    lace, small = Lace(seed, 11.0), Lace(seed + 7, 6.0)
    noise = Noise(seed + 3)

    def paint(p, x, y, age):
        n = noise(x / 9, y / 9, age * .8)
        m = noise(x / 19 + 40, y / 19, age * .5)
        d = math.hypot(x, y) / wide + .34 * (m - .5) + .12 * (n - .5)
        inside = smooth(1.0, .55, d)
        if inside <= 0:
            return
        p.add(AIRY, airy * smooth(1.0, .35, d) * (1 - smooth(.15, 1, age)))
        wx, wy = x + 5 * (n - .5), y + 5 * (m - .5)
        net = min(lace(wx, wy), .25 + small(wx, wy))
        # the threads thin out, and whole parts are lost
        thread = .60 * (1 - age) ** 1.4 + .05
        body = smooth(thread + .12, thread - .06, net)
        # the thick of it shrinks to nothing by a third of its life
        thick = .50 - 1.7 * age
        froth = smooth(thick + .22, thick - .10, d * .8 + .5 * (n - .5))
        kept = smooth(.70 * age - .10, .70 * age + .16, .6 * m + .4 * n)
        cover = max(body * kept, froth * dense)
        cover *= inside * (1 - .8 * smooth(.5, 1.0, age))
        p.add(mix(FOAM_LOW, FOAM, smooth(.2, .7, n + .3 * froth)), .95 * cover)
    return paint


def splash(seed):
    """Drops and tongues of water, white, thrown out in a broken crown."""
    r = random.Random(seed)
    # in a few gusts, not all round: tongues near, loose drops far
    gusts = [r.uniform(0, TAU) for _ in range(5)]
    drops = []
    for i in range(38):
        loose = i >= 15
        drops.append((r.choice(gusts) + r.gauss(0, .42) if i % 3 else
                      r.uniform(0, TAU), r.uniform(.30, 1.0) if loose else
                      r.uniform(.35, .75), r.uniform(1.0, 2.2) if loose else
                      r.uniform(1.8, 3.4), r.uniform(0, .25), loose))
    foam = churn(seed + 5, .30, 1.0, 21.0)

    def paint(p, x, y, age):
        foam(p, x, y, min(.10 + age * .9, 1))
        go = 1 - (1 - age) ** 2.2
        for a, far, big, late, loose in drops:
            t = max(go - late * .5, 0)
            head = 5 + 23 * far * t
            tail = max(head - (1 if loose else 11 * (1 - age) * far + 1), 0)
            ca, sa = math.cos(a), math.sin(a)
            along = x * ca + y * sa
            if along < tail - 4 or along > head + 4:
                continue
            q = min(max(along, tail), head)
            # thin behind, round at its head
            s = big * (.45 + .55 * (q - tail) / (head - tail + .01)) * (1 - .5 * age)
            off = math.hypot(x - q * ca, y - q * sa)
            p.add(mix(FOAM_LOW, FOAM, smooth(s + .5, 0, off)),
                  .95 * smooth(s + .6, s - .6, off) * (1 - smooth(.55, 1, age)))
    return paint


def ring(p, x, y, age):
    """A ripple that opens: a pale back with a dark trough inside."""
    d = math.hypot(x, y)
    for lag, strength in ((0, 1.0), (.26, .6)):
        t = age - lag
        if t <= 0:
            continue
        radius, wide = 5 + 22.5 * t ** .8, 1.5 + 1.0 * t
        fade = strength * (1 - t) ** 1.1 * smooth(0, .08, t)
        p.add(rgb("123F58"), .42 * fade * math.exp(-((d - radius + 3.2) / 2.0) ** 2))
        p.add(rgb("E2F3F3"), .90 * fade * math.exp(-((d - radius) / wide) ** 2))


def bubbles(seed):
    """Air from below: each a small dome that comes up, rests and bursts."""
    r = random.Random(seed)
    some = []
    for i in range(22):
        a, f = i * 2.39996, 25 * math.sqrt((i + .5) / 22)
        some.append((f * math.cos(a) + r.uniform(-2, 2),
                     f * math.sin(a) + r.uniform(-2, 2), r.uniform(1.8, 4.4),
                     r.uniform(-.1, .62)))
    noise = Noise(seed + 1)

    def paint(p, x, y, age):
        d = math.hypot(x, y)
        p.add(AIRY, .55 * smooth(29, 8, d) * (.4 + noise(x / 9, y / 9, age * 3)) *
              math.sin(math.pi * min(age * .9 + .1, 1)))
        for bx, by, big, born in some:
            t = (age - born) / .38
            if not 0 < t < 1:
                continue
            s = big * (.5 + .5 * smooth(0, .4, t))
            q = math.hypot(x - bx, y - by)
            if q > s + 1.5:
                continue
            shown = smooth(0, .2, t) * (1 - smooth(.8, 1, t))
            p.add(rgb("A9DADF"), .55 * shown * smooth(s + .5, s - .5, q))
            p.add(FOAM, .95 * shown * smooth(1.5, .5, abs(q - s + .9)))
            p.add(FOAM, .9 * shown * smooth(s * .45, 0, q))
    return paint


def pizza_box(p, x, y, age):
    """A pizza box that comes up, floats, and gets soaked: the joke. It is
    square to the cell; the game turns it."""
    up = smooth(0, .22, age)
    down = smooth(.80, 1, age)
    half = 16.5 * (.86 + .14 * up) * (1 - .10 * down)
    seen = up * (1 - down)
    wet = smooth(.45, .9, age)
    box = max(abs(x), abs(y)) if math.hypot(x, y) < half * 1.36 else 99
    # the water it lifts, all around
    wobble = 1.2 * math.sin(math.atan2(y, x) * 5 + age * 9)
    edge = abs(max(abs(x), abs(y)) - half - 3.0 - 3 * abs(math.sin(age * 9)) + wobble)
    if math.hypot(x, y) < 29:
        p.add(FOAM, .55 * smooth(2.0, .6, edge) * math.sin(math.pi * age))
    p.add(rgb("163F55"), .45 * seen * smooth(half + 3, half - 1, box))
    inside = smooth(half + .5, half - .5, box)
    if inside <= 0:
        return
    card = mix(rgb("F2E3C4"), rgb("B99C74"), .75 * wet)
    p.add(mix(card, rgb("4C7E90"), .75 * (1 - seen)), inside * min(seen * 1.15, 1))
    d = math.hypot(x, y)
    # a red ring and a slice missing its neighbours: seen from far, a pizza
    red, gold = mix(rgb("C8362B"), rgb("7E3A30"), .6 * wet), mix(
        rgb("F0B541"), rgb("A98348"), .6 * wet)
    if seen > .2:
        ink = inside * seen
        p.add(red, ink * smooth(half - 3.4, half - 2.4, box) *
              smooth(half - .8, half - 1.8, box))
        p.add(red, ink * smooth(10.6, 9.6, d))
        p.add(gold, ink * smooth(8.2, 7.2, d))
        for i in range(5):
            a = i * TAU / 5 + .4
            q = math.hypot(x - 4.6 * math.cos(a), y - 4.6 * math.sin(a))
            p.add(red, ink * smooth(2.3, 1.4, q))
        # the lid's fold
        p.add(rgb("8F6F4A"), .5 * ink * smooth(1.2, .3, abs(y + half - 2.0)))


def c(text):
    return [rgb(t) for t in text.split()]


ROWS = (
    ("sand", bits(21, 40, 27, (1.3, 2.4), c("E8CF9C D3B47C F3E2BA B99762"),
                  rgb("E6CD9B"), .75)),
    ("earth", bits(22, 17, 27, (1.7, 3.6), c("8A6446 6E4D35 A37C58 5C3F2B"),
                   rgb("7E5F45"), .35)),
    ("grass", bits(23, 22, 26, (1.5, 3.2), c("6F9144 8FB05A 4F7033 6B4A31 5F823C"),
                   rgb("6B5A38"), .22)),
    ("stones", bits(24, 18, 27, (1.6, 3.4), c("9B9791 B9B5AE 77736E C9C5BD"),
                    rgb("BDB9B2"), .50)),
    ("dust", cloud(25, rgb("CDB08A"), .62)),
    ("smoke", cloud(26, rgb("E9EAEC"), .60)),
    ("powder", bits(27, 22, 27, (1.2, 2.2), c("FFFFFF EAF5FB"), rgb("F4FAFE"), .80)),
    ("splash", splash(28)),
    ("churn", churn(31, .62, 1.0)),
    ("churn_2", churn(47, .62, 1.0)),
    ("ring", ring),
    ("froth", churn(59, .30, 1.0, 27.0)),
    ("bubbles", bubbles(33)),
    ("silt", cloud(34, rgb("C9B98C"), .55)),
    ("drops", bits(35, 16, 27, (1.2, 2.4), c("F4F9F5 DDF0F0"), FOAM, 0)),
    ("box", pizza_box),
)


def spray(path):
    width, height = AGES * CELL, len(ROWS) * CELL
    texels = bytearray(4 * width * height)
    for row, (name, paint) in enumerate(ROWS):
        print(name, flush=True)
        for column in range(AGES):
            age = (column + .3) / (AGES - .5)
            for y in range(CELL):
                for x in range(CELL):
                    dx, dy = x - 31.5, y - 31.5
                    i = 4 * ((row * CELL + y) * width + column * CELL + x)
                    if math.hypot(dx, dy) > REACH + .8:
                        continue
                    p = Layers((255, 255, 255))
                    paint(p, dx, dy, age)
                    if p.alpha > 0:
                        texels[i:i + 4] = bytes(
                            [int(min(v, 255) + .5) for v in p.colour] +
                            [int(p.alpha * 255 + .5)])
    bleed(texels, width, height, CELL, CELL)
    write_png(path, width, height, bytes(texels))


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    words = sys.argv[1:]
    kinds = [w for w in words if w in ("tracks", "spray")] or ["tracks", "spray"]
    folder = ([w for w in words if w not in ("tracks", "spray")] or
              [os.path.join(here, "..", "assets", "sprites")])[0]
    for kind in kinds:
        globals()[kind](os.path.join(folder, kind + ".png"))


if __name__ == "__main__":
    main()
