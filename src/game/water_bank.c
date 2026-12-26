/* The edge of a lake, which has no distance to it as the sea's shore has. */
#include <math.h>

#include "level_internal.h"

#define WAYS 16      /* that are looked in for the edge, */
#define ROUND 6.0f   /* and px around a place on it, for the way to the land */
#define COARSE 4.0f  /* px */
#define HALVINGS 6   /* of those: to a sixteenth of a pixel */
#define STEP (6.2831853f / WAYS)

bool _pc_is_lake(const PC_SPOT *s)
{
    return s->surface == PC_SURFACE_WATER && s->terrain == PC_TERRAIN_WATER &&
           !s->bridge;
}

bool _pc_has_lake(const PC_LEVEL *level, const PC_ROAD_NETWORK *network)
{
    int i;

    for (i = 0; i < level->zone_count; i++) {
        if (level->zones[i].surface == PC_SURFACE_WATER) {
            return true;
        }
    }
    for (i = 0; i < network->cover_count; i++) {
        if (network->covers[i].surface == PC_SURFACE_WATER) {
            return true;
        }
    }
    return false;
}

static bool is_wet(const PC_LEVEL *level, const PC_ROAD_NETWORK *network,
                   float x, float y)
{
    PC_SPOT s;

    pc_get_level_spot(&s, level, network, x, y);
    return _pc_is_lake(&s);
}

bool _pc_cross_bank(const PC_LEVEL *level, const PC_ROAD_NETWORK *network,
                    PC_VEC2 at, const PC_VEC2 way, float reach)
{
    const bool wet = is_wet(level, network, at[0], at[1]);
    float near = 0.0f, far = 0.0f;
    int i;

    do {
        near = far;
        far += COARSE;
        if (far > reach) {
            return false;
        }
    } while (is_wet(level, network, at[0] + way[0] * far,
                    at[1] + way[1] * far) == wet);
    for (i = 0; i < HALVINGS; i++) {
        const float middle = (near + far) / 2.0f;

        if (is_wet(level, network, at[0] + way[0] * middle,
                   at[1] + way[1] * middle) == wet) {
            near = middle;
        } else {
            far = middle;
        }
    }
    at[0] += way[0] * far;
    at[1] += way[1] * far;
    return true;
}

bool _pc_find_bank(const PC_LEVEL *level, const PC_ROAD_NETWORK *network,
                   PC_VEC2 at, PC_VEC2 land, float reach)
{
    const PC_VEC2 from = {at[0], at[1]};
    const bool wet = is_wet(level, network, at[0], at[1]);
    float nearest = INFINITY, length;
    int i;

    for (i = 0; i < WAYS; i++) {
        const PC_VEC2 way = {cosf((float)i * STEP), sinf((float)i * STEP)};
        PC_VEC2 there = {from[0], from[1]};
        float away;

        /* At its reach first: most squares are all lake, or all land. */
        if (is_wet(level, network, from[0] + way[0] * reach,
                   from[1] + way[1] * reach) == wet ||
            !_pc_cross_bank(level, network, there, way, reach + COARSE)) {
            continue;
        }
        away = hypotf(there[0] - from[0], there[1] - from[1]);
        if (away < nearest) {
            nearest = away;
            at[0] = there[0];
            at[1] = there[1];
        }
    }
    if (nearest == INFINITY) {
        return false;
    }
    land[0] = land[1] = 0.0f;
    for (i = 0; i < WAYS; i++) {
        const float x = cosf((float)i * STEP), y = sinf((float)i * STEP);

        if (!is_wet(level, network, at[0] + x * ROUND, at[1] + y * ROUND)) {
            land[0] += x;
            land[1] += y;
        }
    }
    length = hypotf(land[0], land[1]);
    if (length < 1.0f) {
        return false; /* a spit, or a corner of nothing */
    }
    land[0] /= length;
    land[1] /= length;
    return true;
}
