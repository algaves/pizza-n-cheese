/* The order of the crates and standing cones, which lean over each other. */
#include <math.h>

#include "pc/solids.h"

#define DEG_TO_RAD 0.017453293f

/* How far a footprint goes from its middle along the unit vector (x, y). */
static float get_reach(const PC_FOOTPRINT *f, float x, float y)
{
    const float c = cosf(f->angle * DEG_TO_RAD);
    const float s = sinf(f->angle * DEG_TO_RAD);

    return f->half * (fabsf(c * x + s * y) + fabsf(c * y - s * x));
}

/*
 * True if a must be drawn after b: of the lines along the sides of both, the
 * one that keeps them farthest apart has a and the eye on the same side.
 */
static bool is_after(const PC_FOOTPRINT *a, const PC_FOOTPRINT *b,
                     const PC_VEC2 eye)
{
    float best = -INFINITY;
    bool after = false;
    int i;

    for (i = 0; i < 4; i++) {
        const float turn =
            ((i < 2 ? a : b)->angle + 90.0f * (float)(i % 2)) * DEG_TO_RAD;
        float x = cosf(turn), y = sinf(turn);
        float from_a = a->at[0] * x + a->at[1] * y;
        float from_b = b->at[0] * x + b->at[1] * y;
        float gap, middle;

        if (from_a > from_b) { /* point from a to b */
            x = -x;
            y = -y;
            from_a = -from_a;
            from_b = -from_b;
        }
        from_a += get_reach(a, x, y);
        from_b -= get_reach(b, x, y);
        gap = from_b - from_a;
        if (gap > best) {
            best = gap;
            middle = (from_a + from_b) / 2.0f;
            after = eye[0] * x + eye[1] * y < middle;
        }
    }
    return after;
}

void pc_sort_footprints(const PC_FOOTPRINT *footprints, int count,
                        const PC_VEC2 eye, int *order)
{
    bool drawn[PC_MAX_FOOTPRINTS] = {false};
    int n, i, j;

    for (n = 0; n < count; n++) {
        int next = -1;

        for (i = 0; i < count && next < 0; i++) {
            if (drawn[i]) {
                continue;
            }
            for (j = 0; j < count; j++) {
                if (j != i && !drawn[j] &&
                    is_after(&footprints[i], &footprints[j], eye)) {
                    break;
                }
            }
            next = j == count ? i : -1;
        }
        for (i = 0; next < 0; i++) { /* a ring: any of them */
            next = drawn[i] ? -1 : i;
        }
        drawn[next] = true;
        order[n] = next;
    }
}
