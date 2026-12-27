/* The round: load at a pizzeria, stand at each door, come back. */
#include <math.h>

#include "pc/timestep.h"
#include "pc/van.h"

#include "world_internal.h"

#define ICON_REACH 10.0f /* px from the van's sides to the pizzas' icon */
#define LEFT_AT 60.0f    /* px from there, and the van has gone */
#define STANDING 3.0f    /* km/h: slower than this */
#define DROP_STEPS 180   /* standing, to hand a pizza over */
#define LAND 9.0f        /* px of height: not from under a bridge */

void pc_get_player_place(const PC_WORLD *w, PC_VEC2 out)
{
    out[0] = w->car.collider.center[0];
    out[1] = w->car.collider.center[1];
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

static void take_pizzas(PC_WORLD *w)
{
    PC_DELIVERY *d = &w->delivery;
    int i;

    for (i = 0; i < w->stops.base_count; i++) {
        if (_pc_is_near_player(w, w->stops.bases[i].at, ICON_REACH)) {
            d->base = i;
            d->pizzas = pc_get_van((PC_FLEET_KIND)w->car_damage.kind)->pizzas;
            d->state = PC_JOB_LOADING;
            d->loaded = true;
            return;
        }
    }
}

static void hand_over(PC_WORLD *w)
{
    PC_DELIVERY *d = &w->delivery;
    int i, at = -1, left = 0;

    if (pc_get_player_speed(w) < STANDING) {
        for (i = 0; i < d->order_count && at < 0; i++) {
            if (d->orders[i].open &&
                _pc_is_on_area(w, &w->stops.addresses[d->orders[i].address]
                                      .area)) {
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
    for (i = 0; i < d->order_count; i++) {
        left += d->orders[i].open;
    }
    if (left == 0) {
        d->state = PC_JOB_TO_BASE;
        d->order_count = 0;
    }
}

void _pc_step_delivery(PC_WORLD *w)
{
    PC_DELIVERY *d = &w->delivery;

    d->loaded = d->dropped = false;
    /* A boat takes him to no door, and neither does the air over one. */
    if (d->state == PC_JOB_NONE || pc_is_aboard(w) ||
        fabsf(w->car_z) > LAND) {
        return;
    }
    if (d->state == PC_JOB_TO_BASE) {
        take_pizzas(w);
    } else if (d->state == PC_JOB_LOADING) {
        const float *base = w->stops.bases[d->base].at;
        PC_VEC2 at;

        pc_get_player_place(w, at);
        if (hypotf(at[0] - base[0], at[1] - base[1]) > LEFT_AT) {
            d->state = PC_JOB_DELIVERING;
            d->drop_order = -1;
            _pc_draw_orders(w);
        }
    } else {
        hand_over(w);
    }
}
