/* How far each mark has faded, with the player in its ring. */
#include <math.h>

#include "mark_fade.h"

#define RING 0.375f /* the ring's radius, of the picture's side */

const float *_pc_place_order_mark(const PC_WORLD *w, const PC_ORDER *order,
                                  float *side)
{
    const PC_STOP *stop = pc_get_order_stop(&w->stops, order);
    const bool on_foot = pc_is_on_foot(w);

    *side = on_foot ? _PC_ORDER_SIDE : _PC_THROW_SIDE;
    return on_foot ? stop->door : stop->at;
}

static void step(uint8_t *faded, const float *place, const float *at,
                 float side)
{
    if (hypotf(place[0] - at[0], place[1] - at[1]) <= RING * side) {
        *faded += *faded < _PC_FADE_STEPS;
    } else {
        *faded -= *faded > 0;
    }
}

void _pc_step_mark_fade(uint8_t faded[PC_MAX_PIZZAS],
                        uint8_t base_faded[PC_MAX_BASES], const PC_WORLD *w)
{
    const PC_DELIVERY *d = &w->delivery;
    PC_VEC2 place;
    int i;

    pc_get_player_place(w, place);
    for (i = 0; i < PC_MAX_PIZZAS; i++) {
        const float *at;
        float side;

        /* The next round's orders take these places anew. */
        if (d->state != PC_JOB_DELIVERING || i >= d->order_count ||
            !d->orders[i].open) {
            faded[i] = 0;
            continue;
        }
        at = _pc_place_order_mark(w, &d->orders[i], &side);
        step(&faded[i], place, at, side);
    }
    for (i = 0; i < PC_MAX_BASES; i++) {
        if (d->state != PC_JOB_TO_BASE || i >= w->stops.base_count) {
            base_faded[i] = 0;
            continue;
        }
        step(&base_faded[i], place, w->stops.bases[i].door, _PC_BASE_SIDE);
    }
}
