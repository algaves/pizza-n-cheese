/* What is near one chunk, so that its bake costs the same on any level. */
#include <string.h>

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

/* True if a side of the shape comes within its reach. */
static bool is_shape_near(const PC_ROAD_NETWORK *network,
                          const PC_SHAPE_CURVE *c, float left, float top)
{
    int i;

    for (i = 0; i < c->count - 1; i += PC_ROAD_RUN) {
        const float *run = network->runs[(c->first + i) / PC_ROAD_RUN];

        if (is_near(left, top, c->reach, run[0], run[1], run[2], run[3])) {
            return true;
        }
    }
    return false;
}

/* Those near, and those whose inside has all of the chunk. */
static int copy_shapes(PC_SHAPE_CURVE *near, PC_ROAD_NETWORK *roads,
                       const PC_SHAPE_CURVE *shapes, int count,
                       const PC_ROAD_NETWORK *network, float left, float top)
{
    int i, kept = 0;

    for (i = 0; i < count; i++) {
        const PC_SHAPE_CURVE *c = &shapes[i];
        const int first = roads->sample_count;
        /* Whole runs, as they are in the network's pool. */
        const int runs = (c->count + PC_ROAD_RUN - 1) / PC_ROAD_RUN;
        const size_t size = (size_t)(runs * PC_ROAD_RUN);

        if (is_shape_near(network, c, left, top)) {
            near[kept] = *c;
            near[kept].first = first;
            memcpy(roads->samples + first, network->samples + c->first,
                   size * sizeof(network->samples[0]));
            memcpy(roads->beaches + first, network->beaches + c->first,
                   size * sizeof(network->beaches[0]));
            memcpy(roads->runs + first / PC_ROAD_RUN,
                   network->runs + c->first / PC_ROAD_RUN,
                   (size_t)runs * sizeof(network->runs[0]));
            roads->sample_count += (int)size;
            kept++;
        } else if (c->half == 0.0f &&
                   _pc_is_inside(network, c, left + PC_CHUNK_PIXELS / 2.0f,
                                 top + PC_CHUNK_PIXELS / 2.0f)) {
            near[kept] = *c;
            near[kept].count = 0; /* everywhere */
            kept++;
        }
    }
    return kept;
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
        const float reach =
            b->look == NULL ? PC_SHADOW : _pc_get_shade_reach(b);

        if (is_near(left, top, reach, b->left, b->top, b->left + b->width,
                    b->top + b->height)) {
            near->buildings[near->building_count++] = *b;
        }
    }
    for (i = 0; i < network->count; i++) {
        if (is_road_near(&network->paths[i], left, top)) {
            roads->paths[roads->count++] = network->paths[i];
        }
    }
    near->sea = level->sea;
    roads->bare = network->bare;
    roads->sample_count = 0;
    roads->island_count =
        copy_shapes(roads->islands, roads, network->islands,
                    network->island_count, network, left, top);
    roads->cover_count =
        copy_shapes(roads->covers, roads, network->covers,
                    network->cover_count, network, left, top);
    nearby->open_sea = near->sea && near->zone_count == 0 &&
                       near->building_count == 0 && roads->count == 0 &&
                       roads->island_count == 0 && roads->cover_count == 0;
}
