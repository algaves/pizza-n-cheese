/*
 * From the van: a press of the horn on a stop throws the pizza to its door, or
 * to the towel on the beach. The order closes and pays at the throw; the box in
 * the air (PC_DELIVERY.tosses) only has to land, for the bell and the picture.
 */
#include <math.h>

#include "pc/van.h"

#include "world_internal.h"

#define REACH 32.0f /* px about the lane's mark, which is drawn so wide */
#define LAND 9.0f   /* px of height */
#define PACE 200.0f /* px/s of the box, over the ground */
#define LEAST_STEPS 48
#define MOST_STEPS 150

/* The van inside an order's circle. A boulevard's far lanes count too. */
static bool is_in_reach(const PC_WORLD *w, const PC_ORDER *order)
{
    const PC_PLAYER *p = &w->players[0];
    const PC_STOP *stop = pc_get_order_stop(&w->stops, order);
    const float *van = p->car.collider.center;

    if (fabsf(p->car_z -
              pc_get_height(&w->heights, stop->at[0], stop->at[1])) > LAND) {
        return false;
    }
    return hypotf(van[0] - stop->at[0], van[1] - stop->at[1]) <= REACH ||
           (!order->beach && _pc_is_on_area(w, &stop->area));
}

static void launch(PC_WORLD *w, const PC_ORDER *order)
{
    PC_PLAYER *p = &w->players[0];
    const PC_STOP *stop = pc_get_order_stop(&w->stops, order);
    const float *van = p->car.collider.center;
    PC_TOSS *toss = p->delivery.tosses;
    float steps;
    int i;

    /* A free one; with none, the first lands without its bell. */
    for (i = 1; i < PC_MAX_PIZZAS && toss->steps > 0; i++) {
        toss = &p->delivery.tosses[i];
    }
    steps = hypotf(stop->door[0] - van[0], stop->door[1] - van[1]) / PACE *
            120.0f;
    *toss = (PC_TOSS){
        .from = {van[0], van[1]},
        .to = {stop->door[0], stop->door[1]},
        .from_z = p->car_z,
        .to_z = pc_get_height(&w->heights, stop->door[0], stop->door[1]),
        .steps = (int)fminf(fmaxf(steps, LEAST_STEPS), MOST_STEPS),
        .beach = order->beach};
}

void _pc_step_tosses(PC_DELIVERY *d)
{
    int i;

    for (i = 0; i < PC_MAX_PIZZAS; i++) {
        PC_TOSS *toss = &d->tosses[i];

        if (toss->steps > 0 && ++toss->age >= toss->steps) {
            d->rang = true;
            d->on_beach = toss->beach;
            toss->steps = 0;
        }
    }
}

void _pc_toss_pizza(PC_WORLD *w, bool horn)
{
    PC_PLAYER *p = &w->players[0];
    PC_DELIVERY *d = &p->delivery;
    const bool pressed = horn && !d->horn;
    int i, at = -1;

    d->horn = horn;
    if (!pressed || d->pizzas == 0 || pc_is_on_foot(w) || pc_is_aboard(w)) {
        return;
    }
    /* One a press: of those in reach, the one with the least time left. */
    for (i = 0; i < d->order_count; i++) {
        if (d->orders[i].open && is_in_reach(w, &d->orders[i]) &&
            (at < 0 || d->orders[i].left < d->orders[at].left)) {
            at = i;
        }
    }
    if (at >= 0) {
        launch(w, &d->orders[at]);
        d->tossed = true;
        _pc_pay_order(d, at,
                      pc_get_van((PC_FLEET_KIND)p->car_damage.kind)->price);
        _pc_close_round(d);
    }
}
