/* What never moves, as static bodies: buildings, trees, rails, posts, pumps. */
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

static bool is_near_rail(const PC_RAIL *rail, const PC_VEC2 point, float reach)
{
    PC_VEC2 way, place;
    const float length = _pc_get_rail_way(rail, way);

    _pc_get_rail_place(rail, point, place);

    return place[0] > -rail->lap - reach &&
           place[0] < length + rail->lap + reach && place[1] > -reach &&
           place[1] < _PC_RAIL_BACK + reach;
}

/* True if the point is within reach of the sides of a station's island. */
static bool is_near_pumps(const PC_SERVICE *s, const PC_VEC2 point,
                          float reach)
{
    PC_VEC2 at;

    pc_get_service_offset(s, point, at);

    return s->kind == PC_SERVICE_FUEL &&
           fabsf(at[0] - PC_PUMPS_AWAY) < PC_PUMPS_HALF_WIDTH + reach &&
           fabsf(at[1]) < PC_PUMPS_HALF_LENGTH + reach;
}

/* True if the foot is in the square of limit around the point. */
static bool is_close(const PC_VEC2 point, const PC_VEC2 foot, float limit)
{
    return fabsf(point[0] - foot[0]) < limit &&
           fabsf(point[1] - foot[1]) < limit;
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

        if (pc_is_tree(prop->kind) && is_close(point, prop->foot, limit)) {
            out[count++] = (PC_HIT_REF){PC_HIT_TREE, (int16_t)found[i]};
        }
    }
    near = pc_find_in_cells(&w->rail_cells, low, high, found);
    for (i = 0; i < near && count < max; i++) {
        if (is_near_rail(&w->rails[found[i]], point, reach)) {
            out[count++] = (PC_HIT_REF){PC_HIT_RAIL, (int16_t)found[i]};
        }
    }
    near = pc_find_in_cells(&w->prop_cells, low, high, found);
    for (i = 0; i < near && count < max; i++) {
        const PC_PROP *prop = &w->props.items[found[i]];

        if ((prop->kind == PC_PROP_LAMP || prop->kind == PC_PROP_LAMP_DOUBLE) &&
            is_close(point, prop->foot, _PC_POST_RADIUS + reach)) {
            out[count++] = (PC_HIT_REF){PC_HIT_LAMP, (int16_t)found[i]};
        }
    }
    near = pc_find_in_cells(&w->light_cells, low, high, found);
    for (i = 0; i < near && count < max; i++) {
        if (is_close(point, w->traffic.map.lights[found[i]].foot,
                     _PC_POST_RADIUS + reach)) {
            out[count++] = (PC_HIT_REF){PC_HIT_LIGHT, (int16_t)found[i]};
        }
    }
    /* So few that they need no index. */
    for (i = 0; i < w->service_count && count < max; i++) {
        if (is_near_pumps(&w->services[i], point, reach)) {
            out[count++] = (PC_HIT_REF){PC_HIT_PUMPS, (int16_t)i};
        }
    }
    return count;
}

static void init_rail_body(PC_BODY *body, const PC_RAIL *rail)
{
    PC_VEC2 center = {0.0f, 0.0f}, way, middle;
    const float half = _pc_get_rail_way(rail, way) / 2.0f, end = half + rail->lap;
    /* Along the piece from its middle, and out of the road */
    const float corners[6][2] = {{-half, 0.0f},          {half, 0.0f},
                                 {end, rail->cut[1]},    {end, _PC_RAIL_BACK},
                                 {-end, _PC_RAIL_BACK},  {-end, rail->cut[0]}};
    PC_VEC2 points[6];
    PC_POLYGON shape;
    int i;

    for (i = 0; i < 6; i++) {
        points[i][0] = corners[i][0] * way[0] - corners[i][1] * way[1];
        points[i][1] = corners[i][0] * way[1] + corners[i][1] * way[0];
    }
    middle[0] = (rail->from[0] + rail->to[0]) / 2.0f;
    middle[1] = (rail->from[1] + rail->to[1]) / 2.0f;
    pc_init_polygon(&shape, points, 6, center);
    pc_set_polygon_position(&shape, middle);
    pc_init_body(body, PC_BODY_STATIC, &shape, 0.0f);
}

static void init_pumps_body(PC_BODY *body, const PC_SERVICE *s)
{
    PC_POLYGON shape;
    PC_VEC2 middle;

    pc_get_service_place(s, PC_PUMPS_AWAY, 0.0f, middle);
    pc_init_rectangle_polygon(&shape, 2.0f * PC_PUMPS_HALF_LENGTH,
                              2.0f * PC_PUMPS_HALF_WIDTH);
    pc_set_polygon_position(&shape, middle);
    pc_set_polygon_angle(&shape,
                         atan2f(s->right[1], s->right[0]) * _PC_DEGREES);
    pc_init_body(body, PC_BODY_STATIC, &shape, 0.0f);
}

void _pc_get_obstacle(const PC_WORLD *w, PC_HIT_REF ref, PC_BODY *out)
{
    const float r = ref.type == PC_HIT_TREE ? _PC_TREE_RADIUS
                                            : _PC_POST_RADIUS;
    const float c = r * 0.70710678f;
    PC_VEC2 points[8] = {{r, 0}, {c, c}, {0, r}, {-c, c},
                         {-r, 0}, {-c, -c}, {0, -r}, {c, -c}};
    PC_VEC2 center = {0.0f, 0.0f}, foot;
    PC_POLYGON shape;

    if (ref.type == PC_HIT_BUILDING) {
        *out = w->buildings[ref.index];
        return;
    }
    if (ref.type == PC_HIT_RAIL) {
        init_rail_body(out, &w->rails[ref.index]);
        return;
    }
    if (ref.type == PC_HIT_PUMPS) {
        init_pumps_body(out, &w->services[ref.index]);
        return;
    }
    {
        const float *at = ref.type == PC_HIT_LIGHT
                              ? w->traffic.map.lights[ref.index].foot
                              : w->props.items[ref.index].foot;

        foot[0] = at[0];
        foot[1] = at[1];
    }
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
