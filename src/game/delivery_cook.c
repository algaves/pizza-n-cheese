/* The oven: a van's worth at a time, cooking while the player is away. */
#include "pc/van.h"

#include "world_internal.h"

#define COOK_STEPS 480 /* 4 s for each pizza */

void _pc_start_batch(PC_WORLD *w)
{
    PC_PLAYER *p = &w->players[0];
    p->delivery.oven_age = 0;
    p->delivery.oven_steps =
        pc_get_van((PC_FLEET_KIND)p->car_damage.kind)->pizzas * COOK_STEPS;
}

/* Counts on past cooked only for as long as the sign says so. */
void _pc_cook(PC_DELIVERY *d)
{
    if (d->oven_age < d->oven_steps + PC_OVEN_READY_STEPS) {
        d->oven_age++;
    }
}
