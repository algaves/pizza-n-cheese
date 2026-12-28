/* The lines that draw pieces, in dots. */
#include <stdio.h>

#include "menu_internal.h"

/* The part of picture from (from, 0), repeated as need be, at (x, y). */
static void tile(PC_IMAGE *target, const PC_IMAGE *picture, int from,
                 int part, int x, int y, int width, int height)
{
    const int tall = pc_get_image_height(picture);
    int i, j;

    for (j = 0; j < height; j++) {
        for (i = 0; i < width; i++) {
            _pc_blend_rectangle(
                target,
                pc_get_image_pixel(picture, from + i % part, j % tall), x + i,
                y + j, 1, 1);
        }
    }
}

/* One in each corner, and the rest about 45 apart. */
static void put_rivets(PC_IMAGE *dots, const PC_IMAGE *rivet, int left,
                       int top, int width, int height)
{
    const int across = (width - 18 + 22) / 45, down = (height - 18 + 22) / 45;
    int i, j;

    for (j = 0; j <= down; j++) {
        for (i = 0; i <= across; i++) {
            if (i > 0 && i < across && j > 0 && j < down) {
                continue;
            }
            tile(dots, rivet, 0, 8, left + 5 + (width - 18) * i / across,
                 top + 5 + (height - 18) * j / down, 8, 8);
        }
    }
}

/* A line that draws pieces: "name left top [width height]" and the others. */
void _pc_put_pieces(_PC_COMPOSING *c, const char *line)
{
    const int x = c->d.left, y = c->d.top;
    char word[32], name[32];
    float a[5] = {0};
    PC_IMAGE *piece;
    int i;

    if (sscanf(line, "%31s", word) != 1) {
        return;
    }
    if (strcmp(word, "dim") == 0 && sscanf(line, "%*s %f", a) == 1) {
        const PC_COLOR dim = {18, 12, 34, (uint8_t)a[0]};

        _pc_blend_rectangle(c->dots, dim, 0, 0, pc_get_image_width(c->dots),
                            pc_get_image_height(c->dots));
    } else if (strcmp(word, "bulbs") == 0) {
        sscanf(line, "%*s %f %f %f %f %f", &a[0], &a[1], &a[2], &a[3], &a[4]);
        if (_pc_get_menu_piece(c->menu, "glow") != NULL &&
            _pc_get_menu_piece(c->menu, "bulb_on") != NULL) {
            _pc_put_bulbs(c->dots, _pc_get_menu_piece(c->menu, "glow"),
                          _pc_get_menu_piece(c->menu, "bulb_on"),
                          x + (int)a[0], y + (int)a[1], (int)a[2], (int)a[3],
                          (int)a[4]);
        }
    } else if (strcmp(word, "rivets") == 0) {
        sscanf(line, "%*s %f %f %f %f", &a[0], &a[1], &a[2], &a[3]);
        piece = _pc_get_menu_piece(c->menu, "rivet");
        if (piece != NULL) {
            put_rivets(c->dots, piece, x + (int)a[0], y + (int)a[1],
                       (int)a[2], (int)a[3]);
        }
    } else if (strcmp(word, "tile") == 0 || strcmp(word, "about") == 0) {
        sscanf(line, "%*s %31s %f %f %f %f", name, &a[0], &a[1], &a[2], &a[3]);
        piece = _pc_get_menu_piece(c->menu, name);
        if (piece == NULL) {
            return;
        }
        if (word[0] == 't') {
            tile(c->dots, piece, 0, pc_get_image_width(piece), x + (int)a[0],
                 y + (int)a[1], (int)a[2], (int)a[3]);
        } else { /* by its middle; frames are square, side by side */
            const int side = pc_get_image_height(piece);
            const bool framed = pc_get_image_width(piece) > side;
            const int w = framed ? side : pc_get_image_width(piece);

            tile(c->dots, piece, framed ? (int)a[2] * side : 0, w,
                 x + (int)a[0] - w / 2, y + (int)a[1] - side / 2, w, side);
        }
    } else if (strcmp(word, "ticks") == 0) {
        sscanf(line, "%*s %f %f %f %f", &a[0], &a[1], &a[2], &a[3]);
        for (i = 0; i < (int)a[2]; i++) {
            piece = _pc_get_menu_piece(c->menu,
                                       i % 5 == 0 ? "tick" : "tick_short");
            if (piece != NULL) {
                tile(c->dots, piece, 0, 3, x + (int)(a[0] + i * a[3]),
                     y + (int)a[1] - pc_get_image_height(piece), 3,
                     pc_get_image_height(piece));
            }
        }
    } else if ((piece = _pc_get_menu_piece(c->menu, word)) != NULL) {
        const _PC_PIECE_RULE rule = _pc_find_piece_rule(c->rules, word);

        sscanf(line, "%*s %f %f %f %f", &a[0], &a[1], &a[2], &a[3]);
        _pc_blend_piece(c->dots, piece, &rule, x + (int)a[0], y + (int)a[1],
                        (int)a[2], (int)a[3]);
    }
}
