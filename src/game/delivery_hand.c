/* The pizzas: taken at a pizzeria's door, handed over at each, or lost. */
#include <math.h>

#include "pc/van.h"

#include "world_internal.h"

#define DOOR_REACH 14.0f /* px from a door, on foot */
#define STANDING 3.0f    /* km/h: slower than this */
#define DROP_STEPS 180   /* standing there, to hand a pizza over */

static bool is_at_door(const PC_WORLD *w, const PC_STOP *stop)
{
    PC_VEC2 at;

    pc_get_player_place(w, at);

    return hypotf(at[0] - stop->door[0], at[1] - stop->door[1]) <= DOOR_REACH;
}

/* Only on foot: the van does not fit at the door. */
void _pc_take_pizzas(PC_WORLD *w)
{
    PC_DELIVERY *d = &w->delivery;
    int i;

    for (i = 0; i < w->stops.base_count && pc_is_on_foot(w); i++) {
        if (is_at_door(w, &w->stops.bases[i])) {
            d->base = i;
            d->pizzas = pc_get_van((PC_FLEET_KIND)w->car_damage.kind)->pizzas;
            d->state = PC_JOB_LOADING;
            d->loaded = true;
            return;
        }
    }
}

/* Back to a pizzeria once no order is open. */
static void close_round(PC_DELIVERY *d)
{
    int i, left = 0;

    for (i = 0; i < d->order_count; i++) {
        left += d->orders[i].open;
    }
    if (left == 0) {
        d->state = PC_JOB_TO_BASE;
        d->order_count = 0;
    }
}

/*
 * The van standing on an order's stop, or him at its door: he has the pizzas
 * with him, so the van that he left delivers nothing.
 */
void _pc_hand_over(PC_WORLD *w)
{
    PC_DELIVERY *d = &w->delivery;
    const bool on_foot = pc_is_on_foot(w);
    int i, at = -1;

    if (on_foot || pc_get_player_speed(w) < STANDING) {
        for (i = 0; i < d->order_count && at < 0; i++) {
            const PC_STOP *stop = &w->stops.addresses[d->orders[i].address];

            if (d->orders[i].open && (on_foot ? is_at_door(w, stop)
                                              : _pc_is_on_area(w,
                                                               &stop->area))) {
                at = i;
            }
        }
    }
    d->drop_steps = at >= 0 && at == d->drop_order ? d->drop_steps + 1 : 0;
    d->drop_order = at;
    if (at >= 0 && d->drop_steps >= DROP_STEPS) {
        d->orders[at].open = false;
        d->pizzas--;
        d->delivered++;
        d->dropped = true;
        d->drop_steps = 0;
    }
    close_round(d);
}

/* One of those aboard, and with it the last open order. */
void _pc_lose_pizza(PC_WORLD *w)
{
    PC_DELIVERY *d = &w->delivery;
    int i;

    if (d->pizzas == 0) {
        return;
    }
    d->pizzas--;
    d->drop_steps = 0;
    if (d->state == PC_JOB_LOADING) { /* no orders are drawn yet */
        if (d->pizzas == 0) {
            d->state = PC_JOB_TO_BASE;
        }
        return;
    }
    for (i = d->order_count - 1; i >= 0; i--) {
        if (d->orders[i].open) {
            d->orders[i].open = false;
            break;
        }
    }
    close_round(d);
}
