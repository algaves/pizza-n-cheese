/* What a street has besides its lines: manholes, mended pieces and drains. */
#include <math.h>
#include <stdint.h>

#include "bake_internal.h"

#define COVER_PERIOD 230.0f /* along each lane; one place in each */
#define COVER_REACH 32.0f   /* the longest half of what is there */
#define DRAIN_PERIOD 200.0f

static uint32_t hash_place(int a, int b)
{
    uint32_t h = (uint32_t)a * 0x8da6b343u ^ (uint32_t)b * 0xd8163841u;

    h = (h ^ (h >> 15)) * 0x2c1b3c6du;
    h = (h ^ (h >> 12)) * 0x297a2d39u;

    return h ^ (h >> 15);
}

static void darken(float color[3], float scale, float amount)
{
    const float dark[3] = {color[0] * scale, color[1] * scale,
                           color[2] * scale};

    _pc_mix_color(color, dark, amount);
}

/* Two rings and a knob, r from its middle. */
static void paint_manhole(float color[3], float r)
{
    static const float iron[3] = {112.0f, 114.0f, 120.0f};
    static const float rim[3] = {66.0f, 68.0f, 75.0f};

    _pc_mix_color(color, rim, _pc_fill(r - 5.4f));
    _pc_mix_color(color, iron, _pc_fill(r - 4.4f));
    _pc_mix_color(color, rim, 0.55f * _pc_fill(fabsf(r - 2.5f) - 0.45f));
    _pc_mix_color(color, rim, 0.8f * _pc_fill(r - 0.8f));
}

void _pc_paint_covers(float color[3], const PC_ROAD_HIT *road, int lane,
                      float across)
{
    const int cell = (int)floorf(road->along / COVER_PERIOD);
    const uint32_t h =
        hash_place(cell, lane * 31 + (int)road->half * 7 + road->right);
    const float along = road->along - ((float)cell + 0.5f) * COVER_PERIOD -
                        (float)(h >> 8 & 63);

    if (fabsf(along) > COVER_REACH || fabsf(across) > 9.0f ||
        road->bridge != NULL) {
        return;
    }
    if ((h & 7) < 3) {
        paint_manhole(color, hypotf(along, across));
    } else if ((h & 7) < 5) { /* mended: darker, with a sealed rim */
        const float half = 16.0f + (float)(h >> 16 & 15);
        const float d = _pc_get_box(along, across, half, 7.5f, 2.5f);

        darken(color, 0.86f, _pc_fill(d));
        darken(color, 0.84f, _pc_fill(fabsf(d) - 0.6f));
    }
}

/* At the curb, on both sides of the road. */
void _pc_paint_drain(float color[3], const PC_ROAD_HIT *road)
{
    static const float iron[3] = {104.0f, 106.0f, 112.0f};
    static const float dark[3] = {48.0f, 49.0f, 55.0f};
    float along, d;

    if (road->edge < -5.5f || road->end <= _PC_CLEAR ||
        road->other <= _PC_CLEAR) {
        return;
    }
    along = fmodf(road->along, DRAIN_PERIOD) - DRAIN_PERIOD / 2.0f;
    d = _pc_get_box(along, road->edge + 2.2f, 5.5f, 2.0f, 0.8f);
    if (d < 1.0f) {
        const float slot = fabsf(fmodf(along + 40.0f, 2.8f) - 1.4f);

        _pc_mix_color(color, iron, _pc_fill(d));
        _pc_mix_color(color, dark, _pc_fill(fmaxf(d + 0.7f, slot - 0.7f)));
    }
}
