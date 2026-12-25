/* The lanes: each road's, cut before every road that crosses it. */
#include <math.h>
#include <stdlib.h>

#include "level_internal.h"
#include "traffic_internal.h"

#define LINE_STEP 4.0f /* pixels between the points taken from a road */

typedef struct CUT {
    int junction;
    float at, half; /* along the road, and how far the cut reaches */
} CUT;

/* Extends open roads straight past their ends. */
static void get_road_point(const PC_ROAD_PATH *path, float at, PC_VEC2 point)
{
    const float length = path->samples[path->count - 1].distance;
    int low = 0, high = path->count - 2;
    const PC_ROAD_SAMPLE *s;
    float t;

    if (path->closed) {
        at = fmodf(at + length, length);
    }
    while (low < high) { /* the last segment that starts at or before it */
        const int middle = (low + high + 1) / 2;

        if (path->samples[middle].distance <= at) {
            low = middle;
        } else {
            high = middle - 1;
        }
    }
    s = &path->samples[low];
    t = (at - s->distance) / (s[1].distance - s->distance);
    point[0] = s->x + (s[1].x - s->x) * t;
    point[1] = s->y + (s[1].y - s->y) * t;
}

/* The line of a lane, in its own direction, between two cuts of the road. */
static void trace_lane(_PC_LINE *line, const PC_ROAD_PATH *path, float from,
                       float to, float offset, bool back)
{
    const int steps = (int)ceilf((to - from) / LINE_STEP);
    int i;

    line->count = 0;
    for (i = 0; i <= steps; i++) {
        const float t = (float)(back ? steps - i : i) / (float)steps;
        const float at = from + (to - from) * t;
        PC_VEC2 before, after, middle;
        float length;

        get_road_point(path, at - LINE_STEP, before);
        get_road_point(path, at + LINE_STEP, after);
        get_road_point(path, at, middle);
        length = hypotf(after[0] - before[0], after[1] - before[1]);
        _pc_add_line_point(
            line, middle[0] - offset * (after[1] - before[1]) / length,
            middle[1] + offset * (after[0] - before[0]) / length);
    }
}

static int compare_cuts(const void *a, const void *b)
{
    const float d = ((const CUT *)a)->at - ((const CUT *)b)->at;

    return (d > 0.0f) - (d < 0.0f);
}

static int find_cuts(CUT *cuts, int road, const PC_ROAD_NETWORK *network,
                     const _PC_CROSSING *crossings, int count)
{
    int i, k, found = 0;

    for (i = 0; i < count; i++) {
        for (k = 0; k < 2; k++) {
            if (crossings[i].road[k] == road) {
                const int other = crossings[i].road[1 - k];

                cuts[found].junction = i;
                cuts[found].at = crossings[i].at[k];
                cuts[found++].half =
                    network->paths[other].width / 2.0f + PC_STOP_CLEAR;
            }
        }
    }
    qsort(cuts, (size_t)found, sizeof(*cuts), compare_cuts);

    return found;
}

static bool add_link(PC_TRAFFIC_MAP *map, const PC_ROAD_PATH *path, int road,
                     const CUT *a, const CUT *b, float to)
{
    /* pixels/s: 36, 48 and 54 km/h */
    static const float limits[] = {90.0f, 120.0f, 135.0f};
    const float from = a->at + a->half;
    _PC_LINE line;
    int way, lane;

    to -= b->half;
    for (way = 0; way < 2; way++) {
        const int lanes = _pc_count_lanes(path, way == 1);

        for (lane = 0; lane < lanes; lane++) {
            PC_TRACK *track;

            if (to - from < PC_LEAST_LANE) {
                return false;
            }
            trace_lane(&line, path, from, to,
                       _pc_get_lane_offset(path, way == 1, lane), way == 1);
            track = _pc_add_track(map, &line, limits[path->type]);
            if (track == NULL) {
                return false;
            }
            track->turn = -1;
            track->from = (int16_t)(way == 0 ? a->junction : b->junction);
            track->junction = (int16_t)(way == 0 ? b->junction : a->junction);
            track->road = (uint8_t)road;
            track->lane = (uint8_t)lane;
            track->back = way == 1;
            track->phase = -1;
        }
    }
    return true;
}

static bool add_lanes(PC_TRAFFIC_MAP *map, const PC_ROAD_NETWORK *network,
                      const _PC_CROSSING *crossings)
{
    int road, i;

    for (road = 0; road < network->count; road++) {
        const PC_ROAD_PATH *path = &network->paths[road];
        const float length = path->samples[path->count - 1].distance;
        CUT cuts[2 * PC_MAX_JUNCTIONS];
        const int count =
            find_cuts(cuts, road, network, crossings, map->junction_count);

        for (i = 0; i + 1 < count; i++) {
            if (!add_link(map, path, road, &cuts[i], &cuts[i + 1],
                          cuts[i + 1].at)) {
                return false;
            }
        }
        if (path->closed && count > 0 &&
            !add_link(map, path, road, &cuts[count - 1], &cuts[0],
                      cuts[0].at + length)) {
            return false;
        }
    }
    map->lane_count = map->track_count;

    return map->lane_count > 0;
}

bool pc_build_traffic_map(PC_TRAFFIC_MAP *map, const PC_ROAD_NETWORK *network)
{
    _PC_CROSSING crossings[PC_MAX_JUNCTIONS];
    const int count = _pc_find_crossings(network, crossings, PC_MAX_JUNCTIONS);
    int i;

    map->track_count = map->lane_count = map->point_count = 0;
    map->junction_count = count > 0 ? count : 0;
    map->controller_count = map->light_count = 0;
    map->full = count < 0 ? "too many junctions" : NULL;
    for (i = 0; i < map->junction_count; i++) {
        map->junctions[i].center[0] = crossings[i].center[0];
        map->junctions[i].center[1] = crossings[i].center[1];
        map->junctions[i].turns = 0;
        map->junctions[i].controller = -1;
    }
    if (count > 0 && add_lanes(map, network, crossings) &&
        _pc_add_turns(map, network) && _pc_add_lights(map, network)) {
        _pc_find_conflicts(map);
        return true;
    }
    map->track_count = map->lane_count = 0;
    map->point_count = map->junction_count = 0;
    map->controller_count = map->light_count = 0;

    return false;
}
