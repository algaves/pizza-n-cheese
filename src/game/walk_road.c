/* The pavements beside a road, from each junction to the next. */
#include <stdlib.h>

#include "people_internal.h"

/* A junction on a road, to sort them along it. */
typedef struct STOP {
    float at;
    int junction, k;
} STOP;

static int compare_stops(const void *a, const void *b)
{
    const float d = ((const STOP *)a)->at - ((const STOP *)b)->at;

    return (d > 0.0f) - (d < 0.0f);
}

/* The pavement on one side between two junctions that follow on a road. */
static bool add_stretch(_PC_WALKER *b, const _PC_QUARTERS *all,
                        const STOP *from, const STOP *to, float wrap, int side)
{
    const STOP *stop[2] = {from, to};
    const PC_ROAD_PATH *path =
        &b->network->paths[all[from->junction].road[from->k]];
    float at[2] = {0.0f, 0.0f};
    int corner[2], i;

    for (i = 0; i < 2; i++) {
        const _PC_QUARTERS *q = &all[stop[i]->junction];
        const int k = stop[i]->k;
        /* The arm that leads to the other junction, and the side of it. */
        const int d = i == 0 ? 1 : -1;
        const float turn = q->u[0][0] * q->u[1][1] - q->u[0][1] * q->u[1][0];
        const int d_other = (turn > 0.0f ? side : -side) * (k == 0 ? 1 : -1);
        const int d0 = k == 0 ? d : d_other, d1 = k == 0 ? d_other : d;

        at[i] = q->at[k] + q->along[d0 > 0][d1 > 0][k] + (i == 1 ? wrap : 0.0f);
        corner[i] = q->corner[d0 > 0][d1 > 0];
    }
    return at[1] - at[0] < 1.0f ||
           _pc_trace_walk(b, path, side, at[0], at[1], corner[0], corner[1]);
}

bool _pc_add_road_walks(_PC_WALKER *b, const _PC_QUARTERS *all, int count,
                        int road)
{
    const PC_ROAD_PATH *path = &b->network->paths[road];
    const float length = path->samples[path->count - 1].distance;
    STOP stops[2 * PC_MAX_JUNCTIONS];
    int found = 0, i, k, side;

    for (i = 0; i < count; i++) {
        for (k = 0; k < 2; k++) {
            if (all[i].road[k] == road) {
                stops[found++] = (STOP){all[i].at[k], i, k};
            }
        }
    }
    qsort(stops, (size_t)found, sizeof(*stops), compare_stops);
    for (i = 0; i < found; i++) {
        const bool last = i + 1 == found;

        if (last && !path->closed) {
            break;
        }
        for (side = -1; side <= 1; side += 2) {
            if (!add_stretch(b, all, &stops[i], &stops[last ? 0 : i + 1],
                             last ? length : 0.0f, side)) {
                return false;
            }
        }
    }
    return true;
}
