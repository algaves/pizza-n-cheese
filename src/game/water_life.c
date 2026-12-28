/* When the water's sprites start, and what they are like at an age. */
#include <math.h>

#include "pc/water.h"

#define AGE_STEPS 12 /* of a column: 0.1 s */
#define LIFE_STEPS (AGE_STEPS * PC_WATER_COLUMNS)

static uint32_t mix(uint32_t a, uint32_t b)
{
    uint32_t h = a * 2246822519u + b * 3266489917u + 1u;

    h = (h ^ (h >> 15)) * 2246822519u;
    return h ^ (h >> 13);
}

static bool is_lap(const PC_WATER_PLACE *p)
{
    return p->kind >= PC_LAP_BEACH;
}

/* The outer two clots of each side. */
static bool is_outer(const PC_WATER_PLACE *p)
{
    return is_lap(p) && (p->clot < 2 || p->clot > 4);
}

/* True if a turn of the place begins at this step; *turn says which. */
static bool begins(const PC_WATER_PLACE *p, uint32_t step, uint32_t *turn)
{
    /* A lap returns every 3.4 to 5 s; a glint rests 1.5 to 4.5 s. */
    const uint32_t period = is_lap(p)
                                ? 408u + p->hash % 193u
                                : LIFE_STEPS + 180u + p->hash % 361u;
    const uint32_t late = is_outer(p) ? mix(p->hash, p->clot) % 37u : 0u;
    const uint32_t since = step + p->hash / 7u % period - late;

    *turn = since / period;
    return since % period == 0 &&
           !(is_lap(p) && mix(p->hash, *turn) % 5u == 0);
}

void pc_age_water(PC_WATER_LIFE *life, uint32_t step)
{
    int i, kept = 0;

    for (i = 0; i < life->count; i++) {
        if (step - life->sprites[i].born < LIFE_STEPS) {
            life->sprites[kept++] = life->sprites[i];
        }
    }
    life->count = kept;
}

void pc_start_water(PC_WATER_LIFE *life, const PC_WATER_CHUNK *chunk,
                    uint32_t step, const PC_VEC2 center, float radius,
                    int limit)
{
    int i;

    for (i = 0; i < chunk->count && life->count < limit; i++) {
        const PC_WATER_PLACE *p = &chunk->places[i];
        const float dx = p->x - center[0], dy = p->y - center[1];
        uint32_t turn;

        if (dx * dx + dy * dy < radius * radius && begins(p, step, &turn)) {
            life->sprites[life->count++] =
                (PC_WATER_SPRITE){*p, step, turn};
        }
    }
}

bool pc_get_water_sprite(const PC_WATER_SPRITE *s, float age, PC_VEC2 at,
                         float *size, int *column, int *row)
{
    const PC_WATER_PLACE *p = &s->place;
    const uint32_t h = mix(p->hash + p->clot, s->turn);

    if (age < 0.0f || age >= (float)LIFE_STEPS) {
        return false;
    }
    *column = (int)age / AGE_STEPS;
    *size = 13.0f + (float)(h % 51u) / 10.0f;
    if (is_outer(p)) {
        *size *= 2.0f / 3.0f;
    }
    if (p->kind == PC_LAP_LAKE) {
        *size *= 0.75f;
    }
    if (is_lap(p)) {
        /* In to the shore and half way back; a lake is calmer. */
        const bool wall = p->kind == PC_LAP_WALL;
        const float from = wall                      ? 13.0f
                           : p->kind == PC_LAP_BEACH ? 15.0f
                                                     : 9.0f;
        const float to = wall ? 8.0f : p->kind == PC_LAP_BEACH ? 2.0f : 3.0f;
        const float u = age / (float)LIFE_STEPS;
        float t = u < 0.65f ? u / 0.65f : 1.0f - (u - 0.65f) / 0.7f;
        float out;

        t = t * t * (3.0f - 2.0f * t);
        out = from + (to - from) * t;
        if (wall) { /* or it climbs it */
            out = fmaxf(out, 0.45f * *size);
        }
        at[0] = p->x - p->nx * out;
        at[1] = p->y - p->ny * out;
        *row = 6 + (int)(h / 64u % 4u);
    } else {
        at[0] = p->x + (float)(h / 64u % 9u) - 4.0f;
        at[1] = p->y + (float)(h / 1024u % 9u) - 4.0f;
        *row = (p->kind == PC_GLINT_LAKE ? 3 : 0) + (int)(h / 16384u % 3u);
    }
    return true;
}
