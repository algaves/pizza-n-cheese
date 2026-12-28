/* Where the police that are after the player come from. */
#include <math.h>
#include <string.h>

#include "people_internal.h"

#define NEAREST 1000.0f  /* pixels from the camera where one starts */
#define FARTHEST 1600.0f
#define ROOM 150.0f      /* and from other traffic, that moves */
#define PLACE_STEP 80.0f /* between the places tried on a lane */

/* The place out of sight with the shortest way to him, or -1. */
static int find_start(const PC_WORLD *w, const float *cost, float *along)
{
    const PC_PLAYER *p = &w->players[0];
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    float least = INFINITY, s;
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
            away = hypotf(at[0] - p->view.position[0],
                          at[1] - p->view.position[1]);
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

    while (now->kind == PC_EMERGENCY_PURSUIT && n < now->car_count &&
           now->borrowed[n]) {
        n++;
    }
    if (slot < 0 || n == PC_EVENT_CARS) { /* wrecks about him take them all */
        return false;
    }
    _pc_find_pursuit_costs(w, cost);
    lane = find_start(w, cost, &along);
    if (lane < 0) {
        return false;
    }
    if (now->kind == PC_EMERGENCY_NONE) {
        memset(now, 0, sizeof(*now));
        now->kind = PC_EMERGENCY_PURSUIT;
        now->began = w->traffic.step;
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
    _pc_plan_pursuit(w, slot);

    return true;
}
