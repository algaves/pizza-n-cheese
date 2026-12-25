/* The boxes that let the search of a curve skip what is far away. */
#include <math.h>

#include "level_internal.h"

void _pc_set_bounds(const PC_ROAD_SAMPLE *samples, int count, float box[4],
                    float (*runs)[4])
{
    int i;

    box[0] = box[2] = samples[0].x;
    box[1] = box[3] = samples[0].y;
    for (i = 1; i < count; i++) {
        box[0] = fminf(box[0], samples[i].x);
        box[1] = fminf(box[1], samples[i].y);
        box[2] = fmaxf(box[2], samples[i].x);
        box[3] = fmaxf(box[3], samples[i].y);
    }
    /* A run's box holds both ends of each of its segments. */
    for (i = 0; i < count - 1; i++) {
        const PC_ROAD_SAMPLE *s = &samples[i], *next = s + 1;
        float *run = runs[i / PC_ROAD_RUN];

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
