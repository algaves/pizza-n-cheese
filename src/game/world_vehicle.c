/* One way to look at the vehicles, held in different arrays. */
#include "pc/vehicle_body.h"
#include "pc/world.h"

bool pc_get_world_vehicle(const PC_WORLD *w, PC_HIT_REF ref,
                          PC_WORLD_VEHICLE *out)
{
    PC_BODY car;
    const PC_BODY *body;

    if (ref.type == PC_HIT_CAR) {
        pc_load_vehicle_body(&car, &w->car, &w->handling);
        body = &car;
        out->shape = &w->car.collider;
        out->damage = &w->car_damage;
        out->throttle = w->throttle;
    } else if (ref.type == PC_HIT_PARKED && ref.index >= 0 &&
               ref.index < w->parked_count) {
        body = &w->parked[ref.index];
        out->shape = &body->shape;
        out->damage = &w->parked_damage[ref.index];
        out->throttle = 0.0f;
    } else {
        return false;
    }
    out->velocity[0] = body->velocity[0];
    out->velocity[1] = body->velocity[1];
    out->kind = out->damage->kind;

    return true;
}
