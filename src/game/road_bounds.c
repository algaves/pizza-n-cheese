/* The boxes that let the road search skip what is far away. */
#include <math.h>

#include "level_internal.h"

void _pc_set_road_bounds(PC_ROAD_PATH *path)
{
    int i;

    path->min_x = path->max_x = path->samples[0].x;
    path->min_y = path->max_y = path->samples[0].y;
    for (i = 1; i < path->count; i++) {
        path->min_x = fminf(path->min_x, path->samples[i].x);
        path->min_y = fminf(path->min_y, path->samples[i].y);
        path->max_x = fmaxf(path->max_x, path->samples[i].x);
        path->max_y = fmaxf(path->max_y, path->samples[i].y);
    }
    /* A run's box holds both ends of each of its segments. */
    for (i = 0; i < path->count - 1; i++) {
        const PC_ROAD_SAMPLE *s = &path->samples[i], *next = s + 1;
        float *run = path->runs[i / PC_ROAD_RUN];

        if (i % PC_ROAD_RUN == 0) {
            run[0] = run[2] = s->x;
            run[1] = run[3] = s->y;
        }
        run[0] = fminf(run[0], next->x);
        run[1] = fminf(run[1], next->y);
        run[2] = fmaxf(run[2], next->x);
        run[3] = fmaxf(run[3], next->y);
    }
}
