/* Road markings, drawn from the distances to the road. Sizes in pixels. */
#include <math.h>

#include "bake_internal.h"

const float _pc_paint_white[3] = {236.0f, 231.0f, 218.0f};
static const float cream[3] = {228.0f, 215.0f, 188.0f};
static const float joint[3] = {58.0f, 57.0f, 62.0f};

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

float _pc_get_box(float x, float y, float a, float b, float radius)
{
    const float u = fabsf(x) - a + radius, v = fabsf(y) - b + radius;

    return hypotf(fmaxf(u, 0.0f), fmaxf(v, 0.0f)) +
           fminf(fmaxf(u, v), 0.0f) - radius;
}

/*
 * A fat rounded stone from low to high along `out`, the unit vector that way.
 * Its sides are lit by the sun in the north west; (0, 0) leaves them even.
 */
static void paint_stone(float color[3], float at, float low, float high,
                        const PC_VEC2 out)
{
    const float t = (2.0f * at - low - high) / (high - low); /* -1 to 1 */
    const float slope = t * t * t;
    const float sun = -0.7071f * (out[0] + out[1]) * slope;
    const float light = 1.02f + 0.17f * sun - 0.10f * fabsf(slope);
    float stone[3];
    int i;

    for (i = 0; i < 3; i++) {
        stone[i] = cream[i] * light;
    }
    _pc_mix_color(color, stone, _pc_cover(at, low, high));
}

/* A soft shade: full up to `at` 0, dark by `amount`, and none at `reach`. */
static void shade(float color[3], float at, float reach, float amount)
{
    const float t = fminf(1.0f - at / reach, 1.0f);
    int i;

    if (t <= 0.0f) {
        return;
    }
    for (i = 0; i < 3; i++) {
        color[i] *= 1.0f - amount * t * t;
    }
}

void _pc_paint_road(float color[3], const PC_SPOT *spot, float wear)
{
    const PC_ROAD_HIT *road = &spot->road;

    if (spot->median || (road->roads == 0 && !spot->paved &&
                         spot->border < _PC_CURB_REACH)) {
        shade(color, spot->border - 3.8f, 1.2f, 0.25f);
        paint_stone(color, spot->border, -0.4f, 4.0f, spot->inward);
    } else if (spot->paved && road->edge < _PC_CURB_REACH) {
        shade(color, road->edge - 4.4f, 0.6f, 0.25f);
        _pc_mix_color(color, joint, 0.8f * _pc_cover(road->edge, -1.0f, 1.0f));
        paint_stone(color, road->edge, 0.2f, 4.5f, road->away);
    } else if (spot->sidewalk && road->edge > PC_SIDEWALK - _PC_TRIM) {
        /* The edging against the grass. */
        shade(color, PC_SIDEWALK - road->edge, _PC_TRIM, 0.35f);
    } else if (road->roads > 0 && !spot->paved) {
        const float paint = 1.0f - 0.22f * wear;

        /* Not on the round cap of an open end, where lanes would bend. */
        if (road->roads == 1 && road->end > 0.5f) {
            _pc_paint_lanes(color, road, paint);
        }
        _pc_paint_edge(color, road, paint);
        /* The gutter: a soft shade at the foot of the curb. */
        shade(color, -road->edge, 3.6f, 0.34f);
    }
}
