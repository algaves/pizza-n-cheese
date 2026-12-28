/* The police's way to the player along the lanes, and where they come from. */
#include <math.h>
#include <string.h>

#include "people_internal.h"

#define NEAREST 1000.0f  /* pixels from the camera where one starts */
#define FARTHEST 1600.0f
#define ROOM 150.0f      /* and from other traffic, that moves */
#define PLACE_STEP 80.0f /* between the places tried on a lane */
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

    _pc_get_player_motion(w, at, going);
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

/* Pixels from each lane's end to a lane by him; returns as find_goals. */
static float find_costs(const PC_WORLD *w, float *cost)
{
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    const float nearest = find_goals(w, cost);
    bool changed = true;
    int i;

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
    return nearest;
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

    w->events.wanted.off_lane = find_costs(w, cost);
    plan(&w->traffic.map, &w->traffic.cars[index], cost);
}

/* The place out of sight with the shortest way to him, or -1. */
static int find_start(const PC_WORLD *w, const float *cost, float *along)
{
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    float least = NOWHERE, s;
    int i, found = -1;

    for (i = 0; i < map->lane_count; i++) {
        const float length = map->tracks[i].length;

        for (s = _PC_LANE_START; s <= length - _PC_LANE_END; s += PLACE_STEP) {
            PC_VEC2 at, way;
            float away;

            if (cost[i] + length - s >= least) {
                continue;
            }
            pc_get_track_point(map, i, s, at, way);
            away = hypotf(at[0] - w->view.position[0],
                          at[1] - w->view.position[1]);
            if (away > NEAREST && away < FARTHEST &&
                _pc_is_place_open(w, -1, at, way, ROOM) &&
                !_pc_is_lane_awaited(&w->traffic, i)) {
                least = cost[i] + length - s;
                found = i;
                *along = s;
            }
        }
    }
    return found;
}

bool _pc_call_police(PC_WORLD *w)
{
    PC_EMERGENCY *now = &w->events.now;
    const int slot = _pc_find_spare(w);
    float cost[PC_MAX_TRACKS], along = 0.0f;
    PC_TRAFFIC_CAR *car;
    int lane, n = 0;

    if (slot < 0) {
        return false;
    }
    w->events.wanted.off_lane = find_costs(w, cost);
    lane = find_start(w, cost, &along);
    if (lane < 0) {
        return false;
    }
    if (now->kind == PC_EMERGENCY_NONE) {
        memset(now, 0, sizeof(*now));
        now->kind = PC_EMERGENCY_PURSUIT;
        now->began = w->traffic.step;
    }
    while (n < now->car_count && now->borrowed[n]) {
        n++;
    }
    now->car_count = n == now->car_count ? n + 1 : now->car_count;
    car = &w->traffic.cars[slot];
    now->cars[n] = slot;
    now->kinds[n] = (int)car->kind;
    now->paints[n] = car->paint;
    now->at[n] = -1; /* no way of the event's: it is planned as it goes */
    now->borrowed[n] = true;
    car->duty = PC_DUTY_PURSUER;
    _pc_place_traffic(w, slot, PC_FLEET_POLICE, 0, lane, along);
    plan(&w->traffic.map, car, cost);

    return true;
}
