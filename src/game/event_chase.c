/* A fugitive and the police behind: until he stands, and they with him. */
#include <math.h>

#include "people_internal.h"

#define CORNERED 600  /* steps in one place with the police near: he gives up */
#define NEAR 150.0f   /* pixels between their middles */
#define ABOUT 60.0f   /* pixels: less is no way out, however much he turns */
#define BESIDE 120.0f /* so near him they stop */

static float get_distance(const PC_WORLD *w, int a, int b)
{
    const float *p = w->traffic.cars[a].vehicle.collider.center;
    const float *q = w->traffic.cars[b].vehicle.collider.center;

    return hypotf(p[0] - q[0], p[1] - q[1]);
}

/* Backing away and trying again is not getting away either. */
static void count_pinned(PC_EMERGENCY *now, const PC_TRAFFIC_CAR *fugitive)
{
    const float *at = fugitive->vehicle.collider.center;

    if (now->pinned == 0 || hypotf(at[0] - now->pinned_at[0],
                                   at[1] - now->pinned_at[1]) > ABOUT) {
        now->pinned = 0;
        now->pinned_at[0] = at[0];
        now->pinned_at[1] = at[1];
    }
    now->pinned++;
}

void _pc_step_chase(PC_WORLD *w)
{
    PC_EMERGENCY *now = &w->events.now;
    const PC_TRAFFIC_CAR *fugitive = &w->traffic.cars[now->cars[0]];
    bool caught;
    int i;

    if (now->caught || fugitive->duty != PC_DUTY_FUGITIVE) {
        return;
    }
    count_pinned(now, fugitive);
    caught = fugitive->state == PC_TRAFFIC_STUCK;
    for (i = 1; i < now->car_count; i++) {
        caught = caught || ((fugitive->stood > CORNERED ||
                             now->pinned > CORNERED) &&
                            w->traffic.cars[now->cars[i]].duty ==
                                PC_DUTY_PURSUER &&
                            get_distance(w, now->cars[0], now->cars[i]) < NEAR);
    }
    if (caught) {
        now->caught = true;
        now->caught_at = w->traffic.step;
    }
}

/* True if it is one of the police, beside the fugitive. */
static bool is_there(const PC_WORLD *w, int index)
{
    return w->traffic.cars[index].duty == PC_DUTY_PURSUER &&
           get_distance(w, w->events.now.cars[0], index) < BESIDE;
}

bool _pc_is_halted(const PC_WORLD *w, int index)
{
    const PC_EMERGENCY *now = &w->events.now;
    const PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    int i;

    if (!now->caught || car->duty == PC_DUTY_NONE) {
        return false;
    }
    if (car->duty == PC_DUTY_FUGITIVE) {
        return true;
    }
    if (car->duty != PC_DUTY_PURSUER ||
        w->traffic.cars[now->cars[0]].duty != PC_DUTY_FUGITIVE) {
        return false;
    }
    if (is_there(w, index)) {
        return true;
    }
    /* Or it queues behind one that is there. */
    for (i = 1; i < now->car_count && car->stood > 0; i++) {
        if (now->cars[i] != index && is_there(w, now->cars[i]) &&
            get_distance(w, now->cars[i], index) < BESIDE) {
            return true;
        }
    }
    return false;
}
