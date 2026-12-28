/* Which junctions have lights, where the posts stand and what they show. */
#include <math.h>

#include "level_internal.h"
#include "traffic_internal.h"

/* Steps of 1/120 s. */
#define GREEN 480   /* longer fills the short lanes past a junction */
#define AMBER 360   /* enough to stop, or to pass, from any road's speed */
#define ALL_RED 120
#define HALF (GREEN + AMBER + ALL_RED)
#define LEAD 120 /* that the first way of a split road is ahead; a longer one
                    makes the others stand longer than it saves */
#define STAGGER 700 /* between controllers, so that they do not change at once */

/* Pixels between junctions that change together: on a lane for one vehicle or
   two, lights out of step waste the greens on a full exit. */
#define NEAR 90.0f
#define CURB 5.0f  /* pixels from the road's edge to the foot */
/* And from the crossing road's: the head clears who waits at the line. */
#define SET_BACK 16.0f

PC_LAMP pc_get_lamp(int controller, int phase, uint32_t step)
{
    const uint32_t cycle = 2 * HALF + (phase >= PC_PHASE_SIDE ? LEAD : 0);
    const uint32_t green = GREEN + (phase == PC_PHASE_BOTH ? LEAD : 0);
    const uint32_t begin =
        phase == PC_PHASE_ALONG || phase == PC_PHASE_SIDE ? 0
        : phase == PC_PHASE_SECOND                        ? HALF + LEAD
                                                          : HALF;
    const uint32_t at =
        (step + (uint32_t)(controller * STAGGER) + cycle - begin) % cycle;

    return at < green           ? PC_LAMP_GREEN
           : at < green + AMBER ? PC_LAMP_AMBER
                                : PC_LAMP_RED;
}

/* Joins to one group the junctions with a lane shorter than NEAR between. */
static void join_junctions(const PC_TRAFFIC_MAP *map, int *group)
{
    int i, k;

    for (i = 0; i < map->junction_count; i++) {
        group[i] = i;
    }
    for (i = 0; i < map->lane_count; i++) {
        const PC_TRACK *lane = &map->tracks[i];
        const int from = group[lane->from], to = group[lane->junction];

        if (lane->length < NEAR && from != to) {
            for (k = 0; k < map->junction_count; k++) {
                group[k] = group[k] == from ? to : group[k];
            }
        }
    }
}

static void set_controllers(PC_TRAFFIC_MAP *map,
                            const PC_ROAD_NETWORK *network)
{
    int group[PC_MAX_JUNCTIONS], controller[PC_MAX_JUNCTIONS];
    int i;

    join_junctions(map, group);
    for (i = 0; i < map->junction_count; i++) {
        controller[i] = -1;
    }
    /* Every road of a junction has a lane that leaves it or ends at it. */
    for (i = 0; i < 2 * map->lane_count; i++) {
        const PC_TRACK *lane = &map->tracks[i / 2];
        const int which = group[i % 2 == 0 ? lane->junction : lane->from];

        if (network->paths[lane->road].type != PC_ROAD_STREET &&
            controller[which] < 0) {
            controller[which] = map->controller_count++;
        }
    }
    for (i = 0; i < map->junction_count; i++) {
        map->junctions[i].controller = controller[group[i]];
    }
}

/* Beside the stop line of the lane, which is its road's rightmost. */
static bool add_post(PC_TRAFFIC_MAP *map, const PC_ROAD_PATH *path,
                     const PC_TRACK *lane, const PC_VEC2 end,
                     const PC_VEC2 way)
{
    PC_LIGHT *light = &map->lights[map->light_count];
    const float offset = _pc_get_lane_offset(path, lane->back, 0);
    const float aside =
        path->width / 2.0f - (lane->back ? -offset : offset) + CURB;
    const float ahead = PC_STOP_CLEAR - SET_BACK;

    if (map->light_count == PC_MAX_LIGHTS) {
        map->full = "too many traffic lights";
        return false;
    }
    light->foot[0] = end[0] - way[1] * aside + way[0] * ahead;
    light->foot[1] = end[1] + way[0] * aside + way[1] * ahead;
    light->angle = atan2f(way[1], way[0]) * _PC_DEGREES;
    light->controller = (int16_t)map->junctions[lane->junction].controller;
    light->phase = lane->phase;
    map->light_count++;

    return true;
}

bool _pc_add_lights(PC_TRAFFIC_MAP *map, const PC_ROAD_NETWORK *network)
{
    int i;

    set_controllers(map, network);
    for (i = 0; i < map->lane_count; i++) {
        PC_TRACK *lane = &map->tracks[i];
        PC_VEC2 end, way;

        if (map->junctions[lane->junction].controller < 0) {
            continue;
        }
        pc_get_track_point(map, i, lane->length, end, way);
        /* Those that cross go the other way about: one at a time. */
        lane->phase = fabsf(way[0]) < fabsf(way[1]);
        if (lane->lane == 0 &&
            !add_post(map, &network->paths[lane->road], lane, end, way)) {
            return false;
        }
    }
    return true;
}
