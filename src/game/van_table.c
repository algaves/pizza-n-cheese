/* The delivery vehicles' numbers, and which of them the player drives. */
#include <math.h>
#include <stddef.h>

#include "pc/van.h"

#include "world_internal.h"

/* The tuning: docs/plans/gameplay.md, section 2. */
static const struct {
    PC_FLEET_KIND kind;
    PC_VAN van;
} vans[] = {
    {PC_FLEET_DELIVERY_A,
     {3, 6000.0f, 110000.0f, 0.9f, 1.0f, 0.5f, 300.0f, 1.0f, 12}},
    {PC_FLEET_DELIVERY_B,
     {5, 6000.0f, 90000.0f, 1.2f, 0.95f, 0.5f, 420.0f, 0.7f, 11}},
    {PC_FLEET_DELIVERY_C,
     {8, 6300.0f, 100000.0f, 1.5f, 0.9f, 0.7f, 240.0f, 1.0f, 10}},
    {PC_FLEET_DELIVERY_D,
     {2, 6000.0f, 130000.0f, 0.8f, 1.05f, 0.45f, 300.0f, 1.2f, 13}},
};

static const PC_VAN *find_van(PC_FLEET_KIND kind)
{
    size_t i;

    for (i = 0; i < sizeof(vans) / sizeof(vans[0]); i++) {
        if (vans[i].kind == kind) {
            return &vans[i].van;
        }
    }
    return NULL;
}

bool _pc_is_van(PC_FLEET_KIND kind)
{
    return find_van(kind) != NULL;
}

const PC_VAN *pc_get_van(PC_FLEET_KIND kind)
{
    const PC_VAN *van = find_van(kind);

    return van != NULL ? van : &vans[0].van;
}

/*
 * The demo's arcade feel over the realistic defaults: sharper steering, more
 * push, and a handbrake that slides sooner.
 */
void _pc_get_player_handling(PC_HANDLING *h, PC_FLEET_KIND kind)
{
    const PC_VAN *van = pc_get_van(kind);
    float k;

    pc_init_handling(h);
    h->steer_rate = 220.0f;
    h->steer_return = 400.0f;
    h->steer_falloff = 18.0f;
    h->handbrake_grip = 0.4f;
    h->engine_force = van->engine_force; /* much more spins the car */
    h->engine_power = van->engine_power;
    h->drag = van->drag;
    h->friction = van->friction;
    h->center_height = van->center_height;
    /* A heavier one turns and grips in proportion; it brakes longer. */
    k = pc_fleet[kind].mass / h->mass;
    h->mass = pc_fleet[kind].mass;
    h->inertia *= k;
    h->front_stiffness *= k;
    h->rear_stiffness *= k;
}

bool pc_set_player_van(PC_WORLD *w, PC_FLEET_KIND kind)
{
    PC_PLAYER *p = &w->players[0];
    const float angle = p->car.collider.angle / _PC_DEGREES;
    const PC_VEC2 way = {cosf(angle), sinf(angle)};
    const PC_VEC2 at = {p->car.collider.center[0], p->car.collider.center[1]};

    if (find_van(kind) == NULL) {
        return false;
    }
    p->car_damage.kind = kind;
    if (pc_is_aboard(w)) {
        _pc_get_player_handling(&p->van, kind);
    } else {
        _pc_stand_vehicle(&p->car, kind, at, way);
        _pc_get_player_handling(&p->handling, kind);
    }
    return true;
}
