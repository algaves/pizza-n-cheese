/*
 * A bitmap font: <name>.png with the glyphs and <name>.txt with "height N" and
 * one "code x y width height" line for each printable ASCII character (see
 * art/convert_font.py). Text is in window pixels, at the glyphs' own size
 * unless scaled: the view does not apply.
 */
#ifndef PC_FONT_H
#define PC_FONT_H

#include "pc/color.h"

struct PC_GRAPHICS;
struct PC_IMAGE;

typedef struct PC_FONT PC_FONT;

/*
 * name is the path without extension. The grey glyphs are tinted by color.
 * NULL on failure. Destroy it before its graphics.
 */
PC_FONT *pc_load_font(struct PC_GRAPHICS *g, const char *name, PC_COLOR color);
void pc_destroy_font(PC_FONT *font);
/*
 * One line with its top left at (x, y). Digits all take the width of '0', so
 * that a changing number does not move what follows it.
 */
void pc_draw_font_text(struct PC_GRAPHICS *g, const PC_FONT *font, int x, int y,
                       const char *text);
/*
 * The same, scale times as large. On the CPU renderer a font drawn both so and
 * at its own size is slow (pc_copy_texture_part).
 */
void pc_draw_scaled_font_text(struct PC_GRAPHICS *g, const PC_FONT *font,
                              float x, float y, float scale, const char *text);
/* In pixels, as pc_draw_font_text advances. */
int pc_get_font_width(const PC_FONT *font, const char *text);
/* From a line's top to the middle of its "H": where the font's middle is. */
float pc_get_font_middle(const PC_FONT *font);
/*
 * One line of the font <name> as a picture, cut to the height of its capitals
 * and a quarter more above and below (for tails), and reduced by scale, at most 1: for large lettering shown smaller. NULL on
 * failure.
 */
struct PC_IMAGE *pc_create_text_image(const char *name, PC_COLOR color,
                                      const char *text, float scale);

/* The same, for many lines: the font <name> is loaded once. NULL on failure. */
typedef struct PC_LETTERS PC_LETTERS;
PC_LETTERS *pc_load_letters(const char *name, PC_COLOR color);
void pc_destroy_letters(PC_LETTERS *letters);
/* NULL letters give NULL. */
struct PC_IMAGE *pc_create_letters_image(const PC_LETTERS *letters,
                                         const char *text, float scale);

#endif
