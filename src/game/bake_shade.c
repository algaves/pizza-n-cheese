/* The soft shadows of the buildings with a look, as DESIGN.md says. */
#include <math.h>

#include "bake_internal.h"

#define DEG_TO_RAD 0.017453293f
#define NEAR_SOFT 3.0f /* pixels each way of the edge, at the wall */
#define SOFTER 0.32f   /* and more for each pixel that it falls away */
#define SLIDES 8       /* the shadow is the footprint slid in these steps */

/* Pixels to the east, and as many to the south. */
static float get_length(const PC_BUILDING *b)
{
    return fminf(9.0f + 9.0f * b->floors, 34.0f);
}

static float get_softness(float slid)
{
    return NEAR_SOFT + SOFTER * slid;
}

float _pc_get_shade_reach(const PC_BUILDING *b)
{
    const float length = get_length(b);
    /* Turned, it reaches past its sides by less than this. */
    const float turned = b->angle == 0.0f
                             ? 0.0f
                             : (hypotf(b->width, b->height) -
                                fminf(b->width, b->height)) / 2.0f;

    return turned + length + get_softness(length);
}

/* The least signed distance to the footprint slid, in units of its softness. */
static float find_depth(const PC_BUILDING *b, float wx, float wy)
{
    const float turn = b->angle * DEG_TO_RAD;
    const float c = cosf(turn), s = sinf(turn);
    const float px = wx * c + wy * s, py = wy * c - wx * s;
    const float length = get_length(b);
    float least = 1.0f;
    int i;

    for (i = 0; i <= SLIDES; i++) {
        const float slid = length * (float)i / SLIDES;
        /* South east, in its own directions */
        const float distance = _pc_get_box(
            px - slid * (c + s), py - slid * (c - s), b->width / 2.0f,
            b->height / 2.0f, b->look->form == NULL ? 9.0f
                                                    : b->look->form->radius);

        least = fminf(least, distance / get_softness(slid));
    }
    return least;
}

float _pc_get_shade(const PC_LEVEL *level, float x, float y)
{
    float most = 0.0f;
    int i;

    for (i = 0; i < level->building_count; i++) {
        const PC_BUILDING *b = &level->buildings[i];
        const float wx = x - b->left - b->width / 2.0f;
        const float wy = y - b->top - b->height / 2.0f;
        const float half = hypotf(b->width, b->height) / 2.0f + NEAR_SOFT;
        float amount;

        /* It falls to the south east, and gets softer on the way. */
        if (b->look == NULL || wx < -half || wy < -half ||
            wx > half + (1.0f + SOFTER) * get_length(b) ||
            wy > half + (1.0f + SOFTER) * get_length(b)) {
            continue;
        }
        amount = fminf(fmaxf(0.5f - 0.5f * find_depth(b, wx, wy), 0.0f), 1.0f);
        most = fmaxf(most, amount * amount * (3.0f - 2.0f * amount));
    }
    return most;
}
