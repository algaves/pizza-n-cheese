/* What is near one chunk, so that its bake costs the same on any level. */
#include "bake_internal.h"
#include "level_internal.h"

/* The blocks at a chunk's sides reach this far past it, and some more. */
#define OVERHANG 8.0f

/* True if a box is within margin of the chunk at (left, top). */
static bool is_near(float left, float top, float margin, float x0, float y0,
                    float x1, float y1)
{
    const float reach = margin + OVERHANG;

    return x1 >= left - reach && x0 <= left + PC_CHUNK_PIXELS + reach &&
           y1 >= top - reach && y0 <= top + PC_CHUNK_PIXELS + reach;
}

/* By its runs: the box of a long road, or of a ring, holds half the level. */
static bool is_road_near(const PC_ROAD_PATH *path, float left, float top)
{
    int i;

    for (i = 0; i < path->count - 1; i += PC_ROAD_RUN) {
        const float *run = path->runs[i / PC_ROAD_RUN];

        if (is_near(left, top, path->width / 2.0f + _PC_ROAD_NEAR, run[0],
                    run[1], run[2], run[3])) {
            return true;
        }
    }
    return false;
}

/* In the level's order, which says what covers what. */
void pc_find_nearby(PC_NEARBY *nearby, const PC_LEVEL *level,
                    const PC_ROAD_NETWORK *network, float left, float top)
{
    PC_LEVEL *near = &nearby->level;
    PC_ROAD_NETWORK *roads = &nearby->roads;
    int i;

    near->zone_count = near->building_count = roads->count = 0;
    for (i = 0; i < level->zone_count; i++) {
        const PC_ZONE *z = &level->zones[i];

        if (is_near(left, top, _PC_EDGE_WOBBLE, z->left, z->top,
                    z->left + z->width, z->top + z->height)) {
            near->zones[near->zone_count++] = *z;
        }
    }
    for (i = 0; i < level->building_count; i++) {
        const PC_BUILDING *b = &level->buildings[i];

        if (is_near(left, top, PC_SHADOW, b->left, b->top, b->left + b->width,
                    b->top + b->height)) {
            near->buildings[near->building_count++] = *b;
        }
    }
    for (i = 0; i < network->count; i++) {
        if (is_road_near(&network->paths[i], left, top)) {
            roads->paths[roads->count++] = network->paths[i];
        }
    }
}
