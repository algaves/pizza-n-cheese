/*
 * The four corners of a junction, and the pavement that goes on where a road
 * has no arm: the far side of a T, and the outer one of a bend.
 */
#include <math.h>

#include "level_internal.h"
#include "people_internal.h"

#define ARM 12.0f /* a road that goes on so far past the other has an arm */

bool _pc_has_arm(const _PC_WALKER *b, const _PC_QUARTERS *q, int k, int d)
{
    const PC_ROAD_PATH *path = &b->network->paths[q->road[k]];
    const float length = path->samples[path->count - 1].distance;
    const float room = d > 0 ? length - q->at[k] : q->at[k];

    return path->closed || room > q->half[1 - k] / q->sine + ARM;
}

/*
 * Where the pavement lines of the two arms cross: out pixels from both roads'
 * edges. along is from the junction, on each road.
 */
static void get_quarter(const _PC_QUARTERS *q, int d0, int d1, float out0,
                        float out1, PC_VEC2 point, float along[2])
{
    /* Along road 0 from road 1's edge, and the other way about. */
    const float a = (float)d0 * (q->half[1] + out1) / q->sine;
    const float c = (float)d1 * (q->half[0] + out0) / q->sine;
    const float dot = q->u[0][0] * q->u[1][0] + q->u[0][1] * q->u[1][1];
    int i;

    for (i = 0; i < 2; i++) {
        point[i] = q->center[i] + a * q->u[0][i] + c * q->u[1][i];
    }
    along[0] = a + c * dot;
    along[1] = c + a * dot;
}

/*
 * The same offset from both roads if there is room; else any two, as on the
 * far side of a T, where the post of a light is in the way.
 */
static bool add_corner(_PC_WALKER *b, _PC_QUARTERS *q, int d0, int d1)
{
    const int i = d0 > 0, k = d1 > 0;
    PC_VEC2 point;
    int n;

    q->corner[i][k] = PC_NO_CORNER;
    for (n = 0; n < _PC_WALK_OUTS * (_PC_WALK_OUTS + 1); n++) {
        const int both = n - _PC_WALK_OUTS; /* after the equal ones */
        const float out0 =
            _pc_walk_outs[both < 0 ? n : both / _PC_WALK_OUTS];
        const float out1 =
            _pc_walk_outs[both < 0 ? n : both % _PC_WALK_OUTS];

        get_quarter(q, d0, d1, out0, out1, point, q->along[i][k]);
        if (_pc_is_walk_clear(b, point[0], point[1])) {
            q->corner[i][k] = (uint16_t)_pc_add_corner(b, point);
            return q->corner[i][k] != PC_NO_CORNER;
        }
    }
    /* No room: the pavements end here. */
    get_quarter(q, d0, d1, _pc_walk_outs[0], _pc_walk_outs[0], point,
                q->along[i][k]);
    return true;
}

/* Across where arm d of road k would be: along the other road's pavement. */
static bool add_connector(_PC_WALKER *b, const _PC_QUARTERS *q, int k, int d)
{
    const int other = 1 - k;
    const float turn = q->u[0][0] * q->u[1][1] - q->u[0][1] * q->u[1][0];
    /* The side of the other road that faces that way. */
    const int side = (turn > 0.0f ? d : -d) * (k == 0 ? -1 : 1);
    float at[2];
    int corner[2], i;

    for (i = 0; i < 2; i++) {
        const int across = i == 0 ? -1 : 1;
        const int d0 = k == 0 ? d : across, d1 = k == 0 ? across : d;

        at[i] = q->at[other] + q->along[d0 > 0][d1 > 0][other];
        corner[i] = q->corner[d0 > 0][d1 > 0];
    }
    return _pc_trace_walk(b, &b->network->paths[q->road[other]], side, at[0],
                          at[1], corner[0], corner[1]);
}

bool _pc_add_corners(_PC_WALKER *b, _PC_QUARTERS *q)
{
    int k, d, i;

    for (i = 0; i < 4; i++) {
        if (!add_corner(b, q, i & 1 ? 1 : -1, i & 2 ? 1 : -1)) {
            return false;
        }
    }
    for (k = 0; k < 2; k++) {
        for (d = -1; d <= 1; d += 2) {
            if (!_pc_has_arm(b, q, k, d) && !add_connector(b, q, k, d)) {
                return false;
            }
        }
    }
    return true;
}
