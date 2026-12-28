"""Converts the bitmap fonts of the F.A.R.T.S pack (style "2. Tactical", 720p
and 1080p set) into assets/fonts/.

    python3 art/convert_font.py PACK_UI_DIR

PACK_UI_DIR is the pack's gamedata/textures/ui directory. For each size it
writes tactical_<size>.png (straight alpha, grey glyphs that a colour can tint)
and tactical_<size>.txt: "height N", then one "code x y width height" line for
each printable ASCII character. The pack has no accented letters.
"""

import os
import re
import struct
import sys
import zlib

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets",
                   "fonts")
SIZES = (16, 18, 25)


def read_dds(path):
    """A DXT5 texture as (width, height, RGBA bytes), in grey."""
    with open(path, "rb") as file:
        data = file.read()
    height, width = struct.unpack("<II", data[12:20])
    assert data[84:88] == b"DXT5", path
    pixels = bytearray(4 * width * height)
    offset = 128
    for top in range(0, height, 4):
        for left in range(0, width, 4):
            a0, a1 = data[offset], data[offset + 1]
            bits = int.from_bytes(data[offset + 2:offset + 8], "little")
            if a0 > a1:
                steps = [((7 - i) * a0 + i * a1) // 7 for i in range(1, 7)]
            else:
                steps = [((5 - i) * a0 + i * a1) // 5 for i in range(1, 5)]
                steps += [0, 255]
            alphas = [a0, a1] + steps
            c0, c1, picks = struct.unpack("<HHI", data[offset + 8:offset + 16])
            g0, g1 = grey(c0), grey(c1)
            greys = [g0, g1, (2 * g0 + g1) // 3, (g0 + 2 * g1) // 3]
            for k in range(16):
                at = 4 * ((top + k // 4) * width + left + k % 4)
                value = greys[(picks >> 2 * k) & 3]
                alpha = alphas[(bits >> 3 * k) & 7]
                pixels[at:at + 4] = bytes((value, value, value, alpha))
            offset += 16
    return width, height, bytes(pixels)


def grey(rgb565):
    red = (rgb565 >> 11) * 255 // 31
    green = ((rgb565 >> 5) & 63) * 255 // 63
    blue = (rgb565 & 31) * 255 // 31
    return (3 * red + 6 * green + blue) // 10


def write_png(path, width, height, pixels):
    def chunk(kind, body):
        return (struct.pack(">I", len(body)) + kind + body +
                struct.pack(">I", zlib.crc32(kind + body)))

    rows = b"".join(b"\0" + pixels[4 * width * y:4 * width * (y + 1)]
                    for y in range(height))
    with open(path, "wb") as file:
        file.write(b"\x89PNG\r\n\x1a\n" +
                   chunk(b"IHDR", struct.pack(">IIBBBBB", width, height,
                                              8, 6, 0, 0, 0)) +
                   chunk(b"IDAT", zlib.compress(rows, 9)) +
                   chunk(b"IEND", b""))


def read_glyphs(path):
    """The line height and {code: (x, y, width, height)} of an .ini table."""
    with open(path, encoding="latin-1") as file:
        text = file.read()
    height = int(re.search(r"height\s*=\s*(\d+)", text).group(1))
    glyphs = {}
    for match in re.findall(r"^(\d+)\s*=" + r"\s*([\d.]+)\s*,?" * 4, text,
                            re.M):
        code, x1, y1, x2, y2 = (int(float(v)) for v in match)
        glyphs[code] = (x1, y1, x2 - x1, y2 - y1)
    return height, glyphs


def main():
    source = sys.argv[1]
    os.makedirs(OUT, exist_ok=True)
    for size in SIZES:
        stem = os.path.join(source, "ui_font_letter_%d_1600" % size)
        write_png(os.path.join(OUT, "tactical_%d.png" % size),
                  *read_dds(stem + ".dds"))
        height, glyphs = read_glyphs(stem + ".ini")
        with open(os.path.join(OUT, "tactical_%d.txt" % size), "w") as file:
            file.write("height %d\n" % height)
            for code in range(32, 127):
                x, y, width, tall = glyphs[code]
                file.write("%d %d %d %d %d\n" % (code, x, y, width, tall))


main()
