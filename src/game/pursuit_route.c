/* The police's way to the player along the lanes. */
#include <math.h>

#include "people_internal.h"

#define BESIDE 45.0f     /* pixels more than the nearest lane: as good */
#define MOVING 40.0f     /* pixels/s: then the lanes that go his way are better, */
#define AGAINST 400.0f   /* by so many pixels */
#define NOWHERE 1e6f

/*
 * 0 for the lanes beside him, more for one that goes against him, NOWHERE for
 * the others. Returns his distance to the nearest track.
 */
static float find_goals(const PC_WORLD *w, float *cost)
{
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    float nearest = NOWHERE, nearest_lane = NOWHERE;
    float away[PC_MAX_TRACKS];
    PC_VEC2 at, going;
    int i, k;

    _pc_get_player_motion(&w->players[0], at, going);
    for (i = 0; i < map->track_count; i++) {
        const PC_TRACK *t = &map->tracks[i];

        away[i] = NOWHERE;
        cost[i] = 0.0f;
        for (k = 0; k + 1 < t->count; k++) {
            const PC_TRACK_POINT *p = &map->points[t->first + k];
            const float far = hypotf(p->x - at[0], p->y - at[1]);

            if (far < away[i]) {
                const float along = (p[1].x - p->x) * going[0] +
                                    (p[1].y - p->y) * going[1];

                away[i] = far;
                cost[i] = along < -MOVING * t->step ? AGAINST : 0.0f;
            }
        }
        nearest = fminf(nearest, away[i]);
        if (i < map->lane_count) { /* they come first */
            nearest_lane = nearest;
        }
    }
    for (i = 0; i < map->lane_count; i++) {
        if (away[i] > nearest_lane + BESIDE) {
            cost[i] = NOWHERE;
        }
    }
    return nearest;
}

void _pc_find_pursuit_costs(PC_WORLD *w, float *cost)
{
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    bool changed = true;
    int i;

    w->players[0].wanted.off_lane = find_goals(w, cost);

    while (changed) {
        changed = false;
        for (i = map->track_count - 1; i >= map->lane_count; i--) {
            const PC_TRACK *t = &map->tracks[i];
            const float c =
                cost[t->next] + t->length + map->tracks[t->next].length;

            if (c < cost[t->from] - 0.1f) {
                cost[t->from] = c;
                changed = true;
            }
        }
    }
}

static bool is_held(const PC_TRAFFIC_CAR *car, int turn)
{
    int i;

    for (i = 0; i < car->held_count && car->held[i] != turn; i++) {
    }
    return i < car->held_count;
}

static void plan(const PC_TRAFFIC_MAP *map, PC_TRAFFIC_CAR *car,
                 const float *cost)
{
    int i, k;

    for (i = 1; i < PC_MAX_ROUTE; i++) {
        const PC_TRACK *before = &map->tracks[car->route[i - 1]];
        float least = INFINITY;

        if (before->turn >= 0) { /* a turn has one exit */
            car->route[i] = before->next;
            continue;
        }
        if (is_held(car, car->route[i])) { /* its way over is given */
            continue;
        }
        for (k = before->next; k < before->next + before->next_count; k++) {
            const PC_TRACK *turn = &map->tracks[k];
            const float c = cost[turn->next] + turn->length +
                            map->tracks[turn->next].length;

            if (c < least) {
                least = c;
                car->route[i] = (uint16_t)k;
            }
        }
    }
}

void _pc_plan_pursuit(PC_WORLD *w, int index)
{
    float cost[PC_MAX_TRACKS];

    _pc_find_pursuit_costs(w, cost);
    plan(&w->traffic.map, &w->traffic.cars[index], cost);
}
