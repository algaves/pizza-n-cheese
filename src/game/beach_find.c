/*
 * Which places in the open order: those that one on foot reaches straight from
 * a lane, and back, spread so that they are few enough. The beaches' are here,
 * the parks' in park_find.c.
 */
#include <math.h>

#include "traffic_internal.h"
#include "walker_internal.h"
#include "world_internal.h"

#define BEACH_WALK 400.0f /* px from the lane to the place, at most */
#define APART 130.0f      /* px between two places that are kept */
#define TRIES 4           /* lanes, the nearest first */
#define STEP 8.0f         /* px between the points of a lane that are tried, */
#define PACE 2.0f         /* and along the walk */

/* A straight walk, with nobody and no vehicle about. */
static bool is_walk(const PC_WORLD *w, const PC_VEC2 from, const PC_VEC2 to)
{
    static const _PC_MOVERS none;
    const float dx = to[0] - from[0], dy = to[1] - from[1];
    const int steps = (int)(hypotf(dx, dy) / PACE) + 1;
    PC_VEC2 before = {from[0], from[1]};
    int i;

    for (i = 1; i <= steps; i++) {
        const PC_VEC2 at = {from[0] + dx * (float)i / (float)steps,
                            from[1] + dy * (float)i / (float)steps};

        if (!_pc_can_walk(w, &w->players[0], &none, before, at)) {
            return false;
        }
        before[0] = at[0];
        before[1] = at[1];
    }
    return true;
}

/* The nearest points of the lanes, one of each, in order; how many there are. */
static int find_lanes(const PC_TRAFFIC_MAP *map, const PC_VEC2 spot,
                      PC_VEC2 *points)
{
    float aways[TRIES];
    int lane, count = 0, i;

    for (lane = 0; lane < map->lane_count; lane++) {
        float along, best = BEACH_WALK;
        PC_VEC2 nearest = {0.0f, 0.0f};

        for (along = 0.0f; along < map->tracks[lane].length; along += STEP) {
            PC_VEC2 point, way;
            float away;

            pc_get_track_point(map, lane, along, point, way);
            away = hypotf(point[0] - spot[0], point[1] - spot[1]);
            if (away < best) {
                best = away;
                nearest[0] = point[0];
                nearest[1] = point[1];
            }
        }
        if (best == BEACH_WALK || (count == TRIES && best >= aways[TRIES - 1])) {
            continue;
        }
        i = count < TRIES ? count++ : TRIES - 1;
        for (; i > 0 && aways[i - 1] > best; i--) {
            aways[i] = aways[i - 1];
            points[i][0] = points[i - 1][0];
            points[i][1] = points[i - 1][1];
        }
        aways[i] = best;
        points[i][0] = nearest[0];
        points[i][1] = nearest[1];
    }
    return count;
}

bool _pc_add_open_stop(PC_WORLD *w, const PC_VEC2 spot, bool park)
{
    PC_STOPS *stops = &w->stops;
    PC_VEC2 lanes[TRIES];
    int count, k;

    for (k = 0; k < stops->beach_count; k++) {
        if (hypotf(stops->beaches[k].door[0] - spot[0],
                   stops->beaches[k].door[1] - spot[1]) < APART) {
            return true;
        }
    }
    count = find_lanes(&w->traffic.map, spot, lanes);
    for (k = 0; k < count; k++) {
        if (is_walk(w, lanes[k], spot) && is_walk(w, spot, lanes[k])) {
            break;
        }
    }
    if (k == count) {
        return true;
    }
    if (stops->beach_count == PC_MAX_BEACH_ORDERS) {
        return false;
    }
    stops->beaches[stops->beach_count++] =
        (PC_STOP){.at = {lanes[k][0], lanes[k][1]},
                  .door = {spot[0], spot[1]},
                  .park = park};
    return true;
}

const char *_pc_add_beach_stops(PC_WORLD *w)
{
    const PC_BEACH *beach = &w->people.beach;
    int i;

    w->stops.beach_count = 0;
    /* Who walks there. */
    w->players[0].walker.person.kind = PC_PERSON_COURIER_WOMAN;
    for (i = 0; i < beach->count; i++) {
        if (!_pc_add_open_stop(w, beach->spots[i].at, false)) {
            return "too many places on the beaches";
        }
    }
    return NULL;
}
