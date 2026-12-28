/*
 * A window's bulbs, by the rule of docs/plans/interface.md, and the start
 * window's pieces placed by their middle.
 */
#include <math.h>

#include "start_canvas.h"

/* A piece of one size, its middle at (x, y). */
void _pc_put_start_about(const _PC_CANVAS *c, int piece, float x, float y)
{
    const PC_IMAGE *image = c->start->pieces[piece];
    const float left = x - pc_get_image_width(image) / 2.0f;
    const float top = y - pc_get_image_height(image) / 2.0f;

    _pc_put_start_piece(c, piece, (int)floorf(left + 0.5f),
                        (int)floorf(top + 0.5f), 0, 0);
}

#define IN 10.5f /* the bulbs' line, from the window's edge, and its corners */
#define APART 24.0f

/* The point s along that line, clockwise from the middle of the top. */
static void get_bulb_place(float s, float width, float height, float *x,
                           float *y)
{
    const float across = width - 4.0f * IN, down = height - 4.0f * IN;
    const float corner = IN * 1.5707963f;
    /* half the top, then corners and sides, then the other half */
    const float lengths[9] = {across / 2, corner, down, corner, across,
                              corner,     down,   corner, across / 2};
    const float right = width - 2.0f * IN, bottom = height - 2.0f * IN;
    const float centres[4][2] = {
        {right, 2 * IN}, {right, bottom}, {2 * IN, bottom}, {2 * IN, 2 * IN}};
    int i = 0;

    while (i < 8 && s > lengths[i]) {
        s -= lengths[i++];
    }
    if (i % 2) { /* a corner, about its centre */
        const float a = s / IN + ((i - 1) / 2 - 1) * 1.5707963f;

        *x = centres[i / 2][0] + IN * cosf(a);
        *y = centres[i / 2][1] + IN * sinf(a);
    } else {
        *x = i == 0   ? width / 2 + s
             : i == 2 ? width - IN
             : i == 4 ? right - s
             : i == 6 ? IN
                      : 2 * IN + s;
        *y = i == 0 || i == 8 ? IN
             : i == 2         ? 2 * IN + s
             : i == 4         ? height - IN
                              : bottom - s;
    }
}

static void put_middle(PC_IMAGE *target, const PC_IMAGE *piece, float x,
                       float y)
{
    static const _PC_PIECE_RULE plain;

    _pc_blend_piece(
        target, piece, &plain,
        (int)floorf(x - pc_get_image_width(piece) / 2.0f + 0.5f),
        (int)floorf(y - pc_get_image_height(piece) / 2.0f + 0.5f), 0, 0);
}

void _pc_put_bulbs(PC_IMAGE *target, const PC_IMAGE *glow,
                   const PC_IMAGE *bulb, int left, int top, int width,
                   int height, int nameplate)
{
    const float length = 2.0f * (width - 4 * IN) + 2.0f * (height - 4 * IN) +
                         4.0f * IN * 1.5707963f;
    const int count = 2 * (int)(length / APART / 2.0f + 0.5f);
    int i, pass;

    for (pass = 0; pass < 2; pass++) { /* all glows under all bulbs */
        for (i = 0; i < count; i++) {
            float x, y;

            get_bulb_place(i * length / count, (float)width, (float)height,
                           &x, &y);
            if (y < height / 2.0f && fabsf(x - width / 2.0f) <=
                                         nameplate / 2.0f + 8.0f) {
                continue;
            }
            put_middle(target, pass ? bulb : glow, left + x, top + y);
        }
    }
}
