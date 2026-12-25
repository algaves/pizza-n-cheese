/* What is at a point of the level: for the physics and for the picture. */
#include <math.h>

#include "pc/level.h"

#define EDGE_WOBBLE 5.0f   /* pixels a zone's edge strays, at most */
#define EDGE_FEATURE 44.0f /* pixels between its bumps */

/* The median opens this far before a crossing road and an end. */
#define MEDIAN_CLEAR 12.0f
#define MEDIAN_END 40.0f
#define NO_BORDER 1e6f

/* The building over the point moved by (-off, -off), or NULL. */
static const PC_BUILDING *find_building(const PC_LEVEL *level, float x,
                                        float y, float off)
{
    int i;

    for (i = 0; i < level->building_count; i++) {
        const PC_BUILDING *b = &level->buildings[i];
        const float across = x - off - b->left, down = y - off - b->top;

        if (across >= 0.0f && across < b->width && down >= 0.0f &&
            down < b->height) {
            return b;
        }
    }
    return NULL;
}

static float get_border(float across, float down, float width, float height)
{
    return fminf(fminf(across, width - across), fminf(down, height - down));
}

/* The unit vector from the nearest side of a zone to its middle. */
static void get_inward(PC_VEC2 inward, const PC_ZONE *z, float x, float y)
{
    const float across = x - z->left - z->width / 2.0f;
    const float down = y - z->top - z->height / 2.0f;
    const bool beside =
        z->width / 2.0f - fabsf(across) <= z->height / 2.0f - fabsf(down);

    inward[0] = beside ? (across < 0.0f ? 1.0f : -1.0f) : 0.0f;
    inward[1] = beside ? 0.0f : (down < 0.0f ? 1.0f : -1.0f);
}

static bool contains(const PC_ZONE *z, float x, float y)
{
    return x >= z->left && x < z->left + z->width && y >= z->top &&
           y < z->top + z->height;
}

/*
 * The last zone over the point covers the others; NULL if none does. Ragged
 * zones are tested at (rx, ry), the exact ones at (x, y).
 */
static const PC_ZONE *find_zone(const PC_LEVEL *level, float x, float y,
                                float rx, float ry)
{
    int i;

    for (i = level->zone_count - 1; i >= 0; i--) {
        const PC_ZONE *z = &level->zones[i];

        if (z->square || z->paved ? contains(z, x, y) : contains(z, rx, ry)) {
            return z;
        }
    }
    return NULL;
}

/* How far inside a boulevard's median a point is; negative outside it. */
static float get_median_depth(const PC_ROAD_HIT *road)
{
    if (road->type != PC_ROAD_BOULEVARD) {
        return -1.0f;
    }
    return fminf(PC_MEDIAN_HALF - road->offset,
                 fminf(road->other - MEDIAN_CLEAR, road->end - MEDIAN_END));
}

void pc_get_level_spot(PC_SPOT *spot, const PC_LEVEL *level,
                       const PC_ROAD_NETWORK *network, float x, float y)
{
    const float u = x / EDGE_FEATURE, v = y / EDGE_FEATURE;
    const PC_ZONE *zone;
    float dx, dy;

    spot->inward[0] = spot->inward[1] = 0.0f;
    spot->terrain = PC_TERRAIN_ASPHALT;
    spot->paved = false;
    spot->median = false;
    spot->border = NO_BORDER;
    spot->shadow = false;
    spot->building = find_building(level, x, y, 0.0f);
    if (spot->building != NULL) {
        const PC_BUILDING *b = spot->building;

        spot->road = (PC_ROAD_HIT){0};
        spot->road.edge = spot->road.other = NO_BORDER;
        spot->border =
            get_border(x - b->left, y - b->top, b->width, b->height);
        return;
    }
    spot->shadow = find_building(level, x, y, PC_SHADOW) != NULL;
    pc_find_road(&spot->road, network, x, y);
    if (spot->road.roads > 0) {
        const float depth = get_median_depth(&spot->road);

        spot->median = depth > 0.0f;
        if (spot->median) {
            spot->terrain = PC_TERRAIN_GRASS;
            spot->border = depth; /* stone all around, also at its ends */
            if (depth >= PC_MEDIAN_HALF - spot->road.offset) { /* a side */
                spot->inward[0] = -spot->road.away[0];
                spot->inward[1] = -spot->road.away[1];
            }
        }
        return;
    }
    /* The offsets make the two directions stray independently. */
    dx = (pc_get_noise(u, v) - 0.5f) * 2.0f * EDGE_WOBBLE;
    dy = (pc_get_noise(u + 37.5f, v + 17.5f) - 0.5f) * 2.0f * EDGE_WOBBLE;
    zone = find_zone(level, x, y, x + dx, y + dy);
    if (zone == NULL || zone->paved) {
        spot->paved = true;
        return;
    }
    spot->terrain = zone->terrain;
    if (zone->square && spot->terrain != PC_TERRAIN_ASPHALT) {
        spot->border = get_border(x - zone->left, y - zone->top, zone->width,
                                  zone->height);
        get_inward(spot->inward, zone, x, y);
    }
}
