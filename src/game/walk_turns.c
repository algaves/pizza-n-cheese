/* What drives over a crossing: the turns of its junction, and its lanes. */
#include <math.h>

#include "people_internal.h"

#define CAR_HALF 10.0f /* half the widest vehicle */

static float get_segment(const PC_VEC2 p, const PC_VEC2 a, const PC_VEC2 b)
{
    const float dx = b[0] - a[0], dy = b[1] - a[1];
    const float t = fminf(fmaxf(((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) /
                                    fmaxf(dx * dx + dy * dy, 1e-6f),
                                0.0f),
                          1.0f);

    return hypotf(p[0] - a[0] - t * dx, p[1] - a[1] - t * dy);
}

/* Which side of a to b the point is. */
static float get_side(const PC_VEC2 p, const PC_VEC2 a, const PC_VEC2 b)
{
    return (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]);
}

/* True if segments ab and cd cross or come within room. */
static bool is_near(const PC_VEC2 a, const PC_VEC2 b, const PC_VEC2 c,
                    const PC_VEC2 d, float room)
{
    return (get_side(a, c, d) * get_side(b, c, d) < 0.0f &&
            get_side(c, a, b) * get_side(d, a, b) < 0.0f) ||
           get_segment(a, c, d) < room || get_segment(b, c, d) < room ||
           get_segment(c, a, b) < room || get_segment(d, a, b) < room;
}

uint64_t _pc_find_crossing_turns(const PC_TRAFFIC_MAP *map, int junction,
                           const PC_VEC2 from, const PC_VEC2 to)
{
    uint64_t turns = 0;
    int i, k;

    for (i = map->lane_count; i < map->track_count; i++) {
        const PC_TRACK *t = &map->tracks[i];

        for (k = 0; t->junction == junction && k < t->count - 1; k++) {
            const PC_TRACK_POINT *p = &map->points[t->first + k];
            const PC_VEC2 c = {p[0].x, p[0].y}, d = {p[1].x, p[1].y};

            if (is_near(from, to, c, d, CAR_HALF)) {
                turns |= (uint64_t)1 << t->turn;
                break;
            }
        }
    }
    return turns;
}

/*
 * The lanes of this arm that end at the junction, [0], or start at it, [1],
 * between the offsets low and high from the road's middle.
 */
void _pc_find_crossing_lanes(const PC_TRAFFIC_MAP *map, const _PC_ARM *a,
                             float low, float high, PC_CROSSING *c)
{
    int i, end;

    for (i = 0; i < map->lane_count; i++) {
        const PC_TRACK *lane = &map->tracks[i];

        for (end = 0; end < 2; end++) {
            PC_VEC2 point, way;
            float dx, dy, aside;

            if (lane->road != a->road ||
                (end == 0 ? lane->junction : lane->from) != a->junction) {
                continue;
            }
            pc_get_track_point(map, i, end == 0 ? lane->length : 0.0f, point,
                               way);
            dx = point[0] - a->center[0];
            dy = point[1] - a->center[1];
            aside = dx * a->right[0] + dy * a->right[1];
            if (dx * a->u[0] + dy * a->u[1] > 0.0f && aside > low &&
                aside < high) {
                if (c->lane_count[end]++ == 0) {
                    c->lanes[end] = (uint16_t)i;
                }
            }
        }
    }
}
