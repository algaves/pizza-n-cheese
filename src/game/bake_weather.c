/* World-space noise: stains and wear too large to repeat with the pictures. */
#include <math.h>

#include "bake_internal.h"

_PC_WEATHER _pc_get_weather(int gx, int gy)
{
    const float x = _pc_to_world(gx), y = _pc_to_world(gy);
    const float shade = 0.95f + 0.07f * pc_get_noise(x / 210.0f, y / 210.0f) +
                        0.03f * pc_get_noise(x / 57.0f + 9.5f, y / 57.0f);
    const float warmth =
        0.05f * (pc_get_noise(x / 160.0f, y / 160.0f + 31.5f) - 0.5f);
    const float grime = 0.6f * pc_get_noise(x / 41.0f + 71.5f, y / 41.0f) +
                        0.4f * pc_get_noise(x / 13.0f, y / 13.0f + 53.5f);
    const _PC_WEATHER w = {
        shade * (1.0f + warmth), shade, shade * (1.0f - warmth),
        fminf(fmaxf(grime * 3.0f - 1.35f, 0.0f), 1.0f)};

    return w;
}
