/* Where a road's lanes are, for the paint and for the traffic. */
#include <math.h>

#include "level_internal.h"

#define TANGENT_STEP 4.0f /* pixels each way that tell a road's direction */

static float get_margin(int parking, int side)
{
    return parking & side ? PC_PARKING_DEPTH : PC_EDGE_MARGIN;
}

_PC_LANES _pc_get_side_lanes(PC_ROAD_TYPE type, int lanes, int parking,
                             int side, float half)
{
    const _PC_LANES strip = {
        type == PC_ROAD_BOULEVARD ? PC_MEDIAN_HALF : 0.0f,
        half - get_margin(parking, side), lanes / 2};

    return strip;
}

_PC_LANES _pc_get_oneway_lanes(int lanes, int parking, float half)
{
    const _PC_LANES strip = {-(half - get_margin(parking, PC_PARKING_LEFT)),
                             half - get_margin(parking, PC_PARKING_RIGHT),
                             lanes};

    return strip;
}

int _pc_count_lanes(const PC_ROAD_PATH *path, bool back)
{
    if (path->oneway) {
        return back ? 0 : path->lanes;
    }
    return path->lanes / 2;
}

float _pc_get_lane_offset(const PC_ROAD_PATH *path, bool back, int lane)
{
    const float half = path->width / 2.0f;
    const _PC_LANES s =
        path->oneway
            ? _pc_get_oneway_lanes(path->lanes, path->parking, half)
            : _pc_get_side_lanes(path->type, path->lanes, path->parking,
                                 back ? PC_PARKING_LEFT : PC_PARKING_RIGHT,
                                 half);
    const float width = (s.to - s.from) / (float)s.count;
    const float offset = s.to - width * ((float)lane + 0.5f);

    return back ? -offset : offset;
}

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

void _pc_get_road_place(const PC_ROAD_PATH *path, float at, float right,
                        PC_VEC2 point)
{
    PC_VEC2 before, after, middle;
    float length;

    get_road_point(path, at - TANGENT_STEP, before);
    get_road_point(path, at + TANGENT_STEP, after);
    get_road_point(path, at, middle);
    length = hypotf(after[0] - before[0], after[1] - before[1]);
    point[0] = middle[0] - right * (after[1] - before[1]) / length;
    point[1] = middle[1] + right * (after[0] - before[0]) / length;
}
