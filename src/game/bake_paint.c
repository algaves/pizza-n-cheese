/* Road markings, drawn from the distances to the road. Sizes in pixels. */
#include <math.h>

#include "bake_internal.h"

static const float cream[3] = {224.0f, 208.0f, 168.0f};
static const float joint[3] = {44.0f, 40.0f, 38.0f};

float _pc_cover(float x, float low, float high)
{
    const float inside = fminf(x - low, high - x) * PC_TEXELS_PER_PIXEL + 0.5f;

    return fminf(fmaxf(inside, 0.0f), 1.0f);
}

void _pc_mix_color(float color[3], const float paint[3], float amount)
{
    int i;

    for (i = 0; i < 3; i++) {
        color[i] += (paint[i] - color[i]) * amount;
    }
}

/* A stone band with a dark joint, inward from distance 0. */
static void paint_stone(float color[3], float inward)
{
    _pc_mix_color(color, cream, _pc_cover(inward, -1.0f, 3.2f));
    _pc_mix_color(color, joint, 0.7f * _pc_cover(inward, 3.2f, 4.4f));
}

void _pc_paint_road(float color[3], const PC_SPOT *spot, float wear)
{
    const PC_ROAD_HIT *road = &spot->road;

    if (spot->median) {
        paint_stone(color, spot->border);
    } else if (spot->paved && road->edge < _PC_CURB_REACH) {
        _pc_mix_color(color, cream, _pc_cover(road->edge, 1.0f, 4.2f));
        _pc_mix_color(color, joint, _pc_cover(road->edge, -1.0f, 1.0f));
        _pc_mix_color(color, joint, 0.6f * _pc_cover(road->edge, 4.2f, 5.0f));
    } else if (road->roads > 0 && !spot->paved) {
        const float paint = 1.0f - 0.65f * wear;

        _pc_paint_edge(color, road, paint);
        /* Not on the round cap of an open end, where lanes would bend. */
        if (road->roads == 1 && road->end > 0.5f) {
            _pc_paint_lanes(color, road, paint);
        }
    } else if (spot->border < _PC_CURB_REACH) {
        paint_stone(color, spot->border);
    }
}
