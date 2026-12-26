/*
 * A pavement beside a road: a point every PC_WALK_STEP or less, each at the
 * first offset where it is clear and can be walked to from the one before.
 */
#include <math.h>
#include <string.h>

#include "level_internal.h"
#include "people_internal.h"

#define MAX_TRACE 1024 /* points of one walk, with those to go by */
#define SAMPLE 4.0f    /* px between the places checked between two points */

/* False on a bridge, where there is no pavement. */
static bool is_past_bridges(const PC_ROAD_PATH *path, float at)
{
    const float length = path->samples[path->count - 1].distance;
    int i;

    at = path->closed ? fmodf(at + length, length) : at;
    for (i = 0; i < path->bridge_count; i++) {
        if (at >= path->bridges[i].from && at <= path->bridges[i].to) {
            return false;
        }
    }
    return true;
}

/* True if all between the two points is clear. */
static bool is_way_clear(const _PC_WALKER *b, const PC_VEC2 from,
                         const PC_VEC2 to)
{
    const float dx = to[0] - from[0], dy = to[1] - from[1];
    const int steps = (int)ceilf(hypotf(dx, dy) / SAMPLE);
    int i;

    for (i = 1; i < steps; i++) {
        const float t = (float)i / (float)steps;

        if (!_pc_is_walk_clear(b, from[0] + dx * t, from[1] + dy * t)) {
            return false;
        }
    }
    return true;
}

/* A road's side, being traced. */
typedef struct SIDE {
    const _PC_WALKER *b;
    const PC_ROAD_PATH *path;
    int side;
} SIDE;

/* The clear point beside at, at offset number n. */
static bool get_place(const SIDE *s, float at, int n, PC_VEC2 point)
{
    if (!is_past_bridges(s->path, at)) {
        return false;
    }
    _pc_get_road_place(
        s->path, at,
        (float)s->side * (s->path->width / 2.0f + _pc_walk_outs[n]), point);

    return _pc_is_walk_clear(s->b, point[0], point[1]);
}

/*
 * A point to go by between two that no straight line joins: at one of their
 * places along the road or between them, at any offset.
 */
static bool find_way_round(const SIDE *s, const PC_VEC2 from, const PC_VEC2 to,
                           float before, float at, PC_VEC2 by)
{
    const float places[3] = {(before + at) / 2.0f, before, at};
    int i, n;

    for (i = 0; i < 3; i++) {
        for (n = 0; n < _PC_WALK_OUTS; n++) {
            if (get_place(s, places[i], n, by) &&
                is_way_clear(s->b, from, by) && is_way_clear(s->b, by, to)) {
                return true;
            }
        }
    }
    return false;
}

/*
 * Adds the point at `at` after the count already there, and one to go by if it
 * needs it. end is the corner it must be, or NULL. Returns how many it added:
 * 0 if there is no way on.
 */
static int add_point(const SIDE *s, PC_VEC2 *points, int count, float before,
                     float at, const float *end)
{
    PC_VEC2 next, by;
    int n;

    for (n = 0; n < (end != NULL ? 1 : _PC_WALK_OUTS); n++) {
        if (end != NULL) {
            memcpy(next, end, sizeof(next));
        } else if (!get_place(s, at, n, next)) {
            continue;
        }
        if (count == 0 || is_way_clear(s->b, points[count - 1], next)) {
            memcpy(points[count], next, sizeof(next));
            return 1;
        }
        if (find_way_round(s, points[count - 1], next, before, at, by)) {
            memcpy(points[count], by, sizeof(by));
            memcpy(points[count + 1], next, sizeof(next));
            return 2;
        }
    }
    return 0;
}

bool _pc_trace_walk(_PC_WALKER *b, const PC_ROAD_PATH *path, int side,
                    float from, float to, int first, int last)
{
    const int steps = (int)ceilf(fabsf(to - from) / PC_WALK_STEP);
    const float step = (to - from) / (float)(steps > 0 ? steps : 1);
    const SIDE s = {b, path, side};
    PC_VEC2 points[MAX_TRACE];
    int count = 0, start = first, i;

    if (2 * steps + 2 > MAX_TRACE) {
        return _pc_fill_walk_map(b, "a pavement too long");
    }
    for (i = 0; i <= steps; i++) {
        const int corner = i == 0       ? first
                           : i == steps ? last
                                        : (int)PC_NO_CORNER;
        const float at = from + step * (float)i;
        const float *end = corner == (int)PC_NO_CORNER
                               ? NULL
                               : b->map->corners[corner].at;
        const int added = add_point(&s, points, count, at - step, at, end);
        const bool found = added > 0;

        count += added;
        if (!found || i == steps) {
            if (count > 1 &&
                _pc_add_walk(b, points, count, start,
                             found ? last : (int)PC_NO_CORNER) < 0) {
                return false;
            }
            start = PC_NO_CORNER;
            /* One out of reach may still begin what follows. */
            count = found ? 0 : add_point(&s, points, 0, at, at, end);
        }
    }
    return true;
}
