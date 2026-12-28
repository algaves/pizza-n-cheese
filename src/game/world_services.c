/* What the garages and filling stations do for the player. */
#include <math.h>

#include "world_internal.h"

#define FILL_SECONDS 4.0f /* standing there, from empty to full */
#define REPAIR_SECONDS 4.0f /* and from wrecked to sound, in a garage */
#define STANDING 3.0f     /* km/h: slower than this */
#define CRAWL 2.0f        /* m/s that an empty tank leaves: walking pace */
#define EASE 1.0f         /* m/s under it from which the throttle falls */

void _pc_limit_empty(const PC_WORLD *w, PC_CONTROLS *controls)
{
    const PC_PLAYER *p = &w->players[0];
    const float speed = p->car.velocity[0] * (float)p->car.ppu /
                        p->handling.pixels_per_meter;

    /* The brakes work as ever; the engine only just keeps it moving. */
    if (p->fuel <= 0.0f && controls->throttle * speed > 0.0f) {
        controls->throttle *=
            fminf(fmaxf((CRAWL - fabsf(speed)) / EASE, 0.0f), 1.0f);
    }
}

void _pc_step_services(PC_WORLD *w, float dt)
{
    PC_PLAYER *p = &w->players[0];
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

        if (!_pc_is_on_area(w, s)) {
            continue;
        }
        if (s->kind == PC_SERVICE_FUEL) {
            p->fuel = fminf(p->fuel + dt / FILL_SECONDS, 1.0f);
        } else {
            _pc_repair_player(w, dt / REPAIR_SECONDS);
        }
    }
}
