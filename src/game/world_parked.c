/* The level's parked vehicles as bodies that can be pushed. */
#include "world_internal.h"

#define BRAKES 2.0f /* ground friction: left in gear, they hardly roll */

void _pc_add_parked_bodies(PC_WORLD *w, const PC_LEVEL *level)
{
    int i;

    for (i = 0; i < level->parked_count; i++) {
        const PC_PARKED *p = &level->parked[i];
        const PC_FLEET_VEHICLE *v = &pc_fleet[p->kind];
        PC_VEC2 position = {p->x, p->y};
        PC_POLYGON shape;

        pc_init_rectangle_polygon(&shape, v->length, v->width);
        pc_set_polygon_position(&shape, position);
        /* Before turning it: the inertia is of the upright box. */
        pc_init_body(&w->parked[i], PC_BODY_DYNAMIC, &shape, v->mass);
        w->parked[i].ground_friction = BRAKES;
        pc_set_polygon_angle(&w->parked[i].shape, p->angle);
        pc_init_damage(&w->parked_damage[i], p->kind);
    }
    w->parked_count = level->parked_count;
}
