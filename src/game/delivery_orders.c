/*
 * Who orders: a place for each pizza, not too near and not too far; about one
 * in five is on a beach.
 */
#include <math.h>

#include "traffic_internal.h"
#include "world_internal.h"

#define NEAR 600.0f /* px in a straight line from the pizzeria */
#define FAR 3000.0f
#define BEACH_ONE_IN 5

/* The places on the beaches that are in reach of the pizzeria. */
static int find_beaches(const PC_STOPS *stops, const float *from, float near,
                        float far, int *found)
{
    int i, count = 0;

    for (i = 0; i < stops->beach_count; i++) {
        const float away = hypotf(stops->beaches[i].at[0] - from[0],
                                  stops->beaches[i].at[1] - from[1]);

        if (away >= near && away <= far) {
            found[count++] = i;
        }
    }
    return count;
}

void _pc_draw_orders(PC_WORLD *w)
{
    PC_DELIVERY *d = &w->delivery;
    const PC_STOPS *stops = &w->stops;
    const float *from = stops->bases[d->base].at;
    int found[PC_MAX_ADDRESSES], sand[PC_MAX_BEACH_ORDERS];
    int beaches, taken = 0, houses = 0;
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
    beaches = find_beaches(stops, from, near, far, sand);
    for (i = 0; i < d->order_count; i++) { /* each taken once */
        const bool beach =
            taken < beaches &&
            _pc_get_random(&d->random) % BEACH_ONE_IN == 0;
        int *list = beach ? sand : found;
        int *next = beach ? &taken : &houses;
        const int which =
            *next + (int)(_pc_get_random(&d->random) %
                          ((beach ? beaches : count) - *next));

        d->orders[i] =
            (PC_ORDER){.address = list[which], .beach = beach, .open = true};
        list[which] = list[(*next)++];
    }
}
