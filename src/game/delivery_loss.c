/* What loses pizzas: a hard crash, and the sea or the tow, which lose all. */
#include "pc/van.h"

#include "world_internal.h"

#define LOSS_FROM 6.0f /* m/s of change: a pizza, and one more for each */

/*
 * Of the hits of the step on the player's van. On foot he has the pizzas with
 * him, and afloat nothing is lost.
 */
void _pc_lose_in_crashes(PC_WORLD *w, PC_PLAYER *p)
{
    const float armour =
        pc_get_van((PC_FLEET_KIND)p->car_damage.kind)->armour;
    const int player = (int)(p - w->players);
    int i, lost;

    if (pc_is_on_foot(p) || pc_is_afloat(p)) {
        return;
    }
    for (i = 0; i < w->hit_count; i++) {
        const PC_HIT *hit = &w->hits[i];

        const bool second = pc_is_players_car(hit->b, player);

        if (!second && !pc_is_players_car(hit->a, player)) {
            continue;
        }
        lost = (int)(hit->severity[second] * armour /
                     LOSS_FROM);
        while (lost-- > 0) {
            _pc_lose_pizza(p);
        }
    }
}

/* The van sinks or is towed, with what is in it. */
void _pc_lose_all(PC_PLAYER *p)
{
    PC_DELIVERY *d = &p->delivery;

    if (d->pizzas == 0 || pc_is_on_foot(p)) {
        return;
    }
    d->pizzas = d->order_count = d->drop_steps = 0;
    d->state = PC_JOB_TO_BASE;
    d->lost = true;
}
