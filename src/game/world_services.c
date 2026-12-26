/* What the garages and filling stations do for the player. */
#include <math.h>

#include "world_internal.h"

#define FILL_SECONDS 4.0f /* standing there, from empty to full */
#define REPAIR_SECONDS 4.0f /* and from wrecked to sound, in a garage */
#define STANDING 3.0f     /* km/h: slower than this */
#define CRAWL 2.0f        /* m/s that an empty tank leaves: walking pace */
#define EASE 1.0f         /* m/s under it from which the throttle falls */

/* True if its nose, its middle or its tail is over the forecourt. */
static bool is_on_forecourt(const PC_WORLD *w, const PC_SERVICE *s)
{
    const PC_POLYGON *car = &w->car.collider;
    const float half = pc_fleet[w->car_damage.kind].length / 2.0f;
    const float turn = car->angle / _PC_DEGREES;
    int i;

    for (i = -1; i <= 1; i++) {
        const PC_VEC2 point = {
            car->center[0] + half * (float)i * cosf(turn),
            car->center[1] + half * (float)i * sinf(turn)};
        PC_VEC2 at;

        pc_get_service_offset(s, point, at);
        if (at[0] >= s->from && at[0] <= s->to &&
            fabsf(at[1]) <= s->half_width) {
            return true;
        }
    }
    return false;
}

void _pc_limit_empty(const PC_WORLD *w, PC_CONTROLS *controls)
{
    const float speed = w->car.velocity[0] * (float)w->car.ppu /
                        w->handling.pixels_per_meter;

    /* The brakes work as ever; the engine only just keeps it moving. */
    if (w->fuel <= 0.0f && controls->throttle * speed > 0.0f) {
        controls->throttle *=
            fminf(fmaxf((CRAWL - fabsf(speed)) / EASE, 0.0f), 1.0f);
    }
}

void _pc_step_services(PC_WORLD *w, float dt)
{
    int i;

    if (pc_get_player_health(w) <= 0.0f) {
        _pc_tow_player(w);
        return;
    }
    if (pc_get_player_speed(w) >= STANDING) {
        return;
    }
    for (i = 0; i < w->service_count; i++) {
        const PC_SERVICE *s = &w->services[i];

        if (!is_on_forecourt(w, s)) {
            continue;
        }
        if (s->kind == PC_SERVICE_FUEL) {
            w->fuel = fminf(w->fuel + dt / FILL_SECONDS, 1.0f);
        } else {
            _pc_repair_player(w, dt / REPAIR_SECONDS);
        }
    }
}
