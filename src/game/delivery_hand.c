/* The pizzas: taken at a pizzeria's door, handed over at each, or lost. */
#include <math.h>
#include <string.h>

#include "pc/van.h"

#include "world_internal.h"

#define DOOR_REACH 14.0f /* px from a door, on foot */
#define STANDING 3.0f    /* km/h: slower than this */
#define DROP_STEPS 180   /* standing there, to hand a pizza over */
#define LAND 9.0f        /* px of height: not from under a bridge */

static bool is_at_door(const PC_WORLD *w, const PC_STOP *stop)
{
    PC_VEC2 at;

    pc_get_player_place(w, at);

    return hypotf(at[0] - stop->door[0], at[1] - stop->door[1]) <= DOOR_REACH;
}

/*
 * True on an order's stop: the van on a house's, standing, or he at its door;
 * on a beach's he alone, down on the sand.
 */
static bool is_delivering(const PC_WORLD *w, const PC_ORDER *order)
{
    const PC_STOP *stop = pc_get_order_stop(&w->stops, order);
    const bool on_foot = pc_is_on_foot(w);
    const float ground =
        order->beach
            ? pc_get_height(&w->heights, stop->door[0], stop->door[1])
            : 0.0f;

    if (fabsf((on_foot ? w->walker.z : w->car_z) - ground) > LAND) {
        return false;
    }
    if (on_foot) {
        return is_at_door(w, stop);
    }
    return !order->beach && pc_get_player_speed(w) < STANDING &&
           _pc_is_on_area(w, &stop->area);
}

/* Only on foot: the van does not fit at the door. */
void _pc_take_pizzas(PC_WORLD *w)
{
    PC_DELIVERY *d = &w->delivery;
    int i;

    if (d->oven_age < d->oven_steps) {
        return; /* still cooking */
    }
    /* Not while he is still getting out or in. */
    for (i = 0; i < w->stops.base_count && w->walker.seat == PC_SEAT_ON_FOOT;
         i++) {
        if (is_at_door(w, &w->stops.bases[i])) {
            d->base = i;
            d->pizzas = pc_get_van((PC_FLEET_KIND)w->car_damage.kind)->pizzas;
            d->state = PC_JOB_LOADING;
            /* What was left in a van is of the round before. */
            memset(w->parked_pizzas, 0, sizeof(w->parked_pizzas));
            d->loaded = true;
            return;
        }
    }
}

void _pc_close_round(PC_DELIVERY *d)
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

/* He has the pizzas with him, so the van that he left delivers nothing. */
void _pc_hand_over(PC_WORLD *w)
{
    PC_DELIVERY *d = &w->delivery;
    int i, at = -1;

    /* With none aboard, they wait in a van that he left. */
    for (i = 0; d->pizzas > 0 && i < d->order_count && at < 0; i++) {
        if (d->orders[i].open && is_delivering(w, &d->orders[i])) {
            at = i;
        }
    }
    d->drop_steps = at >= 0 && at == d->drop_order ? d->drop_steps + 1 : 0;
    d->drop_order = at;
    if (at >= 0 && d->drop_steps >= DROP_STEPS) {
        _pc_pay_order(d, at,
                      pc_get_van((PC_FLEET_KIND)w->car_damage.kind)->price);
        d->drop_steps = 0;
    }
    _pc_close_round(d);
}

/* One of those aboard, and with it the order with the least time left. */
void _pc_lose_pizza(PC_WORLD *w)
{
    PC_DELIVERY *d = &w->delivery;
    int i;

    if (d->pizzas == 0) {
        return;
    }
    d->pizzas--;
    d->lost = true;
    d->drop_steps = 0;
    if (d->state == PC_JOB_LOADING) { /* no orders are drawn yet */
        if (d->pizzas == 0) {
            d->state = PC_JOB_TO_BASE;
        }
        return;
    }
    i = pc_get_delivery_order(d);
    if (i >= 0) {
        d->orders[i].open = false;
    }
    _pc_close_round(d);
}
