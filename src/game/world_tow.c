/* A van with no health left is towed to the nearest garage, and repaired. */
#include <math.h>

#include "pc/collision.h"

#include "world_internal.h"

/* True if no vehicle or loose thing is where the player's would stand. */
static bool is_free(const PC_WORLD *w, const PC_PLAYER *p, const PC_VEC2 at,
                    const PC_VEC2 way)
{
    PC_VEHICLE car;
    PC_VEC2 push;
    int i;

    _pc_stand_vehicle(&car, p->car_damage.kind, at, way);
    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
        if (pc_collide_polygons(&car.collider, &w->bodies[i].shape, push)) {
            return false;
        }
    }
    for (i = 0; i < w->parked_count; i++) {
        if (pc_collide_polygons(&car.collider, &w->parked[i].shape, push)) {
            return false;
        }
    }
    for (i = 0; i < w->traffic.count; i++) {
        if (pc_collide_polygons(&car.collider,
                                &w->traffic.cars[i].vehicle.collider, push)) {
            return false;
        }
    }
    return true;
}

void _pc_tow_player(PC_WORLD *w, PC_PLAYER *p)
{
    const float *car = p->car.collider.center;
    float nearest = INFINITY;
    PC_VEC2 at, way;
    int i;

    for (i = 0; i < w->service_count; i++) {
        const PC_SERVICE *s = &w->services[i];
        /* Along the wall, with the street on its left: as its traffic goes. */
        const PC_VEC2 facing = {-s->right[0], -s->right[1]};
        const float away =
            hypotf(s->middle[0] - car[0], s->middle[1] - car[1]);
        PC_VEC2 place;

        pc_get_service_place(s, (s->from + s->to) / 2.0f, 0.0f, place);
        if (s->kind == PC_SERVICE_REPAIR && away < nearest &&
            is_free(w, p, place, facing)) {
            nearest = away;
            at[0] = place[0];
            at[1] = place[1];
            way[0] = facing[0];
            way[1] = facing[1];
        }
    }
    if (nearest == INFINITY) { /* no garage, or none is free */
        _pc_find_road(w, p, at, way);
    }
    _pc_lose_all(p);
    pc_init_damage(&p->car_damage, p->car_damage.kind);
    _pc_put_player(w, p, at, way);
}
