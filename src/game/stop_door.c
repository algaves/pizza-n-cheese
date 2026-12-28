/* What a stop is beyond the lane before it: its door, and a boulevard's. */
#include <math.h>

#include "walker_internal.h"
#include "world_internal.h"

/*
 * From the wall to who stands at the door: out from under the awning and the
 * roof, but on the pavement, short of the kerb.
 */
#define OUTSIDE 28.0f
#define LEAST_OUTSIDE 7.0f
#define KERB_ROOM 4.0f
#define SIDE 24.0f    /* the far lane passes this near the door's line, */
#define ACROSS 130.0f /* and so many px past the near one, at most */
#define STEP 8.0f     /* px between the points of a lane that are tried */

void _pc_set_door(PC_STOP *stop, const PC_LEVEL *level,
                  const PC_ROAD_NETWORK *network)
{
    PC_SERVICE *s = &stop->area;
    float out;

    for (out = LEAST_OUTSIDE; out < OUTSIDE + KERB_ROOM; out += 1.0f) {
        PC_SPOT spot;
        PC_VEC2 at;

        pc_get_service_place(s, s->from + out, 0.0f, at);
        pc_get_level_spot(&spot, level, network, at[0], at[1]);
        if (spot.terrain == PC_TERRAIN_ASPHALT && !spot.paved &&
            !spot.sidewalk) {
            break; /* the road */
        }
    }
    pc_get_service_place(
        s, s->from + fmaxf(fminf(OUTSIDE, out - KERB_ROOM), LEAST_OUTSIDE),
        0.0f, stop->door);
}

/* Aside along the wall, if the door's middle is taken. */
static void clear_door(const PC_WORLD *w, PC_STOP *stop)
{
    static const float aside[] = {0.0f, 8.0f, -8.0f, 16.0f, -16.0f};
    static const _PC_MOVERS none;
    PC_SERVICE *s = &stop->area;
    PC_VEC2 at;
    float out;
    int i;

    pc_get_service_offset(s, stop->door, at);
    for (out = at[0] - s->from; out >= LEAST_OUTSIDE; out -= 3.0f) {
        for (i = 0; i < (int)(sizeof(aside) / sizeof(aside[0])); i++) {
            PC_VEC2 door;

            pc_get_service_place(s, s->from + out, aside[i], door);
            if (_pc_can_walk(w, &w->players[0], &none, door, door)) {
                stop->door[0] = door[0];
                stop->door[1] = door[1];
                return;
            }
        }
    }
}

void _pc_clear_doors(PC_WORLD *w)
{
    int i;

    for (i = 0; i < w->stops.address_count; i++) {
        clear_door(w, &w->stops.addresses[i]);
    }
    for (i = 0; i < w->stops.base_count; i++) {
        clear_door(w, &w->stops.bases[i]);
    }
}

/*
 * A boulevard's median is crossed, so that a van on the far lanes serves too:
 * no door needs a U-turn there.
 */
void _pc_reach_across(PC_STOP *out, const PC_TRAFFIC_MAP *map,
                      const PC_ROAD_NETWORK *network)
{
    PC_SERVICE *s = &out->area;
    const float near = s->to;
    int lane, road = -1;

    for (lane = 0; lane < map->lane_count && road < 0; lane++) {
        float along;

        for (along = 0.0f; along < map->tracks[lane].length; along += STEP) {
            PC_VEC2 point, way;

            pc_get_track_point(map, lane, along, point, way);
            if (point[0] == out->at[0] && point[1] == out->at[1]) {
                road = map->tracks[lane].road;
                break;
            }
        }
    }
    if (road < 0 || network->paths[road].type != PC_ROAD_BOULEVARD) {
        return;
    }
    for (lane = 0; lane < map->lane_count; lane++) {
        float along;

        for (along = 0.0f; map->tracks[lane].road == road &&
                           along < map->tracks[lane].length;
             along += STEP) {
            PC_VEC2 point, way, at;

            pc_get_track_point(map, lane, along, point, way);
            pc_get_service_offset(s, point, at);
            if (at[0] > near && at[0] < near + ACROSS && fabsf(at[1]) < SIDE) {
                s->to = fmaxf(s->to, at[0] + STEP);
            }
        }
    }
}
