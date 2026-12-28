/* Junctions where each way of a road has its own green, as the level says. */
#include <math.h>

#include "traffic_internal.h"

#define REACH 40.0f /* pixels from the point to the middle of its junction */

static int find_junction(const PC_TRAFFIC_MAP *map, const PC_VEC2 at)
{
    int i;

    for (i = 0; i < map->junction_count; i++) {
        const PC_JUNCTION *j = &map->junctions[i];

        if (j->controller >= 0 &&
            hypotf(j->center[0] - at[0], j->center[1] - at[1]) < REACH) {
            return i;
        }
    }
    return -1;
}

static bool is_left(const PC_TRAFFIC_MAP *map, int turn)
{
    PC_VEC2 at, from, to;

    pc_get_track_point(map, turn, 0.0f, at, from);
    pc_get_track_point(map, turn, map->tracks[turn].length, at, to);

    return from[0] * to[1] - from[1] * to[0] < -0.5f; /* 30 degrees */
}

/* True if a vehicle on the turn waits for one that has the same green. */
static bool waits_for_same_green(const PC_TRAFFIC_MAP *map, int turn)
{
    const PC_TRACK *t = &map->tracks[turn];
    int i;

    for (i = map->lane_count; i < map->track_count; i++) {
        const PC_TRACK *other = &map->tracks[i];

        if (other->junction == t->junction && t->conflicts >> other->turn & 1 &&
            map->tracks[other->from].phase == map->tracks[t->from].phase) {
            return true;
        }
    }
    return false;
}

/* The lane whose left turn crosses who comes against it, or -1. */
static int find_left_lane(const PC_TRAFFIC_MAP *map, int junction)
{
    int i;

    for (i = map->lane_count; i < map->track_count; i++) {
        if (map->tracks[i].junction == junction && is_left(map, i) &&
            waits_for_same_green(map, i)) {
            return map->tracks[i].from;
        }
    }
    return -1;
}

static void set_phases(PC_TRAFFIC_MAP *map, int junction, int left)
{
    const int controller = map->junctions[junction].controller;
    const int phase = map->tracks[left].phase;
    const bool back = map->tracks[left].back;
    int i, light = 0;

    for (i = 0; i < map->lane_count; i++) {
        PC_TRACK *lane = &map->tracks[i];

        if (lane->phase < 0) {
            continue;
        }
        if (map->junctions[lane->junction].controller == controller) {
            lane->phase = lane->phase != phase        ? PC_PHASE_SIDE
                          : lane->junction != junction ? PC_PHASE_BOTH
                          : lane->back == back         ? PC_PHASE_SECOND
                                                       : PC_PHASE_FIRST;
        }
        if (lane->lane == 0) { /* as _pc_add_lights puts them, in order */
            map->lights[light++].phase = lane->phase;
        }
    }
}

bool _pc_split_phases(PC_TRAFFIC_MAP *map, const PC_VEC2 at)
{
    const int junction = find_junction(map, at);
    const int left = junction < 0 ? -1 : find_left_lane(map, junction);

    /* Not twice: one controller has one cycle. */
    if (left < 0 || map->tracks[left].phase >= PC_PHASE_SIDE) {
        return false;
    }
    set_phases(map, junction, left);

    return true;
}
