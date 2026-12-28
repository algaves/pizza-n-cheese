#ifndef _PC_FONT_INTERNAL_H
#define _PC_FONT_INTERNAL_H

/* Shared by font.c and font_image.c. */

#include "pc/font.h"
#include "pc/image.h"
#include "pc/texture.h"

#define _PC_FIRST_GLYPH 32 /* the printable ASCII */
#define _PC_GLYPHS 95

struct PC_FONT {
    PC_TEXTURE *texture;
    float middle; /* of "H", from a line's top */
    struct {
        int x, y, width, height;
    } glyphs[_PC_GLYPHS];
};

/*
 * Reads <name>.txt into font and returns <name>.png tinted, or NULL. *top and
 * *bottom become the rows of "H" that have ink, from its glyph's top.
 */
PC_IMAGE *_pc_load_glyphs(PC_FONT *font, const char *name, PC_COLOR color,
                          int *top, int *bottom);

#endif
