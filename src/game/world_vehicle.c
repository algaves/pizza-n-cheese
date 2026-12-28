/* What is done to any vehicle, whichever array it is in. */
#include <math.h>

#include "world_internal.h"

float pc_get_player_speed(const PC_PLAYER *p)
{
    const float *v = p->car.velocity; /* world units/s */

    return hypotf(v[0], v[1]) * (float)p->car.ppu /
           (float)p->handling.pixels_per_meter * 3.6f;
}

float pc_get_player_health(const PC_PLAYER *p)
{
    const PC_DAMAGE *d = &p->car_damage;
    const float lost = d->zones[PC_ZONE_FRONT] + d->zones[PC_ZONE_REAR] +
                       d->zones[PC_ZONE_LEFT] + d->zones[PC_ZONE_RIGHT] +
                       2.0f * d->engine;

    return fmaxf(1.0f - lost / 3.0f, 0.0f);
}

void _pc_repair_player(PC_PLAYER *p, float amount)
{
    PC_DAMAGE *d = &p->car_damage;
    int i;

    for (i = 0; i < PC_DAMAGE_ZONES; i++) {
        d->zones[i] = fmaxf(d->zones[i] - amount, 0.0f);
    }
    d->engine = fmaxf(d->engine - amount, 0.0f);
}

bool pc_get_world_vehicle(const PC_WORLD *w, PC_HIT_REF ref,
                          PC_WORLD_VEHICLE *out)
{
    PC_BODY car;
    const PC_BODY *body;

    if (ref.type == PC_HIT_CAR && ref.index >= 0 &&
        ref.index < w->player_count) {
        const PC_PLAYER *p = &w->players[ref.index];

        pc_load_vehicle_body(&car, &p->car, &p->handling);
        body = &car;
        out->shape = &p->car.collider;
        out->damage = &p->car_damage;
        out->throttle = p->throttle;
    } else if (ref.type == PC_HIT_PARKED && ref.index >= 0 &&
               ref.index < w->parked_count) {
        body = &w->parked[ref.index];
        out->shape = &body->shape;
        out->damage = &w->parked_damage[ref.index];
        out->throttle = 0.0f;
    } else if (ref.type == PC_HIT_TRAFFIC && ref.index >= 0 &&
               ref.index < w->traffic.count) {
        const PC_TRAFFIC_CAR *driven = &w->traffic.cars[ref.index];
        PC_HANDLING handling;

        _pc_get_traffic_handling(&handling, driven->kind);
        pc_load_vehicle_body(&car, &driven->vehicle, &handling);
        body = &car;
        out->shape = &driven->vehicle.collider;
        out->damage = &w->traffic_damage[ref.index];
        out->throttle = driven->controls.throttle;
    } else {
        return false;
    }
    out->velocity[0] = body->velocity[0];
    out->velocity[1] = body->velocity[1];
    out->kind = out->damage->kind;

    return true;
}

void pc_repair_world(PC_WORLD *w)
{
    int i;

    for (i = 0; i < w->player_count; i++) {
        PC_PLAYER *p = &w->players[i];

        p->fuel = 1.0f;
        pc_init_damage(&p->car_damage, p->car_damage.kind);
    }
    for (i = 0; i < w->parked_count; i++) {
        pc_init_damage(&w->parked_damage[i], w->parked_damage[i].kind);
    }
    for (i = 0; i < w->traffic.count; i++) {
        pc_init_damage(&w->traffic_damage[i], w->traffic_damage[i].kind);
        if (w->traffic.cars[i].state == PC_TRAFFIC_STUCK) {
            w->traffic.cars[i].state = PC_TRAFFIC_KNOCKED; /* it goes on */
            w->traffic.cars[i].state_steps = 0;
        }
    }
}
