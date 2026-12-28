/* Slicing, blending and enlarging the interface's pieces. */
#include <stdio.h>
#include <string.h>

#include "ui_internal.h"

_PC_PIECE_RULE _pc_find_piece_rule(const char *text, const char *name)
{
    _PC_PIECE_RULE rule = {0, 0, 0, 0, 0, 0, false};
    const char *line;

    for (line = text; line != NULL; line = strchr(line, '\n')) {
        char found[32], middle[8];
        _PC_PIECE_RULE read;
        int width, height;

        line += *line == '\n';
        if (sscanf(line, "%31s %d %d %d %d %d %d %d %d %7s", found, &width,
                   &height, &read.outset_x, &read.outset_y, &read.left,
                   &read.top, &read.right, &read.bottom, middle) == 10 &&
            strcmp(found, name) == 0) {
            read.spread = strcmp(middle, "rows") == 0;
            return read;
        }
    }

    return rule;
}

/* The source's row or column shown at i of size, its edges start and end. */
static int slice(int i, int size, int source, int start, int end, bool spread)
{
    const int middle = source - start - end;

    if (start + end == 0 || middle <= 0) {
        return i;
    }
    if (i < start) {
        return i;
    }
    if (i >= size - end) {
        return source - (size - i);
    }
    if (spread && size > source) {
        return start + (i - start) * middle / (size - start - end);
    }
    return start + (i - start) % middle;
}

/* Straight alpha, "over": the destination may be clear. */
static void blend(uint8_t *to, const uint8_t *from)
{
    const int over = from[3] * 255;
    const int under = to[3] * (255 - from[3]);
    const int alpha = over + under;
    int i;

    if (alpha == 0) {
        return;
    }
    for (i = 0; i < 3; i++) {
        to[i] = (uint8_t)((from[i] * over + to[i] * under + alpha / 2) / alpha);
    }
    to[3] = (uint8_t)((alpha + 127) / 255);
}

void _pc_blend_piece(PC_IMAGE *target, const PC_IMAGE *piece,
                     const _PC_PIECE_RULE *rule, int x, int y, int width,
                     int height)
{
    const int source_width = pc_get_image_width(piece);
    const int source_height = pc_get_image_height(piece);
    /* Sliced along an axis, it is as large as asked there; else its own. */
    const int w = rule->left + rule->right > 0 ? width + 2 * rule->outset_x
                                               : source_width;
    const int h = rule->top + rule->bottom > 0 ? height + 2 * rule->outset_y
                                               : source_height;
    int i, j;

    for (j = 0; j < h; j++) {
        const int v = slice(j, h, source_height, rule->top, rule->bottom,
                            rule->spread);

        for (i = 0; i < w; i++) {
            const int u = slice(i, w, source_width, rule->left, rule->right,
                                false);
            const PC_COLOR c = pc_get_image_pixel(piece, u, v);

            _pc_blend_rectangle(target, c, x - rule->outset_x + i,
                                y - rule->outset_y + j, 1, 1);
        }
    }
}

void _pc_blend_rectangle(PC_IMAGE *target, PC_COLOR color, int x, int y,
                         int width, int height)
{
    const uint8_t from[4] = {color.r, color.g, color.b, color.a};
    int pitch, i, j;
    uint8_t *pixels = pc_get_image_pixels(target, &pitch);

    for (j = y < 0 ? 0 : y;
         j < y + height && j < pc_get_image_height(target); j++) {
        for (i = x < 0 ? 0 : x;
             i < x + width && i < pc_get_image_width(target); i++) {
            blend(pixels + (size_t)j * pitch + 4 * (size_t)i, from);
        }
    }
}

PC_IMAGE *_pc_create_enlarged_image(PC_IMAGE *image, int k)
{
    PC_IMAGE *large = pc_create_image(k * pc_get_image_width(image),
                                      k * pc_get_image_height(image));
    int from_pitch, pitch, x, y;
    const uint8_t *from;
    uint8_t *to;

    if (large == NULL) {
        return NULL;
    }
    from = pc_get_image_pixels(image, &from_pitch);
    to = pc_get_image_pixels(large, &pitch);
    for (y = 0; y < pc_get_image_height(large); y++) {
        for (x = 0; x < pc_get_image_width(large); x++) {
            memcpy(to + (size_t)y * pitch + 4 * (size_t)x,
                   from + (size_t)(y / k) * from_pitch + 4 * (size_t)(x / k),
                   4);
        }
    }

    return large;
}
