/*
 * A crossing on every arm that paints a zebra, with a light or without: from
 * corner to corner over the zebra's middle, in two over a boulevard's median;
 * with the turns that drive over it and its lanes.
 */
#include <math.h>
#include <string.h>

#include "bake_internal.h"
#include "level_internal.h"
#include "people_internal.h"

#define MAX_POINTS 64

/* True where bake_lanes.c paints a zebra, a little off the middle line. */
static bool has_zebra(const _PC_WALKER *b, const _PC_ARM *a)
{
    PC_VEC2 point;
    PC_ROAD_HIT hit;

    _pc_get_road_place(a->path, a->at, 3.0f, point);
    pc_find_road(&hit, b->network, point[0], point[1]);

    return hit.roads == 1 && _pc_is_crossing(&hit);
}

/*
 * That of a lane that ends on the arm, whichever half; without one, told from
 * the arm's way as _pc_add_lights does.
 */
static int find_phase(const PC_TRAFFIC_MAP *map, const _PC_ARM *a)
{
    const float half = a->path->width / 2.0f;
    PC_CROSSING all = {0};
    int phase;

    _pc_find_crossing_lanes(map, a, -half, half, &all);
    if (all.lane_count[0] == 0) {
        return fabsf(a->u[0]) < fabsf(a->u[1]);
    }
    phase = map->tracks[all.lanes[0]].phase;

    /* The other way drives over it too, as it leaves the junction. */
    return phase == PC_PHASE_FIRST || phase == PC_PHASE_SECOND ? PC_PHASE_BOTH
                                                               : phase;
}

/* A corner on the median is the zebra's point there: kept once. */
static bool is_apart(const PC_VEC2 a, const PC_VEC2 b)
{
    return hypotf(a[0] - b[0], a[1] - b[1]) > 0.01f;
}

/* From one corner to the other, over the offsets from to to of the zebra. */
static bool add_crossing(_PC_WALKER *b, const _PC_ARM *a, int first, int last,
                         float from, float to)
{
    PC_WALK_MAP *map = b->map;
    const int steps = (int)ceilf(fabsf(to - from) / PC_WALK_STEP);
    PC_VEC2 points[MAX_POINTS], start, end;
    PC_CROSSING *c;
    int i, walk, count = 0;

    if (map->crossing_count == PC_MAX_CROSSINGS) {
        return _pc_fill_walk_map(b, "too many crossings");
    }
    if (steps + 5 > MAX_POINTS) {
        return _pc_fill_walk_map(b, "a crossing too long");
    }
    memcpy(points[count++], map->corners[first].at, sizeof(*points));
    _pc_get_road_place(a->path, a->at, from, start);
    _pc_get_road_place(a->path, a->at, to, end);
    /* Only a curb has posts beside it, not the median's middle. */
    if (fabsf(from) > 0.0f &&
        _pc_find_crossing_elbow(b, a, from, points[0], start, points[count])) {
        count++;
    }
    for (i = 0; i <= steps; i++) {
        _pc_get_road_place(a->path, a->at,
                           from + (to - from) * (float)i / (float)steps,
                           points[count]);
        count += is_apart(points[count], points[count - 1]);
    }
    if (fabsf(to) > 0.0f &&
        _pc_find_crossing_elbow(b, a, to, map->corners[last].at, end, points[count])) {
        count++;
    }
    memcpy(points[count], map->corners[last].at, sizeof(*points));
    count += is_apart(points[count], points[count - 1]);
    walk = _pc_add_walk(b, points, count, first, last);
    if (walk < 0) {
        return false;
    }
    map->walks[walk].crossing = (int16_t)map->crossing_count;
    c = &map->crossings[map->crossing_count++];
    *c = (PC_CROSSING){0};
    c->walk = (uint16_t)walk;
    c->junction = (int16_t)a->junction;
    c->controller = -1;
    c->phase = -1;
    if (b->traffic == NULL) {
        return true;
    }
    c->controller = (int16_t)b->traffic->junctions[a->junction].controller;
    c->phase = (int8_t)(c->controller >= 0 ? find_phase(b->traffic, a) : -1);
    c->turns = _pc_find_crossing_turns(b->traffic, a->junction, start, end);
    _pc_find_crossing_lanes(b->traffic, a, fminf(from, to) - 1.0f, fmaxf(from, to) + 1.0f,
               c);
    return true;
}

static bool add_arm(_PC_WALKER *b, const _PC_QUARTERS *q, int junction, int k,
                    int d)
{
    const float turn = q->u[0][0] * q->u[1][1] - q->u[0][1] * q->u[1][0];
    const float middle = (_PC_ZEBRA_FROM + _PC_ZEBRA_TO) / 2.0f;
    _PC_ARM a = {&b->network->paths[q->road[k]], q->road[k], junction, 0.0f,
             {q->center[0], q->center[1]},
             {(float)d * q->u[k][0], (float)d * q->u[k][1]},
             {-q->u[k][1], q->u[k][0]}};
    int corner[2], i;
    float half[2], median[2];
    PC_VEC2 point;

    a.at = q->at[k] + (float)d * (q->half[1 - k] + middle) / q->sine;
    if (!has_zebra(b, &a)) { /* not even at a light: they would seem lost */
        return true;
    }
    for (i = 0; i < 2; i++) { /* the left corner, then the right one */
        const int side = i == 0 ? -1 : 1;
        const int across = (turn > 0.0f ? side : -side) * (k == 0 ? 1 : -1);
        const int d0 = k == 0 ? d : across, d1 = k == 0 ? across : d;

        corner[i] = q->corner[d0 > 0][d1 > 0];
        half[i] = (float)side * q->half[k];
        if (corner[i] == (int)PC_NO_CORNER) {
            return true;
        }
    }
    if (a.path->type != PC_ROAD_BOULEVARD) {
        return add_crossing(b, &a, corner[0], corner[1], half[0], half[1]);
    }
    _pc_get_road_place(a.path, a.at, 0.0f, point);
    median[0] = median[1] = 0.0f;
    i = _pc_add_corner(b, point);

    return i != (int)PC_NO_CORNER &&
           add_crossing(b, &a, corner[0], i, half[0], median[0]) &&
           add_crossing(b, &a, i, corner[1], median[1], half[1]);
}

bool _pc_add_crossings(_PC_WALKER *b, const _PC_QUARTERS *q, int junction)
{
    int k, d;

    for (k = 0; k < 2; k++) {
        for (d = -1; d <= 1; d += 2) {
            if (_pc_has_arm(b, q, k, d) && !add_arm(b, q, junction, k, d)) {
                return false;
            }
        }
    }
    return true;
}
