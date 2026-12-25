/* The level's buildings as static bodies. */
#include "world_internal.h"

void _pc_add_buildings(PC_WORLD *w, const PC_LEVEL *level)
{
    int i;

    for (i = 0; i < level->building_count; i++) {
        const PC_BUILDING *b = &level->buildings[i];
        PC_VEC2 center = {b->left + b->width / 2.0f,
                                b->top + b->height / 2.0f};
        PC_POLYGON shape;

        pc_init_rectangle_polygon(&shape, b->width, b->height);
        pc_set_polygon_position(&shape, center);
        pc_set_polygon_angle(&shape, b->angle);
        pc_init_body(&w->buildings[i], PC_BODY_STATIC, &shape, 0.0f);
    }
    w->building_count = level->building_count;
}
