/* The larger paint of a road: arrows, zebra crossings and stop lines. */
#include <math.h>

#include "bake_internal.h"
#include "level_internal.h"

#define STOP_FROM 16.0f /* where the traffic's lanes end */
#define STOP_TO 19.0f
#define STRIPE 10.0f /* a zebra's period across the road */

/* Distance to a segment. */
static float get_segment(float x, float y, const PC_VEC2 a, const PC_VEC2 b)
{
    const float dx = b[0] - a[0], dy = b[1] - a[1];
    const float t =
        ((x - a[0]) * dx + (y - a[1]) * dy) / (dx * dx + dy * dy);
    const float k = fminf(fmaxf(t, 0.0f), 1.0f);

    return hypotf(x - a[0] - k * dx, y - a[1] - k * dy);
}

/* A shaft and a full head, all their ends round. */
void _pc_paint_arrow(float color[3], float paint, float across, float along)
{
    static const PC_VEC2 foot = {0.0f, 1.5f}, neck = {0.0f, 15.0f};
    static const PC_VEC2 tip = {0.0f, 22.0f}, base = {0.0f, 14.0f};
    static const PC_VEC2 barb = {5.0f, 14.0f};
    const float side = fabsf(across);
    float shaft, inside, rim;

    if (side > 8.0f || along < -2.0f || along > 25.0f) {
        return;
    }
    shaft = get_segment(side, along, foot, neck) - 1.5f;
    inside = fmaxf(base[1] - along,
                   (side - (tip[1] - along) * 0.62f) * 0.85f);
    rim = fminf(get_segment(side, along, tip, barb),
                get_segment(side, along, base, barb));
    _pc_mix_color(color, _pc_paint_white,
                  paint * _pc_fill(fminf(shaft, fminf(inside, rim - 1.3f))));
}

/*
 * The other road must be met squarely and go on past this one. At a T the
 * zebra would bend round the other's end, so the through road has none.
 */
bool _pc_is_crossing(const PC_ROAD_HIT *road)
{
    /* Over the other road, as where the zebra is. */
    const float end = road->roads > 1
                          ? road->end - road->other + _PC_ZEBRA_TO
                          : road->end;

    return road->other < STOP_TO + 1.0f && fabsf(road->ahead) > 0.94f &&
           end > _PC_CLEAR && road->other_end > road->half + _PC_CLEAR;
}

static float get_stop_line_start(const PC_ROAD_HIT *road)
{
    if (road->oneway) {
        return -9.0f; /* from side to side */
    }
    return road->type == PC_ROAD_BOULEVARD ? PC_MEDIAN_HALF + 5.0f : 3.0f;
}

void _pc_paint_crossing(float color[3], const PC_ROAD_HIT *road, float paint)
{
    const int count = (int)((2.0f * road->half - 10.0f) / STRIPE);
    const float width = (float)count * STRIPE;
    const float across = road->right ? road->offset : -road->offset;
    const float u = across + width / 2.0f;
    const float middle = (_PC_ZEBRA_FROM + _PC_ZEBRA_TO) / 2.0f;
    const bool leads = road->ahead > 0.0f; /* forward goes to the junction */

    if (u > 0.0f && u < width) {
        const float d = _pc_get_box(
            fmodf(u, STRIPE) - STRIPE / 2.0f, road->other - middle, 2.9f,
            middle - _PC_ZEBRA_FROM, 1.2f);

        _pc_mix_color(color, _pc_paint_white, paint * _pc_fill(d));
    }
    /* Across the lanes that come to it: the right half, or a one way's all. */
    if (road->oneway ? leads : road->right == leads) {
        _pc_mix_color(color, _pc_paint_white,
                      paint * _pc_cover(road->other, STOP_FROM, STOP_TO) *
                          _pc_cover(road->offset, get_stop_line_start(road),
                                    road->half - 5.0f));
    }
}
