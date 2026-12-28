/*
 * A road's lines, parking bays and arrows. Positions are across the road from
 * its centerline (to the right going forward) and along it, in pixels.
 */
#include <math.h>

#include "bake_internal.h"
#include "level_internal.h"

#define DASH_PERIOD 40.0f
#define DASH_LENGTH 22.0f
#define BAY_LENGTH 54.0f /* a parking bay along the road */
#define ARROW_PERIOD 180.0f
#define LINE 1.4f /* half a painted line */

static const float yellow[3] = {232.0f, 184.0f, 74.0f};

static void paint_line(float color[3], const float paint[3], float amount,
                       float across, float at)
{
    _pc_mix_color(color, paint,
                  amount * _pc_cover(across, at - LINE, at + LINE));
}

/* A dash with round ends, around `at` across the road. */
static void paint_dash(float color[3], const PC_ROAD_HIT *road, float paint,
                       float across, float at)
{
    const float half = DASH_LENGTH / 2.0f;

    if (fabsf(across - at) < LINE + 1.0f) {
        const float d = _pc_get_box(fmodf(road->along, DASH_PERIOD) - half,
                                    across - at, half, LINE, LINE);

        _pc_mix_color(color, _pc_paint_white, paint * _pc_fill(d));
    }
}

static int get_side(const PC_ROAD_HIT *road)
{
    return road->right ? PC_PARKING_RIGHT : PC_PARKING_LEFT;
}

/* Bays stop short of junctions and ends. */
static bool has_bays(const PC_ROAD_HIT *road)
{
    return road->parking & get_side(road) && road->end > _PC_CLEAR &&
           road->other > _PC_CLEAR;
}

/*
 * The hit's edge is that of all the roads together, as it is the nearest
 * road's: so the line turns the corner where two meet, along the curb. A road
 * with a zebra has none beside it, nor its part of the corner.
 */
void _pc_paint_edge(float color[3], const PC_ROAD_HIT *road, float paint)
{
    const bool right_of_oneway = road->oneway && road->right;

    if (!has_bays(road) && !_pc_is_crossing(road)) {
        _pc_mix_color(color, right_of_oneway ? _pc_paint_white : yellow,
                      paint * _pc_cover(road->edge, -PC_EDGE_MARGIN, -4.4f));
    }
}

static void paint_bays(float color[3], const PC_ROAD_HIT *road, float paint)
{
    const float d = road->offset;
    const float inner = road->half - PC_PARKING_DEPTH;

    if (has_bays(road)) {
        paint_line(color, _pc_paint_white, paint, d, inner);
        _pc_mix_color(
            color, _pc_paint_white,
            paint * _pc_cover(d, inner, road->half - 3.0f) *
                _pc_cover(fmodf(road->along, BAY_LENGTH), 0.0f, 2.0f * LINE));
    }
}

/* Lanes on each side of the centerline, or of the median. */
static void paint_two_way(float color[3], const PC_ROAD_HIT *road, float paint,
                          int side)
{
    const float d = road->offset;
    const _PC_LANES strip = _pc_get_side_lanes(
        road->type, road->lanes, road->parking, side, road->half);
    const float width = (strip.to - strip.from) / (float)strip.count;
    const int lane = (int)floorf((d - strip.from) / width);
    int i;

    if (lane >= 0 && lane < strip.count) {
        _pc_paint_covers(color, road, lane,
                         d - strip.from - width * ((float)lane + 0.5f));
    }
    for (i = 1; i < strip.count; i++) {
        paint_dash(color, road, paint, d, strip.from + width * (float)i);
    }
    if (road->type == PC_ROAD_BOULEVARD) {
        paint_line(color, yellow, paint, d, PC_MEDIAN_HALF + 5.3f);
    } else if (strip.count > 1) {
        _pc_mix_color(color, yellow, paint * _pc_cover(d, 1.2f, 3.6f));
    } else {
        paint_dash(color, road, paint, d, 0.0f);
    }
}

/* Lanes across the whole road, all going the same way. */
static void paint_one_way(float color[3], const PC_ROAD_HIT *road, float paint)
{
    const float u = road->right ? road->offset : -road->offset;
    const _PC_LANES strip =
        _pc_get_oneway_lanes(road->lanes, road->parking, road->half);
    const float from = strip.from;
    const float width = (strip.to - from) / (float)road->lanes;
    const int lane = (int)floorf((u - from) / width);
    const float middle = u - from - width * ((float)lane + 0.5f);
    int i;

    if (lane >= 0 && lane < road->lanes) {
        _pc_paint_covers(color, road, lane, middle);
    }
    for (i = 1; i < road->lanes; i++) {
        paint_dash(color, road, paint, u, from + width * (float)i);
    }
    if (lane >= 0 && lane < road->lanes && road->end > _PC_CLEAR &&
        road->other > _PC_CLEAR) {
        _pc_paint_arrow(color, paint, middle,
                        fmodf(road->along, ARROW_PERIOD) - 80.0f);
    }
}

void _pc_paint_lanes(float color[3], const PC_ROAD_HIT *road, float paint)
{
    const int side = get_side(road);

    _pc_paint_drain(color, road);
    if (_pc_is_crossing(road)) {
        _pc_paint_crossing(color, road, paint);
        return;
    }
    paint_bays(color, road, paint);
    if (road->oneway) {
        paint_one_way(color, road, paint);
    } else {
        paint_two_way(color, road, paint, side);
    }
}
