/*
 * Which places in parks and squares order. A park is an area with a stone
 * border or a square zone of green; a square, an area of asphalt or a square
 * zone of asphalt or paving.
 */
#include <math.h>

#include "level_internal.h"
#include "walker_internal.h"
#include "world_internal.h"

#define GRID 40.0f   /* px between the places that are tried */
#define INSIDE 24.0f /* px of the same ground all round one */
#define CLEAR 16.0f  /* px from what stands */

static bool is_open(PC_SURFACE s)
{
    return s == PC_SURFACE_GRASS || s == PC_SURFACE_MEADOW ||
           s == PC_SURFACE_ASPHALT || s == PC_SURFACE_PAVING;
}

/* That ground, and no road, building, pier or median. */
static bool is_ground(const PC_LEVEL *level, const PC_ROAD_NETWORK *network,
                      float x, float y, PC_SURFACE surface)
{
    PC_SPOT spot;

    pc_get_level_spot(&spot, level, network, x, y);
    return spot.surface == surface && spot.building == NULL &&
           spot.road.roads == 0 && !spot.median && !spot.bridge &&
           !spot.sidewalk;
}

/* The places in a box, inside the curve if there is one. */
static bool add_box(PC_WORLD *w, const PC_LEVEL *level,
                    const PC_ROAD_NETWORK *network, const PC_SHAPE_CURVE *c,
                    const float *box, PC_SURFACE surface)
{
    static const float around[5][2] = {
        {0, 0}, {INSIDE, 0}, {-INSIDE, 0}, {0, INSIDE}, {0, -INSIDE}};
    float x, y;

    for (y = box[1] + INSIDE; y <= box[3] - INSIDE; y += GRID) {
        for (x = box[0] + INSIDE; x <= box[2] - INSIDE; x += GRID) {
            const PC_VEC2 at = {x, y};
            PC_HIT_REF near;
            int i = 0;

            if ((c != NULL && !_pc_is_inside(network, c, x, y)) ||
                _pc_find_obstacles(w, at, CLEAR, &near, 1) > 0) {
                continue;
            }
            while (i < 5 && is_ground(level, network, x + around[i][0],
                                      y + around[i][1], surface)) {
                i++;
            }
            if (i == 5 && !_pc_add_open_stop(w, at, true)) {
                return false;
            }
        }
    }
    return true;
}

const char *_pc_add_park_stops(PC_WORLD *w, const PC_LEVEL *level,
                               const PC_ROAD_NETWORK *network)
{
    static const char *const full = "too many places in parks and squares";
    int i;

    for (i = 0; i < network->cover_count; i++) {
        const PC_SHAPE_CURVE *c = &network->covers[i];

        if (c->half == 0.0f && is_open(c->surface) &&
            (c->stone || c->surface == PC_SURFACE_ASPHALT) &&
            !add_box(w, level, network, c, c->box, c->surface)) {
            return full;
        }
    }
    for (i = 0; i < level->zone_count; i++) {
        const PC_ZONE *z = &level->zones[i];
        const float box[4] = {z->left, z->top, z->left + z->width,
                              z->top + z->height};

        if (z->square && is_open(z->surface) &&
            !add_box(w, level, network, NULL, box, z->surface)) {
            return full;
        }
    }
    return NULL;
}
