/* Widths of text in a font, and lettering as a picture. */
#include <math.h>
#include <string.h>

#include "font_internal.h"

/* As pc_draw_font_text advances: digits all take the width of '0'. */
static int advance_of(const PC_FONT *font, char c)
{
    const int code = (unsigned char)c - _PC_FIRST_GLYPH;

    if (code < 0 || code >= _PC_GLYPHS) {
        return 0;
    }

    return font->glyphs[c >= '0' && c <= '9' ? '0' - _PC_FIRST_GLYPH : code]
        .width;
}

int pc_get_font_width(const PC_FONT *font, const char *text)
{
    int width = 0;

    for (; *text != '\0'; text++) {
        width += advance_of(font, *text);
    }

    return width;
}

PC_IMAGE *pc_create_text_image(const char *name, PC_COLOR color,
                               const char *text, float scale)
{
    PC_FONT font;
    PC_IMAGE *atlas, *line = NULL, *reduced = NULL;
    int top, bottom, x, y, left = 0;

    memset(&font, 0, sizeof(font));
    atlas = _pc_load_glyphs(&font, name, color, &top, &bottom);
    if (atlas != NULL) {
        line = pc_create_image(pc_get_font_width(&font, text), bottom - top);
    }
    for (; line != NULL && *text != '\0'; text++) {
        const int code = (unsigned char)*text - _PC_FIRST_GLYPH;

        if (code < 0 || code >= _PC_GLYPHS) {
            continue;
        }
        for (y = top; y < bottom; y++) {
            for (x = 0; x < font.glyphs[code].width; x++) {
                pc_put_image_pixel(
                    line, left + x, y - top,
                    pc_get_image_pixel(atlas, font.glyphs[code].x + x,
                                       font.glyphs[code].y + y));
            }
        }
        left += advance_of(&font, *text);
    }
    if (line != NULL) {
        reduced = pc_create_resized_image(
            line, (int)lroundf(pc_get_image_width(line) * scale),
            (int)lroundf(pc_get_image_height(line) * scale));
    }
    pc_destroy_image(line);
    pc_destroy_image(atlas);

    return reduced;
}
