/* The round: where it sends the player, and what each step moves on. */
#include <math.h>


#include "world_internal.h"

#define LEFT_AT 60.0f /* px from the door, and he has gone */
#define LAND 9.0f     /* px of height: not from under a bridge */

void pc_get_player_place(const PC_WORLD *w, PC_VEC2 out)
{
    const float *at = pc_is_on_foot(w) ? w->walker.person.place
                                       : w->car.collider.center;

    out[0] = at[0];
    out[1] = at[1];
}

void pc_seed_delivery(PC_WORLD *w, uint32_t seed)
{
    w->delivery.random = seed;
}

bool pc_get_delivery_target(const PC_WORLD *w, PC_VEC2 out)
{
    const PC_DELIVERY *d = &w->delivery;
    PC_VEC2 at;
    float best = INFINITY;
    int i, count;

    if (d->state != PC_JOB_TO_BASE && d->state != PC_JOB_DELIVERING) {
        return false;
    }
    pc_get_player_place(w, at);
    count = d->state == PC_JOB_TO_BASE ? w->stops.base_count : d->order_count;
    for (i = 0; i < count; i++) {
        const PC_STOP *stop;
        float away;

        if (d->state == PC_JOB_DELIVERING && !d->orders[i].open) {
            continue;
        }
        stop = d->state == PC_JOB_TO_BASE
                   ? &w->stops.bases[i]
                   : &w->stops.addresses[d->orders[i].address];
        away = hypotf(stop->at[0] - at[0], stop->at[1] - at[1]);
        if (away < best) {
            best = away;
            out[0] = stop->at[0];
            out[1] = stop->at[1];
        }
    }
    return best < INFINITY;
}

void _pc_step_delivery(PC_WORLD *w)
{
    PC_DELIVERY *d = &w->delivery;

    d->loaded = d->dropped = false;
    /* A boat takes him to no door, and neither does the air over one. */
    if (d->state == PC_JOB_NONE || pc_is_aboard(w) ||
        fabsf(pc_is_on_foot(w) ? w->walker.z : w->car_z) > LAND) {
        return;
    }
    if (d->state == PC_JOB_TO_BASE) {
        _pc_take_pizzas(w);
    } else if (d->state == PC_JOB_LOADING) {
        const float *base = w->stops.bases[d->base].door;
        PC_VEC2 at;

        pc_get_player_place(w, at);
        if (hypotf(at[0] - base[0], at[1] - base[1]) > LEFT_AT) {
            d->state = PC_JOB_DELIVERING;
            d->drop_order = -1;
            _pc_draw_orders(w);
        }
    } else {
        _pc_hand_over(w);
    }
}
