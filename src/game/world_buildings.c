/* The level's buildings as static bodies, and what some are for. */
#include "world_internal.h"

const char *_pc_add_buildings(PC_WORLD *w, const PC_LEVEL *level)
{
    const char *problem = NULL;
    int i;

    w->service_count = 0;
    for (i = 0; i < level->building_count; i++) {
        const PC_BUILDING *b = &level->buildings[i];
        PC_VEC2 center = {b->left + b->width / 2.0f,
                                b->top + b->height / 2.0f};
        PC_POLYGON shape;
        PC_SERVICE service;

        pc_init_rectangle_polygon(&shape, b->width, b->height);
        pc_set_polygon_position(&shape, center);
        pc_set_polygon_angle(&shape, b->angle);
        pc_init_body(&w->buildings[i], PC_BODY_STATIC, &shape, 0.0f);
        if (!pc_get_service(&service, b)) {
            continue;
        }
        if (w->service_count == PC_MAX_SERVICES) {
            problem = "too many garages and filling stations";
        } else {
            w->services[w->service_count++] = service;
        }
    }
    w->building_count = level->building_count;

    return problem;
}
