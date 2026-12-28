/*
 * How far it is to drive from one stop to another: along the lanes, changing
 * between those side by side, and never turning round.
 */
#include <math.h>

#include "world_internal.h"

#define NOWHERE 1e6f
#define AT_ONCE 40.0f /* px back along its own lane: he is there already */
#define DETOUR 1.7f   /* times the straight line, where no lane leads */

/* A place on a lane. */
typedef struct PLACE {
    int lane;
    float along;
} PLACE;

static PLACE find_place(const PC_TRAFFIC_MAP *map, const float *at)
{
    PLACE found = {-1, 0.0f};
    float nearest = NOWHERE;
    int i, k;

    for (i = 0; i < map->lane_count; i++) {
        const PC_TRACK *t = &map->tracks[i];

        for (k = 0; k < t->count; k++) {
            const PC_TRACK_POINT *p = &map->points[t->first + k];
            const float away = hypotf(p->x - at[0], p->y - at[1]);

            if (away < nearest) {
                nearest = away;
                found = (PLACE){i, (float)k * t->step};
            }
        }
    }
    return found;
}

/* The first of the lanes side by side with this one: they are together. */
static int find_first(const PC_TRAFFIC_MAP *map, int lane)
{
    return lane - map->tracks[lane].lane;
}

/*
 * Pixels to the start of each lane, kept in the first of those side by side,
 * from a place: of all but its own, past the end of that one.
 */
static void find_costs(const PC_TRAFFIC_MAP *map, PLACE from, float *cost)
{
    const int start = find_first(map, from.lane);
    bool changed = true;
    int i;

    for (i = 0; i < map->lane_count; i++) {
        cost[i] = NOWHERE;
    }
    while (changed) {
        changed = false;
        for (i = map->lane_count; i < map->track_count; i++) {
            const PC_TRACK *t = &map->tracks[i];
            const int before = find_first(map, t->from);
            const int after = find_first(map, t->next);
            const float c = (before == start ? -from.along : cost[before]) +
                            map->tracks[t->from].length + t->length;

            if (c < cost[after] - 0.1f && c < NOWHERE) {
                cost[after] = c;
                changed = true;
            }
        }
    }
}

float _pc_get_drive(const PC_TRAFFIC_MAP *map, const float *from,
                    const float *to)
{
    const PLACE start = find_place(map, from), goal = find_place(map, to);
    const float straight = hypotf(to[0] - from[0], to[1] - from[1]);
    float cost[PC_MAX_TRACKS];
    int first;

    if (start.lane < 0) {
        return straight * DETOUR;
    }
    first = find_first(map, goal.lane);
    if (first == find_first(map, start.lane) &&
        goal.along > start.along - AT_ONCE) {
        return straight;
    }
    find_costs(map, start, cost);

    return cost[first] < NOWHERE ? cost[first] + goal.along
                                 : straight * DETOUR;
}
