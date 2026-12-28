/*
 * Who orders: a place for each pizza, not too near and not too far; about one
 * in five is on a beach, and one in five in a park or square.
 */
#include <math.h>

#include "traffic_internal.h"
#include "world_internal.h"

#define NEAR 600.0f /* px in a straight line from the pizzeria */
#define FAR 3000.0f
#define OPEN_ONE_IN 5 /* of each: beaches, parks */

/* The beaches' places, or the parks', that are in reach of the pizzeria. */
static int find_open(const PC_STOPS *stops, const float *from, float near,
                     float far, bool park, int *found)
{
    int i, count = 0;

    for (i = 0; i < stops->beach_count; i++) {
        const float away = hypotf(stops->beaches[i].at[0] - from[0],
                                  stops->beaches[i].at[1] - from[1]);

        if (stops->beaches[i].park == park && away >= near &&
            away <= far) {
            found[count++] = i;
        }
    }
    return count;
}

void _pc_draw_orders(PC_WORLD *w, PC_PLAYER *p)
{
    PC_DELIVERY *d = &p->delivery;
    const PC_STOPS *stops = &w->stops;
    const float *from = stops->bases[d->base].at;
    int found[PC_MAX_ADDRESSES];
    int sand[PC_MAX_BEACH_ORDERS], green[PC_MAX_BEACH_ORDERS];
    /* The houses, the beaches and the parks. */
    int *const lists[3] = {found, sand, green};
    int counts[3], taken[3] = {0, 0, 0};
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
    counts[0] = count;
    counts[1] = find_open(stops, from, near, far, false, sand);
    counts[2] = find_open(stops, from, near, far, true, green);
    for (i = 0; i < d->order_count; i++) { /* each taken once */
        const int roll = (int)(_pc_get_random(&d->random) % OPEN_ONE_IN);
        int k = roll == 0 ? 1 : roll == 1 ? 2 : 0;
        int which;

        k = taken[k] < counts[k] ? k : 0;
        which = taken[k] + (int)(_pc_get_random(&d->random) %
                                 (counts[k] - taken[k]));
        d->orders[i] = (PC_ORDER){
            .address = lists[k][which], .beach = k != 0, .open = true};
        lists[k][which] = lists[k][taken[k]++];
    }
}
