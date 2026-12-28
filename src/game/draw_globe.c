/*
 * A lamp's globe: eight sides that narrow downwards, eight slopes and a flat
 * top. It never turns with its post: x is east and y north.
 */
#include <math.h>
#include <string.h>

#include "draw_prop_internal.h"

#define SIDES 8
#define DEG_TO_RAD 0.017453293f
/* The picture from above: its middle, and texels per px. */
#define TOP_U 92.0f
#define TOP_V 12.0f
#define TOP_DENSE (22.0f / 8.4f)

/* Clockwise from above, corner i at 22.5 - 45 i degrees from east. */
static void make_ring(_PC_CORNER *ring, float radius, float up)
{
    int i;

    for (i = 0; i < SIDES; i++) {
        const float angle = (22.5f - 45.0f * (float)i) * DEG_TO_RAD;
        const float x = radius * cosf(angle), y = radius * sinf(angle);

        ring[i] = (_PC_CORNER){x, y, up, TOP_U + x * TOP_DENSE,
                               TOP_V - y * TOP_DENSE};
    }
}

void _pc_add_globe(_PC_FACES *f, const PC_VEC2 middle)
{
    const PC_VEC2 foot = {f->foot[0], f->foot[1]};
    const float degrees = f->degrees;
    _PC_CORNER low[SIDES], wide[SIDES], top[SIDES];
    int k;

    /* East and north of its middle are a part's along and left at 0. */
    f->foot[0] = middle[0];
    f->foot[1] = middle[1];
    f->degrees = 0.0f;
    make_ring(wide, 4.1f, 47.0f);
    if (strcmp(pc_get_graphics_name(f->g), "software") == 0) {
        /* The outer ring alone: higher, the arm's end would show by it. */
        _pc_add_face(f, wide, SIDES, 0.0f, 0.0f, 0.0f);
    } else {
        make_ring(low, 2.9f, 44.0f);
        make_ring(top, 2.75f, 50.5f);
        for (k = 0; k < SIDES; k++) {
            const int next = (k + 1) % SIDES;
            _PC_CORNER side[4] = {wide[next], wide[k], low[k], low[next]};

            side[0].u = 20.0f;
            side[1].u = 29.0f;
            side[2].u = 27.68f;
            side[3].u = 21.32f;
            side[0].v = side[1].v = 67.0f;
            side[2].v = side[3].v = 76.0f;
            /* Side k is in place already, and lit as its block k. */
            _pc_add_face(f, side, 4, 0.0f,
                         (float)(k % 4) * 128.0f, (float)(k / 4) * 80.0f);
        }
        for (k = 0; k < SIDES; k++) {
            const int next = (k + 1) % SIDES;
            const _PC_CORNER slope[4] = {wide[k], wide[next], top[next],
                                         top[k]};

            _pc_add_face(f, slope, 4, 0.0f, 0.0f, 0.0f);
        }
        _pc_add_face(f, top, SIDES, 0.0f, 0.0f, 0.0f);
    }
    f->foot[0] = foot[0];
    f->foot[1] = foot[1];
    f->degrees = degrees;
}
