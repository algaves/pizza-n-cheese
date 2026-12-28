/* The beaches as the bathers know them: where they lie, walk and swim. */
#include <math.h>

#include "pc/terrain.h"

#include "people_internal.h"

#define GRID 44.0f     /* px from one place for a towel to the next, */
#define JITTER 3.0f    /* and off that grid */
#define TOWEL 20.0f    /* px round it that must be level sand */
#define CLEAR 24.0f    /* px to what stands */
#define ASKEW 25.0f    /* degrees that they lie off the way to the water */
#define FARTHEST 340.0f /* px to the water: more than any sand is deep */
#define STRIDE 5.0f
#define SWIM_OUT 10.0f /* px past where they float */
#define FLOAT 8.0f     /* px to where the water ends: less, and they walk */
#define DEEP 12.0f     /* px that they keep to the deep sea */

static PC_TERRAIN_TYPE get_ground(const PC_WORLD *w, float x, float y)
{
    const PC_TERRAIN_MAP map = pc_get_world_map(w);

    return pc_get_terrain_at(&map, x, y);
}

/* True below the walls, but not under a pier or a bridge. */
static bool is_low(const PC_WORLD *w, float x, float y)
{
    return w->heights.drop > 0.0f &&
           pc_get_height(&w->heights, x, y) < -w->heights.drop / 2.0f;
}

bool _pc_is_afloat(const PC_WORLD *w, const PC_VEC2 at)
{
    int i;

    for (i = 0; i < 4; i++) {
        const PC_TERRAIN_TYPE t =
            get_ground(w, at[0] + (i == 0 ? FLOAT : i == 1 ? -FLOAT : 0.0f),
                       at[1] + (i == 2 ? FLOAT : i == 3 ? -FLOAT : 0.0f));

        if (t != PC_TERRAIN_WATER && t != PC_TERRAIN_SEA) {
            return false;
        }
    }
    return true;
}

bool _pc_is_beach(const PC_WORLD *w, const PC_VEC2 from, const PC_VEC2 at)
{
    const PC_TERRAIN_TYPE t = get_ground(w, at[0], at[1]);
    int i;

    /* Off a ramp, but not on to one. */
    if (t != PC_TERRAIN_SAND && t != PC_TERRAIN_WATER &&
        (t == PC_TERRAIN_SEA || t != get_ground(w, from[0], from[1]))) {
        return false;
    }
    for (i = 0; i < 4; i++) {
        if (get_ground(w, at[0] + (i < 2 ? DEEP : -DEEP),
                       at[1] + (i % 2 == 0 ? DEEP : -DEEP)) ==
            PC_TERRAIN_SEA) {
            return false;
        }
    }
    return is_low(w, at[0], at[1]);
}

/* Level sand, off the ramps and what is before their feet. */
static bool is_place(const PC_WORLD *w, const PC_VEC2 at)
{
    PC_HIT_REF near;
    int i;

    for (i = 0; i < 9; i++) {
        const float x = at[0] + (float)(i % 3 - 1) * TOWEL;
        const float y = at[1] + (float)(i / 3 - 1) * TOWEL;
        float along;

        if (get_ground(w, x, y) != PC_TERRAIN_SAND || !is_low(w, x, y) ||
            pc_find_ramp(&w->heights, x, y, &along) != NULL) {
            return false;
        }
    }
    return _pc_find_obstacles(w, at, CLEAR, &near, 1) == 0;
}

/* Sets the way from a place to the water; false if it is not free. */
static bool find_water(const PC_WORLD *w, PC_BEACH_SPOT *s)
{
    PC_VEC2 at;
    float length;

    pc_get_slope(&w->heights, s->at[0], s->at[1], false, s->way);
    length = hypotf(s->way[0], s->way[1]);
    if (length <= 0.0f) {
        return false;
    }
    s->way[0] /= length;
    s->way[1] /= length;
    for (s->out = STRIDE; s->out < FARTHEST; s->out += STRIDE) {
        PC_HIT_REF near;

        at[0] = s->at[0] + s->way[0] * s->out;
        at[1] = s->at[1] + s->way[1] * s->out;
        if (!_pc_is_beach(w, s->at, at) ||
            _pc_find_obstacles(w, at, STRIDE, &near, 1) != 0) {
            return false;
        }
        if (_pc_is_afloat(w, at)) {
            s->out += SWIM_OUT;
            at[0] += s->way[0] * SWIM_OUT;
            at[1] += s->way[1] * SWIM_OUT;
            return _pc_is_beach(w, s->at, at);
        }
    }
    return false;
}

bool _pc_find_beaches(PC_WORLD *w)
{
    PC_BEACH *beach = &w->people.beach;
    const PC_TERRAIN_MAP map = pc_get_world_map(w);
    const int side = (int)((float)map.columns * map.tile_size / GRID);
    int i;

    for (i = 0; w->heights.drop > 0.0f && i < side * side; i++) {
        uint32_t random = (uint32_t)i * 2654435761u + 1u;
        PC_BEACH_SPOT s;
        float lean[3];
        int k;

        for (k = 0; k < 3; k++) { /* from -1 to 1 */
            lean[k] = (float)(_pc_get_random(&random) % 2001) / 1000.0f - 1.0f;
        }
        s.at[0] = map.origin_x + ((float)(i % side) + 0.5f) * GRID +
                  lean[0] * JITTER;
        s.at[1] = map.origin_y + ((float)(i / side) + 0.5f) * GRID +
                  lean[1] * JITTER;
        if (!is_place(w, s.at) || !find_water(w, &s)) {
            continue;
        }
        if (beach->count == PC_MAX_BEACH_SPOTS) {
            return false;
        }
        s.heading =
            atan2f(s.way[1], s.way[0]) * _PC_DEGREES + lean[2] * ASKEW;
        beach->spots[beach->count++] = s;
    }
    return true;
}
