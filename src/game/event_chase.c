/* A fugitive and the police behind: until he stands, and they with him. */
#include <math.h>

#include "people_internal.h"

#define CORNERED 600  /* steps standing with the police near: he gives up */
#define NEAR 150.0f   /* pixels between their middles */
#define BESIDE 120.0f /* so near him they stop */

static float get_distance(const PC_WORLD *w, int a, int b)
{
    const float *p = w->traffic.cars[a].vehicle.collider.center;
    const float *q = w->traffic.cars[b].vehicle.collider.center;

    return hypotf(p[0] - q[0], p[1] - q[1]);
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
    caught = fugitive->state == PC_TRAFFIC_STUCK;
    for (i = 1; i < now->car_count; i++) {
        caught = caught || (fugitive->still > CORNERED &&
                            w->traffic.cars[now->cars[i]].duty ==
                                PC_DUTY_PURSUER &&
                            get_distance(w, now->cars[0], now->cars[i]) < NEAR);
    }
    if (caught) {
        now->caught = true;
        now->caught_at = w->traffic.step;
    }
}

bool _pc_is_halted(const PC_WORLD *w, int index)
{
    const PC_EMERGENCY *now = &w->events.now;
    const uint8_t duty = w->traffic.cars[index].duty;

    return now->caught &&
           (duty == PC_DUTY_FUGITIVE ||
            (duty == PC_DUTY_PURSUER &&
             w->traffic.cars[now->cars[0]].duty == PC_DUTY_FUGITIVE &&
             get_distance(w, now->cars[0], index) < BESIDE));
}
