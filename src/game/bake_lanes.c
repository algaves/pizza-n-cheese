/*
 * A road's lines, parking bays and arrows. Positions are across the road from
 * its centerline (to the right going forward) and along it, in pixels.
 */
#include <math.h>

#include "bake_internal.h"

#define DASH_PERIOD 40.0f
#define DASH_LENGTH 22.0f
#define BAY_LENGTH 54.0f /* a parking bay along the road */
#define CLEAR 40.0f      /* no bays or arrows this near a junction or end */
#define ARROW_PERIOD 180.0f
#define LINE 1.3f /* half a painted line */

static const float yellow[3] = {232.0f, 178.0f, 36.0f};
static const float white[3] = {226.0f, 222.0f, 210.0f};

static void paint_line(float color[3], const float paint[3], float amount,
                       float across, float at)
{
    _pc_mix_color(color, paint,
                  amount * _pc_cover(across, at - LINE, at + LINE));
}

static int get_side(const PC_ROAD_HIT *road)
{
    return road->right ? PC_PARKING_RIGHT : PC_PARKING_LEFT;
}

/* Bays stop short of junctions and ends. */
static bool has_bays(const PC_ROAD_HIT *road)
{
    return road->parking & get_side(road) && road->end > CLEAR &&
           road->other > CLEAR;
}

/*
 * The hit's edge is that of all the roads together, as it is the nearest
 * road's: so the line turns the corner where two meet, along the curb.
 */
void _pc_paint_edge(float color[3], const PC_ROAD_HIT *road, float paint)
{
    const bool right_of_oneway = road->oneway && road->right;

    if (!has_bays(road)) {
        _pc_mix_color(color, right_of_oneway ? white : yellow,
                      paint * _pc_cover(road->edge, -PC_EDGE_MARGIN, -4.4f));
    }
}

static void paint_bays(float color[3], const PC_ROAD_HIT *road, float paint)
{
    const float d = road->offset;
    const float inner = road->half - PC_PARKING_DEPTH;

    if (has_bays(road)) {
        paint_line(color, white, paint, d, inner);
        _pc_mix_color(
            color, white,
            paint * _pc_cover(d, inner, road->half - 3.0f) *
                _pc_cover(fmodf(road->along, BAY_LENGTH), 0.0f, 2.0f * LINE));
    }
}

/* Lanes on each side of the centerline, or of the median. */
static void paint_two_way(float color[3], const PC_ROAD_HIT *road,
                          float paint, float dash, int side)
{
    const float d = road->offset;
    const bool boulevard = road->type == PC_ROAD_BOULEVARD;
    const float start = boulevard ? PC_MEDIAN_HALF : 0.0f;
    const float depth = _pc_get_bay_depth(road, side);
    const float outer = road->half - (depth > 0.0f ? depth : PC_EDGE_MARGIN);
    const int lanes = road->lanes / 2;
    int i;

    for (i = 1; i < lanes; i++) {
        paint_line(color, white, dash, d,
                   start + (outer - start) * (float)i / (float)lanes);
    }
    if (boulevard) {
        paint_line(color, yellow, paint, d, PC_MEDIAN_HALF + 5.3f);
    } else if (lanes > 1) {
        _pc_mix_color(color, yellow, paint * _pc_cover(d, 1.2f, 3.6f));
    } else {
        _pc_mix_color(color, white, dash * _pc_cover(d, -9.0f, LINE));
    }
}

/* An arrow pointing forward: a shaft, then a head. */
static void paint_arrow(float color[3], float paint, float across,
                        float along)
{
    const float side = fabsf(across);
    const float shaft =
        _pc_cover(side, -9.0f, 1.5f) * _pc_cover(along, 0.0f, 14.0f);
    const float head = _pc_cover(along, 14.0f, 24.0f) *
                       _pc_cover(side, -9.0f, (24.0f - along) * 0.6f);

    _pc_mix_color(color, white, paint * fmaxf(shaft, head));
}

/* Lanes across the whole road, all going the same way. */
static void paint_one_way(float color[3], const PC_ROAD_HIT *road,
                          float paint, float dash)
{
    const float u = road->right ? road->offset : -road->offset;
    const float left = _pc_get_bay_depth(road, PC_PARKING_LEFT);
    const float right = _pc_get_bay_depth(road, PC_PARKING_RIGHT);
    const float from =
        -(road->half - (left > 0.0f ? left : PC_EDGE_MARGIN));
    const float to = road->half - (right > 0.0f ? right : PC_EDGE_MARGIN);
    const float width = (to - from) / (float)road->lanes;
    const int lane = (int)floorf((u - from) / width);
    int i;

    for (i = 1; i < road->lanes; i++) {
        paint_line(color, white, dash, u, from + width * (float)i);
    }
    if (lane >= 0 && lane < road->lanes && road->end > CLEAR &&
        road->other > CLEAR) {
        paint_arrow(color, paint, u - (from + width * ((float)lane + 0.5f)),
                    fmodf(road->along, ARROW_PERIOD) - 80.0f);
    }
}

void _pc_paint_lanes(float color[3], const PC_ROAD_HIT *road, float paint)
{
    const int side = get_side(road);
    const float dash =
        paint *
        _pc_cover(fmodf(road->along, DASH_PERIOD), 0.0f, DASH_LENGTH);

    paint_bays(color, road, paint);
    if (road->oneway) {
        paint_one_way(color, road, paint, dash);
    } else {
        paint_two_way(color, road, paint, dash, side);
    }
}
