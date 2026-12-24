/* Deterministic value noise: a random value per lattice point, blended. */
#include <math.h>
#include <stdint.h>

#include "pc/level.h"

/* The value in [0, 1] of a lattice point. */
static float lattice(int column, int row)
{
    uint32_t h = (uint32_t)column * 73856093u ^ (uint32_t)row * 19349663u;

    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;

    return (float)(h & 0xffffffu) / 16777215.0f;
}

static float blend(float a, float b, float t)
{
    return a + (b - a) * t;
}

float pc_get_noise(float x, float y)
{
    const float left = floorf(x), top = floorf(y);
    const int column = (int)left, row = (int)top;
    float u = x - left, v = y - top;

    /* Smoothstep, so there are no creases along the lattice. */
    u = u * u * (3.0f - 2.0f * u);
    v = v * v * (3.0f - 2.0f * v);

    return blend(
        blend(lattice(column, row), lattice(column + 1, row), u),
        blend(lattice(column, row + 1), lattice(column + 1, row + 1), u), v);
}
