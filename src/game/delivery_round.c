/*
 * The round: the orders nearest first from the pizzeria, then nearest from the
 * last, in straight lines, and the time that each is given, by the drive to it:
 * the streets can make that five times as long.
 */
#include <math.h>

#include "pc/timestep.h"

#include "world_internal.h"

#define PACE 115.0f /* px/s along the streets, 46 km/h */
#define SPARE 13.0f /* seconds more for each order up to and with it */
#define ON_SAND 48.0f /* px/s: the walk from the van to the open and back, */
#define BOARD 4.0f    /* s: and getting out and in */

static float get_away(const PC_WORLD *w, const float *from, int order)
{
    const float *at =
        pc_get_order_stop(&w->stops, &w->delivery.orders[order])->at;

    return hypotf(at[0] - from[0], at[1] - from[1]);
}

void _pc_set_round(PC_WORLD *w)
{
    PC_DELIVERY *d = &w->delivery;
    const float *from = w->stops.bases[d->base].at;
    float length = 0.0f, walks = 0.0f;
    int i, k;

    for (i = 0; i < d->order_count; i++) {
        PC_ORDER next;
        int nearest = i;

        for (k = i + 1; k < d->order_count; k++) {
            if (get_away(w, from, k) < get_away(w, from, nearest)) {
                nearest = k;
            }
        }
        next = d->orders[nearest];
        d->orders[nearest] = d->orders[i];
        d->orders[i] = next;
        length += _pc_get_drive(&w->traffic.map, from,
                                pc_get_order_stop(&w->stops, &next)->at);
        from = pc_get_order_stop(&w->stops, &next)->at;
        if (next.beach) { /* those after it wait for that walk too */
            const PC_STOP *sand = pc_get_order_stop(&w->stops, &next);

            walks += 2.0f *
                         hypotf(sand->door[0] - sand->at[0],
                                sand->door[1] - sand->at[1]) /
                         ON_SAND +
                     BOARD;
        }
        d->orders[i].limit = d->orders[i].left =
            (int)((length / PACE + SPARE * (float)(i + 1) + walks) * 1000.0f /
                  PC_STEP_MS);
    }
}
