/* Widths of text in a font, and lettering as a picture. */
#include <math.h>
#include <stdlib.h>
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

struct PC_LETTERS {
    PC_FONT font; /* the glyphs' places alone: no texture */
    PC_IMAGE *atlas;
    int top, bottom; /* the rows of the atlas's cells that a line keeps */
};

PC_LETTERS *pc_load_letters(const char *name, PC_COLOR color)
{
    PC_LETTERS *l = calloc(1, sizeof(*l));
    int under, below;

    if (l != NULL) {
        l->atlas = _pc_load_glyphs(&l->font, name, color, &l->top,
                                   &l->bottom);
    }
    if (l == NULL || l->atlas == NULL) {
        free(l);
        return NULL;
    }
    /* As much above as below, for a Q's tail: the middle stays. */
    under = (l->bottom - l->top) / 4;
    under = under < l->top ? under : l->top;
    below = l->font.glyphs['H' - _PC_FIRST_GLYPH].height - l->bottom;
    under = under < below ? under : below;
    l->top -= under;
    l->bottom += under;

    return l;
}

void pc_destroy_letters(PC_LETTERS *letters)
{
    if (letters != NULL) {
        pc_destroy_image(letters->atlas);
        free(letters);
    }
}

PC_IMAGE *pc_create_letters_image(const PC_LETTERS *letters, const char *text,
                                  float scale)
{
    PC_IMAGE *line, *reduced = NULL;
    int x, y, left = 0;

    if (letters == NULL) {
        return NULL;
    }
    line = pc_create_image(pc_get_font_width(&letters->font, text),
                           letters->bottom - letters->top);
    for (; line != NULL && *text != '\0'; text++) {
        const int code = (unsigned char)*text - _PC_FIRST_GLYPH;

        if (code < 0 || code >= _PC_GLYPHS) {
            continue;
        }
        for (y = letters->top; y < letters->bottom; y++) {
            for (x = 0; x < letters->font.glyphs[code].width; x++) {
                pc_put_image_pixel(
                    line, left + x, y - letters->top,
                    pc_get_image_pixel(letters->atlas,
                                       letters->font.glyphs[code].x + x,
                                       letters->font.glyphs[code].y + y));
            }
        }
        left += advance_of(&letters->font, *text);
    }
    if (line != NULL) {
        reduced = pc_create_resized_image(
            line, (int)lroundf(pc_get_image_width(line) * scale),
            (int)lroundf(pc_get_image_height(line) * scale));
    }
    pc_destroy_image(line);

    return reduced;
}

PC_IMAGE *pc_create_text_image(const char *name, PC_COLOR color,
                               const char *text, float scale)
{
    PC_LETTERS *letters = pc_load_letters(name, color);
    PC_IMAGE *image = pc_create_letters_image(letters, text, scale);

    pc_destroy_letters(letters);

    return image;
}
