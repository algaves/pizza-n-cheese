"""Makes assets/fonts/sign_112.png and .txt: the serif of the interface's titles
as a bitmap font, in the format of convert_font.py. 112 texels an em, which is 4
per px for the largest titles, so that the game reduces it to each size.

    python3 art/make_sign_font.py

From Noto Serif Condensed Black (OFL), as the instrument's words. Needs Pillow.
"""

import os

from PIL import Image, ImageDraw, ImageFont

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets",
                   "fonts")
font = ImageFont.truetype(
    "/usr/share/fonts/truetype/noto/NotoSerif-CondensedBlack.ttf", 112)
SPACE, WIDE = 4, 1024               # letter spacing, in texels
up, down = font.getmetrics()
tall = 112
rise = font.getbbox("H", anchor="ls")[1]
top = -rise + 14                    # the base line, from a glyph's top
places, x, y = [], 0, 0
image = Image.new("L", (WIDE, 2048), 0)
draw = ImageDraw.Draw(image)
for code in range(32, 127):
    wide = round(font.getlength(chr(code))) + SPACE
    if x + wide + 8 > WIDE:
        x, y = 0, y + tall + 8
    draw.text((x + SPACE // 2, y + top), chr(code), font=font, fill=255,
              anchor="ls")
    places.append((code, x, y, wide, tall))
    x += wide + 8
image = image.crop((0, 0, WIDE, y + tall))
white = Image.new("L", image.size, 255)
Image.merge("RGBA", (white, white, white, image)).save(
    os.path.join(OUT, "sign_112.png"), optimize=True)
with open(os.path.join(OUT, "sign_112.txt"), "w") as file:
    file.write("height %d\n" % tall)
    for place in places:
        file.write("%d %d %d %d %d\n" % place)
