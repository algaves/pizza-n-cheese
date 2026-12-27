/*
 * The round: the orders nearest first from the pizzeria, then nearest from the
 * last, and the time that each is given. Lengths are straight lines.
 */
#include <math.h>

#include "pc/timestep.h"

#include "world_internal.h"

#define PACE 110.0f /* px/s along the round, 44 km/h */
#define SPARE 12.0f /* seconds more for each order up to and with it */
#define SAND 20.0f  /* and for one on a beach, on its own limit */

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
    float length = 0.0f;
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
        length += get_away(w, from, i);
        from = pc_get_order_stop(&w->stops, &next)->at;
        d->orders[i].limit = d->orders[i].left =
            (int)((length / PACE + SPARE * (float)(i + 1) +
                   (next.beach ? SAND : 0.0f)) *
                  1000.0f / PC_STEP_MS);
    }
}
