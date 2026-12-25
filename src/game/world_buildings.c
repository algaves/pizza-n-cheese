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

/* Buildings only matter to what can move, but for who keeps to its lane. */
static bool is_needed(const PC_WORLD *w, const PC_BODY *building,
                      const PC_BODY *player, const _PC_SCRATCH *s)
{
    int i;

    if (is_near(building, player->shape.center)) {
        return true;
    }
    for (i = 0; i < s->buildings; i++) {
        const bool on_lane =
            i >= s->traffic &&
            w->traffic.cars[i - s->traffic].state == PC_TRAFFIC_DRIVING;

        if (s->bodies[i].type == PC_BODY_DYNAMIC && !on_lane &&
            is_near(building, s->bodies[i].shape.center)) {
            return true;
        }
    }
    return false;
}

void _pc_add_near_buildings(const PC_WORLD *w, const PC_BODY *player,
                            _PC_SCRATCH *s)
{
    int i, found = 0;

    for (i = 0; i < w->building_count; i++) {
        if (is_needed(w, &w->buildings[i], player, s)) {
            s->bodies[s->buildings + found] = w->buildings[i];
            s->building_index[found++] = i;
        }
    }
    s->player = s->buildings + found;
}
