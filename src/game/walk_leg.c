/* The way between a corner and the curb of a crossing, round the posts. */
#include <math.h>

#include "level_internal.h"
#include "people_internal.h"

/* The legs of a crossing, to and from the curb, clear what stands by this. */
#define LEG_CLEAR 1.0f
#define SAMPLE 1.0f /* px between the places checked on one */

static bool is_leg_clear(const _PC_WALKER *b, const PC_VEC2 from,
                         const PC_VEC2 to)
{
    const float dx = to[0] - from[0], dy = to[1] - from[1];
    const int steps = (int)ceilf(hypotf(dx, dy) / SAMPLE);
    PC_HIT_REF near;
    int i;

    for (i = 0; i <= steps; i++) {
        const float t = steps > 0 ? (float)i / (float)steps : 0.0f;
        const PC_VEC2 point = {from[0] + dx * t, from[1] + dy * t};

        if (_pc_find_obstacles(b->world, point, LEG_CLEAR, &near, 1) != 0) {
            return false;
        }
    }
    return true;
}

/*
 * A post may stand between a corner and the curb: then a point to go by, out
 * from the curb. offset is the curb's, from the road's middle. False if the
 * straight line will do, or nothing does.
 */
bool _pc_find_crossing_elbow(const _PC_WALKER *b, const _PC_ARM *a, float offset,
                       const PC_VEC2 corner, const PC_VEC2 curb, PC_VEC2 by)
{
    static const float outs[] = {8.5f, 6.0f, 4.0f, 14.0f, 10.0f, 1.5f,
                                 19.0f, 12.0f, 2.5f, 24.0f};
    static const float shifts[] = {0.0f,  -3.0f, 3.0f, -6.0f,
                                   6.0f,  -9.0f, 9.0f,
                                   -12.0f, 12.0f};
    const float side = offset < 0.0f ? -1.0f : 1.0f;
    int i, k;

    if (is_leg_clear(b, corner, curb)) {
        return false;
    }
    for (i = 0; i < (int)(sizeof(outs) / sizeof(outs[0])); i++) {
        for (k = 0; k < (int)(sizeof(shifts) / sizeof(shifts[0])); k++) {
            _pc_get_road_place(a->path, a->at + shifts[k],
                               offset + side * outs[i], by);
            if (is_leg_clear(b, corner, by) && is_leg_clear(b, by, curb)) {
                return true;
            }
        }
    }
    return false;
}
