/*
 * A street lamp or a signal as solids, over its foot: the pole, the neck and
 * arm, and the globes or the head. The numbers are DESIGN.md's "Posts as
 * solids": a corner is x out, y left of x and up in world pixels, then u and v
 * in texels of a block.
 */
#include <math.h>

#include "draw_prop_internal.h"

#define DEG_TO_RAD 0.017453293f
#define FOOT_TOP 2.7f
#define POLE_TOP 39.74f
#define ARM_FROM 5.84f
/* The arm ends inside the head: drawn to its side, at 19.2. */
#define SIGNAL_REACH 19.2f
#define ARM_TURN 90.0f /* from the traffic's way, to its left */
#define LAMP_REACH 19.5f
#define DOUBLE_REACH 16.8f

/* The pole has one side and the foot another, turned round four times. */
static void add_pole(_PC_FACES *f, float base)
{
    const float low = fminf(fmaxf(base, FOOT_TOP), POLE_TOP);
    const float v = 25.0f + (POLE_TOP - low) * 50.0f / 37.04f;
    const _PC_CORNER side[4] = {{1.7f, -1.7f, POLE_TOP, 118, 25},
                                {1.7f, 1.7f, POLE_TOP, 127, 25},
                                {1.7f, 1.7f, low, 127, v},
                                {1.7f, -1.7f, low, 118, v}};
    int i;

    for (i = 0; i < 4; i++) {
        _pc_add_side(f, side, 4, (float)i * 90.0f, 0.0f);
    }
}

/* From the pole up to the arm; a twin's two meet over the pole's middle. */
static void add_neck(_PC_FACES *f, float turn, bool twin)
{
    const float x = twin ? 0.0f : -1.7f;
    const float up = twin ? 41.31f : POLE_TOP;
    const float u = twin ? 57.08f : 51.0f;
    const float low = twin ? 0.0f : 1.7f;
    const float low_u = twin ? 51.64f : 54.93f;
    const float low_v = twin ? 61.93f : 64.98f;
    const _PC_CORNER top[4] = {{x, 1.7f, up, u, 45},
                               {ARM_FROM, 1.7f, 46.7f, 77.95f, 45},
                               {ARM_FROM, -1.7f, 46.7f, 77.95f, 54},
                               {x, -1.7f, up, u, 54}};
    const _PC_CORNER right[4] = {{x, -1.7f, up, u, 56},
                                 {ARM_FROM, -1.7f, 46.7f, 77.95f, 56},
                                 {7.16f, -1.7f, 43.3f, 74.44f, 64.98f},
                                 {low, -1.7f, 38.26f, low_u, low_v}};
    const _PC_CORNER left[4] = {{ARM_FROM, 1.7f, 46.7f, 77.95f, 56},
                                {x, 1.7f, up, u, 56},
                                {low, 1.7f, 38.26f, low_u, low_v},
                                {7.16f, 1.7f, 43.3f, 74.44f, 64.98f}};
    const _PC_CORNER under[4] = {{7.16f, -1.7f, 43.3f, 74.44f, 56},
                                 {7.16f, 1.7f, 43.3f, 74.44f, 65},
                                 {low, 1.7f, 38.26f, low_u, 65},
                                 {low, -1.7f, 38.26f, low_u, 56}};

    _pc_add_side(f, top, 4, turn, 0.0f);
    _pc_add_side(f, right, 4, turn, -90.0f);
    _pc_add_side(f, left, 4, turn, 90.0f);
    _pc_add_side(f, under, 4, turn, 0.0f);
}

/* The straight part, to reach: its underside and far end are never seen. */
static void add_arm(_PC_FACES *f, float turn, float reach)
{
    const float u = 1.0f + (reach - ARM_FROM) * 48.0f / 18.2f;
    const _PC_CORNER top[4] = {{ARM_FROM, 1.7f, 46.7f, 1, 45},
                               {reach, 1.7f, 46.7f, u, 45},
                               {reach, -1.7f, 46.7f, u, 54},
                               {ARM_FROM, -1.7f, 46.7f, 1, 54}};
    const _PC_CORNER right[4] = {{ARM_FROM, -1.7f, 46.7f, 1, 56},
                                 {reach, -1.7f, 46.7f, u, 56},
                                 {reach, -1.7f, 43.3f, u, 65},
                                 {7.16f, -1.7f, 43.3f, 4.48f, 65}};
    const _PC_CORNER left[4] = {{reach, 1.7f, 46.7f, u, 56},
                                {ARM_FROM, 1.7f, 46.7f, 1, 56},
                                {7.16f, 1.7f, 43.3f, 4.48f, 65},
                                {reach, 1.7f, 43.3f, u, 65}};

    _pc_add_side(f, top, 4, turn, 0.0f);
    _pc_add_side(f, right, 4, turn, -90.0f);
    _pc_add_side(f, left, 4, turn, 90.0f);
}

void _pc_draw_post_foot(PC_GRAPHICS *g, const PC_POST_PARTS *art,
                        const PC_VEC2 foot, float degrees, const PC_VEC2 eye)
{
    static const _PC_CORNER top[4] = {{-2.9f, 2.9f, FOOT_TOP, 105, 1},
                                      {2.9f, 2.9f, FOOT_TOP, 121, 1},
                                      {2.9f, -2.9f, FOOT_TOP, 121, 17},
                                      {-2.9f, -2.9f, FOOT_TOP, 105, 17}};
    static const _PC_CORNER side[4] = {{2.9f, -2.9f, FOOT_TOP, 1, 67},
                                       {2.9f, 2.9f, FOOT_TOP, 17, 67},
                                       {2.9f, 2.9f, 0.0f, 17, 73},
                                       {2.9f, -2.9f, 0.0f, 1, 73}};
    _PC_FACES f;
    int i;

    _pc_begin_faces(&f, g, art->faces, foot, degrees, eye);
    for (i = 0; i < 4; i++) {
        _pc_add_side(&f, side, 4, (float)i * 90.0f, 0.0f);
    }
    _pc_add_side(&f, top, 4, 0.0f, 0.0f);
    _pc_flush_faces(&f);
}

void _pc_draw_tall_lamp(PC_GRAPHICS *g, const PC_POST_PARTS *art,
                        const PC_PROP *lamp, float base, const PC_VEC2 eye)
{
    const bool twin = lamp->kind == PC_PROP_LAMP_DOUBLE;
    const float reach = twin ? DOUBLE_REACH : LAMP_REACH;
    const int arms = twin ? 2 : 1;
    _PC_FACES f;
    int i;

    _pc_begin_faces(&f, g, art->faces, lamp->foot, lamp->angle, eye);
    add_pole(&f, base);
    for (i = 0; i < arms; i++) {
        const float turn = i == 0 ? ARM_TURN : -ARM_TURN;

        add_neck(&f, turn, twin);
        add_arm(&f, turn, reach);
    }
    for (i = 0; i < arms; i++) {
        const _PC_PART end = {0.0f, i == 0 ? reach : -reach, 0.0f};
        PC_VEC2 middle;

        _pc_place_part(middle, lamp->foot, lamp->angle, end);
        _pc_add_globe(&f, middle);
    }
    _pc_flush_faces(&f);
}

static void add_stem(_PC_FACES *f, float base)
{
    add_pole(f, base);
    add_neck(f, ARM_TURN, false);
    add_arm(f, ARM_TURN, SIGNAL_REACH);
}

void _pc_draw_tall_signal(PC_GRAPHICS *g, const PC_POST_PARTS *art,
                          const PC_LIGHT *light, int lit, float base,
                          const PC_VEC2 eye)
{
    const float c = cosf(light->angle * DEG_TO_RAD);
    const float s = sinf(light->angle * DEG_TO_RAD);
    /* How far to the traffic's left the eye is. */
    const float left = s * (eye[0] - light->foot[0]) -
                       c * (eye[1] - light->foot[1]);
    /* From the pole's side of the head, the arm is in front of it. */
    const bool over = left < SIGNAL_REACH;
    _PC_FACES f;

    _pc_begin_faces(&f, g, art->faces, light->foot, light->angle, eye);
    if (!over) {
        add_stem(&f, base);
    }
    _pc_add_signal_head(&f, art->lit, lit);
    if (over) {
        add_stem(&f, base);
    }
    _pc_flush_faces(&f);
}
