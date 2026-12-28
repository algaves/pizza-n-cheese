#ifndef _PC_UI_INTERNAL_H
#define _PC_UI_INTERNAL_H

/*
 * The interface's pieces (assets/ui, docs/plans/interface.md), composed in
 * dots into an image.
 */

#include "pc/image.h"

/* A piece's line of pieces.txt; all 0 for a plain picture, such as a portrait. */
typedef struct _PC_PIECE_RULE {
    int outset_x, outset_y, left, top, right, bottom;
    bool spread; /* "rows": a taller middle spreads its rows */
} _PC_PIECE_RULE;

/* text is pieces.txt's. */
_PC_PIECE_RULE _pc_find_piece_rule(const char *text, const char *name);
/*
 * Blends the piece over target, at (x, y) and width by height without its
 * outset; a piece without slices keeps its own size.
 */
void _pc_blend_piece(PC_IMAGE *target, const PC_IMAGE *piece,
                     const _PC_PIECE_RULE *rule, int x, int y, int width,
                     int height);
void _pc_blend_rectangle(PC_IMAGE *target, PC_COLOR color, int x, int y,
                         int width, int height);
/*
 * The bulbs around a window at (left, top), leaving the nameplate's width at
 * the top; glow and bulb are their two pictures.
 */
void _pc_put_bulbs(PC_IMAGE *target, const PC_IMAGE *glow,
                   const PC_IMAGE *bulb, int left, int top, int width,
                   int height, int nameplate);
/* A copy k times as large, its pixels repeated; NULL on failure. */
PC_IMAGE *_pc_create_enlarged_image(PC_IMAGE *image, int k);

#endif
