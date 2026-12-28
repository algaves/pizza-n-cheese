/* What loses pizzas: a hard crash, and the sea or the tow, which lose all. */
#include "pc/van.h"

#include "world_internal.h"

#define LOSS_FROM 6.0f /* m/s of change: a pizza, and one more for each */

/*
 * Of the hits of the step on the player's van. On foot he has the pizzas with
 * him, and afloat nothing is lost.
 */
void _pc_lose_in_crashes(PC_WORLD *w)
{
    const float armour =
        pc_get_van((PC_FLEET_KIND)w->players[0].car_damage.kind)->armour;
    int i, lost;

    if (pc_is_on_foot(w) || pc_is_afloat(w)) {
        return;
    }
    for (i = 0; i < w->hit_count; i++) {
        const PC_HIT *hit = &w->hits[i];

        if (hit->a.type != PC_HIT_CAR && hit->b.type != PC_HIT_CAR) {
            continue;
        }
        lost = (int)(hit->severity[hit->b.type == PC_HIT_CAR] * armour /
                     LOSS_FROM);
        while (lost-- > 0) {
            _pc_lose_pizza(w);
        }
    }
}

/* The van sinks or is towed, with what is in it. */
void _pc_lose_all(PC_WORLD *w)
{
    PC_DELIVERY *d = &w->players[0].delivery;

    if (d->pizzas == 0 || pc_is_on_foot(w)) {
        return;
    }
    d->pizzas = d->order_count = d->drop_steps = 0;
    d->state = PC_JOB_TO_BASE;
    d->lost = true;
}
