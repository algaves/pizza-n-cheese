/* The round: where it sends the player, and what each step moves on. */
#include <math.h>


#include "world_internal.h"

#define LEFT_AT 60.0f /* px from the door, and he has gone */
#define LAND 9.0f     /* px of height: not from under a bridge */

void pc_get_player_place(const PC_WORLD *w, PC_VEC2 out)
{
    const PC_PLAYER *p = &w->players[0];
    const float *at = pc_is_on_foot(w) ? p->walker.person.place
                                       : p->car.collider.center;

    out[0] = at[0];
    out[1] = at[1];
}

void pc_seed_delivery(PC_WORLD *w, uint32_t seed)
{
    w->players[0].delivery.random = seed;
}

bool pc_get_delivery_target(const PC_WORLD *w, PC_VEC2 out)
{
    const PC_DELIVERY *d = &w->players[0].delivery;
    const PC_STOP *stop = NULL;
    PC_VEC2 at;
    float best = INFINITY;
    int i;

    if (d->state != PC_JOB_TO_BASE && d->state != PC_JOB_DELIVERING) {
        return false;
    }
    if (d->state == PC_JOB_DELIVERING) {
        i = pc_get_delivery_order(d);
        stop = i < 0 ? NULL : pc_get_order_stop(&w->stops, &d->orders[i]);
        /* On foot, down to him on the sand: it is far from the lane. */
        if (i >= 0 && d->orders[i].beach && pc_is_on_foot(w)) {
            out[0] = stop->door[0];
            out[1] = stop->door[1];
            return true;
        }
    } else {
        pc_get_player_place(w, at);
        for (i = 0; i < w->stops.base_count; i++) {
            const PC_STOP *base = &w->stops.bases[i];
            const float away = hypotf(base->at[0] - at[0], base->at[1] - at[1]);

            if (away < best) {
                best = away;
                stop = base;
            }
        }
    }
    if (stop == NULL) {
        return false;
    }
    out[0] = stop->at[0];
    out[1] = stop->at[1];
    return true;
}

void _pc_step_delivery(PC_WORLD *w, bool horn)
{
    PC_PLAYER *p = &w->players[0];
    PC_DELIVERY *d = &p->delivery;

    _pc_cook(d);
    _pc_step_tosses(d);
    /* The clocks run wherever he is. */
    if (d->state == PC_JOB_DELIVERING) {
        _pc_run_clocks(d);
        _pc_close_round(d);
    }
    _pc_lose_in_crashes(w);
    if (d->state != PC_JOB_DELIVERING) {
        d->horn = horn;
    }
    /* A boat takes him to no door, and neither does the air over one. */
    if (d->state == PC_JOB_NONE || pc_is_aboard(w)) {
        return;
    }
    if (d->state == PC_JOB_DELIVERING) { /* each stop has its height */
        _pc_toss_pizza(w, horn);
        _pc_hand_over(w);
        return;
    }
    if (fabsf(pc_is_on_foot(w) ? p->walker.z : p->car_z) > LAND) {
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
            _pc_set_round(w);
            _pc_start_batch(w); /* for when he is back */
        }
    }
}
