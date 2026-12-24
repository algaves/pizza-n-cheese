/* The level's buildings as static bodies. */
#include <math.h>

#include "world_internal.h"

#define REACH 48.0f /* farther than any body's corner from its center */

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
        pc_init_body(&w->buildings[i], PC_BODY_STATIC, &shape, 0.0f);
    }
    w->building_count = level->building_count;
}

/* True if the point is within REACH of the box's sides. */
static bool is_near(const PC_BODY *box, const PC_VEC2 point)
{
    const PC_POLYGON *shape = &box->shape;
    /* An unrotated rectangle: any corner gives the half size. */
    const float half_x = fabsf(shape->x[0] - shape->center[0]);
    const float half_y = fabsf(shape->y[0] - shape->center[1]);

    return fabsf(point[0] - shape->center[0]) < half_x + REACH &&
           fabsf(point[1] - shape->center[1]) < half_y + REACH;
}

int _pc_find_near_buildings(const PC_WORLD *w, const PC_BODY *bodies,
                            int count, PC_BODY *out)
{
    int i, k, found = 0;

    for (i = 0; i < w->building_count; i++) {
        for (k = 0; k < count; k++) {
            if (bodies[k].type == PC_BODY_DYNAMIC &&
                is_near(&w->buildings[i], bodies[k].shape.center)) {
                out[found++] = w->buildings[i];
                break;
            }
        }
    }
    return found;
}
