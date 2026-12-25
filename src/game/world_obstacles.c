/* What never moves, as static bodies: the buildings and the trees. */
#include <math.h>

#include "world_internal.h"

#define REACH 48.0f /* farther than any body's corner from its center */

/* True if the point is within reach of the rectangle's sides, as it is turned. */
static bool is_near(const PC_BODY *box, const PC_VEC2 point, float reach)
{
    const PC_POLYGON *shape = &box->shape;
    const float x = point[0] - shape->center[0];
    const float y = point[1] - shape->center[1];
    int i;

    for (i = 0; i < 2; i++) { /* the first two sides, which are square */
        const float dx = shape->x[i + 1] - shape->x[i];
        const float dy = shape->y[i + 1] - shape->y[i];
        const float length = hypotf(dx, dy);

        if (fabsf(x * dx + y * dy) / length >= length / 2.0f + reach) {
            return false;
        }
    }
    return true;
}

int _pc_find_obstacles(const PC_WORLD *w, const PC_VEC2 point, float reach,
                       PC_HIT_REF *out, int max)
{
    const float limit = _PC_TREE_RADIUS + reach;
    /* As far as the corner of a square of limit, turned */
    const float far = 1.4143f * limit;
    const PC_VEC2 low = {point[0] - far, point[1] - far};
    const PC_VEC2 high = {point[0] + far, point[1] + far};
    uint16_t found[PC_MAX_CELL_ITEMS];
    int i, near, count = 0;

    near = pc_find_in_cells(&w->building_cells, low, high, found);
    for (i = 0; i < near && count < max; i++) {
        if (is_near(&w->buildings[found[i]], point, reach)) {
            out[count++] = (PC_HIT_REF){PC_HIT_BUILDING, (int16_t)found[i]};
        }
    }
    near = pc_find_in_cells(&w->prop_cells, low, high, found);
    for (i = 0; i < near && count < max; i++) {
        const PC_PROP *prop = &w->props.items[found[i]];

        if (pc_is_tree(prop->kind) && fabsf(point[0] - prop->foot[0]) < limit &&
            fabsf(point[1] - prop->foot[1]) < limit) {
            out[count++] = (PC_HIT_REF){PC_HIT_TREE, (int16_t)found[i]};
        }
    }
    return count;
}

void _pc_get_obstacle(const PC_WORLD *w, PC_HIT_REF ref, PC_BODY *out)
{
    const float r = _PC_TREE_RADIUS, c = r * 0.70710678f;
    PC_VEC2 points[8] = {{r, 0}, {c, c}, {0, r}, {-c, c},
                         {-r, 0}, {-c, -c}, {0, -r}, {c, -c}};
    PC_VEC2 center = {0.0f, 0.0f}, foot;
    PC_POLYGON shape;

    if (ref.type == PC_HIT_BUILDING) {
        *out = w->buildings[ref.index];
        return;
    }
    foot[0] = w->props.items[ref.index].foot[0];
    foot[1] = w->props.items[ref.index].foot[1];
    pc_init_polygon(&shape, points, 8, center);
    pc_set_polygon_position(&shape, foot);
    pc_init_body(out, PC_BODY_STATIC, &shape, 0.0f);
}

static bool is_before(PC_HIT_REF a, PC_HIT_REF b)
{
    return a.type != b.type ? a.type < b.type : a.index < b.index;
}

/* Keeps them in order, so that who found one first does not matter. */
static int insert(_PC_SCRATCH *s, int count, PC_HIT_REF ref)
{
    PC_HIT_REF *refs = s->obstacle_refs;
    int at = count, i;

    while (at > 0 && is_before(ref, refs[at - 1])) {
        at--;
    }
    if (at > 0 && !is_before(refs[at - 1], ref)) { /* it is there already */
        return count;
    }
    if (count == _PC_MAX_OBSTACLES) {
        s->full = true;
        return count;
    }
    for (i = count; i > at; i--) {
        refs[i] = refs[i - 1];
    }
    refs[at] = ref;

    return count + 1;
}

void _pc_add_near_obstacles(const PC_WORLD *w, const PC_BODY *player,
                            _PC_SCRATCH *s)
{
    PC_HIT_REF near[_PC_MAX_OBSTACLES];
    int i, k, count = 0;

    s->full = false;
    for (i = -1; i < s->obstacles; i++) { /* the player's first: none is lost */
        const PC_BODY *body = i < 0 ? player : &s->bodies[i];
        /* They only matter to what can move, but for who keeps to its lane. */
        const bool on_lane =
            i >= s->traffic &&
            w->traffic.cars[i - s->traffic].state == PC_TRAFFIC_DRIVING;
        int found;

        if (body->type != PC_BODY_DYNAMIC || on_lane) {
            continue;
        }
        found = _pc_find_obstacles(w, body->shape.center, REACH, near,
                                   _PC_MAX_OBSTACLES);
        s->full = s->full || found == _PC_MAX_OBSTACLES;
        for (k = 0; k < found; k++) {
            count = insert(s, count, near[k]);
        }
    }
    for (i = 0; i < count; i++) {
        _pc_get_obstacle(w, s->obstacle_refs[i], &s->bodies[s->obstacles + i]);
    }
    s->player = s->obstacles + count;
}
