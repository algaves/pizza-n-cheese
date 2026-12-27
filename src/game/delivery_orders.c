/* Who orders: an address for each pizza, not too near and not too far. */
#include <math.h>

#include "traffic_internal.h"
#include "world_internal.h"

#define NEAR 600.0f /* px in a straight line from the pizzeria */
#define FAR 3000.0f

void _pc_draw_orders(PC_WORLD *w)
{
    PC_DELIVERY *d = &w->delivery;
    const PC_STOPS *stops = &w->stops;
    const float *from = stops->bases[d->base].at;
    int found[PC_MAX_ADDRESSES];
    float near = NEAR, far = FAR;
    int count, i;

    for (;;) {
        count = 0;
        for (i = 0; i < stops->address_count; i++) {
            const float away = hypotf(stops->addresses[i].at[0] - from[0],
                                      stops->addresses[i].at[1] - from[1]);

            if (away >= near && away <= far) {
                found[count++] = i;
            }
        }
        if (count >= d->pizzas || (near <= 0.0f && far > 30000.0f)) {
            break;
        }
        near = far > 12000.0f ? 0.0f : near;
        far *= 2.0f;
    }
    d->order_count = d->pizzas < count ? d->pizzas : count;
    d->pizzas = d->order_count;
    for (i = 0; i < d->order_count; i++) { /* each taken once */
        const int which = i + (int)(_pc_get_random(&d->random) % (count - i));

        d->orders[i] = (PC_ORDER){.address = found[which], .open = true};
        found[which] = found[i];
    }
}
