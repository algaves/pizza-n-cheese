/* Where a road's lanes are, for the paint and for the traffic. */
#include "level_internal.h"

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
