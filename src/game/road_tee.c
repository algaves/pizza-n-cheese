/* Where a road ends on another that goes on: a T. */
#include <math.h>
#include <string.h>

#include "level_internal.h"

#define INSIDE 8.0f /* so deep in the other road, at least, is the end */
#define BACK 4      /* samples from an end, to tell which way it comes */

/* The road that goes past an open end, if it goes on far enough each way. */
static bool find_through(_PC_NEAREST *through, const PC_ROAD_NETWORK *network,
                         const PC_ROAD_PATH *path, const PC_ROAD_SAMPLE *end)
{
    int r;

    through->path = NULL;
    for (r = 0; r < network->count; r++) {
        const PC_ROAD_PATH *other = &network->paths[r];
        const float length = other->samples[other->count - 1].distance;
        const _PC_POLYLINE line = {other->samples, other->runs, other->count,
                                   PC_ROAD_SAMPLE_STEP};
        _PC_NEAREST best = {.offset = other->width / 2.0f - INSIDE,
                            .path = NULL};
        const float limit = best.offset;

        if (other == path) {
            continue;
        }
        _pc_find_nearest(&best, &line, end->x, end->y);
        if (best.offset < limit &&
            (other->closed || (best.along > path->width &&
                               length - best.along > path->width)) &&
            (through->path == NULL || best.offset < through->offset)) {
            *through = best;
            through->path = other;
        }
    }
    return through->path != NULL;
}

void _pc_find_tees(PC_ROAD_NETWORK *network)
{
    int r, e;

    for (r = 0; r < network->count; r++) {
        PC_ROAD_PATH *path = &network->paths[r];

        memset(path->tees, 0, sizeof(path->tees));
        for (e = 0; e < 2 && !path->closed && path->count > BACK; e++) {
            const PC_ROAD_SAMPLE *end =
                &path->samples[e == 0 ? 0 : path->count - 1];
            const PC_ROAD_SAMPLE *back = e == 0 ? end + BACK : end - BACK;
            PC_TEE *tee = &path->tees[e];
            _PC_NEAREST through;
            float x, y, length;

            if (!find_through(&through, network, path, end)) {
                continue;
            }
            /* Square to the other road, the way this one comes. */
            x = -through.forward[1];
            y = through.forward[0];
            length = hypotf(x, y);
            if (x * (end->x - back->x) + y * (end->y - back->y) < 0.0f) {
                length = -length;
            }
            tee->at[0] = end->x - through.away[0];
            tee->at[1] = end->y - through.away[1];
            tee->way[0] = x / length;
            tee->way[1] = y / length;
        }
    }
}

bool _pc_is_past_tee(const _PC_NEAREST *best, float x, float y)
{
    const PC_ROAD_PATH *path = best->path;
    const float length = path->samples[path->count - 1].distance;
    int e;

    for (e = 0; e < 2; e++) {
        const PC_TEE *tee = &path->tees[e];

        if ((e == 0 ? best->along : length - best->along) < path->width &&
            (x - tee->at[0]) * tee->way[0] + (y - tee->at[1]) * tee->way[1] >
                0.0f) {
            return true;
        }
    }
    return false;
}
