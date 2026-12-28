/* What is at a point of the level: for the physics and for the picture. */
#include <math.h>

#include "level_internal.h"

#define EDGE_FEATURE 44.0f /* pixels between its bumps */

/* The median opens this far before a crossing road and an end. */
#define MEDIAN_CLEAR 12.0f
#define MEDIAN_END 40.0f
#define NO_BORDER _PC_FAR

#define BRIDGE_SHADOW 14.0f /* pixels each way: it is higher than a pier */

/* The block over the point moved by (-off, -off), or NULL. */
static const PC_BUILDING *find_building(const PC_LEVEL *level, float x,
                                        float y, float off)
{
    int i;

    for (i = 0; i < level->building_count; i++) {
        const PC_BUILDING *b = &level->buildings[i];
        const float across = x - off - b->left, down = y - off - b->top;

        if (b->look == NULL && across >= 0.0f && across < b->width &&
            down >= 0.0f && down < b->height) {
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

        if (z->square || pc_surfaces[z->surface].built
                ? contains(z, x, y)
                : contains(z, rx, ry)) {
            return z;
        }
    }
    return NULL;
}

/* The last zone, area or path over the point, if there is one. */
static void take_cover(PC_SPOT *spot, const PC_LEVEL *level,
                       const PC_ROAD_NETWORK *network, float x, float y,
                       bool planks)
{
    const float u = x / EDGE_FEATURE, v = y / EDGE_FEATURE;
    /* The offsets make the two directions stray independently. */
    const float rx =
        x + (pc_get_noise(u, v) - 0.5f) * 2.0f * _PC_EDGE_WOBBLE;
    const float ry = y + (pc_get_noise(u + 37.5f, v + 17.5f) - 0.5f) * 2.0f *
                             _PC_EDGE_WOBBLE;
    const PC_ZONE *zone = find_zone(level, x, y, rx, ry);
    const PC_SHAPE_CURVE *cover = _pc_find_cover(
        spot, network, x, y, rx, ry, zone == NULL ? 0 : zone->order,
        planks);

    if (cover != NULL) {
        spot->surface = cover->surface;
        if (cover->half > 0.0f) {
            spot->shore = NO_BORDER; /* it is under */
        }
    } else if (zone != NULL) {
        spot->surface = zone->surface;
        spot->shore = NO_BORDER;
        if (zone->square && !pc_surfaces[zone->surface].built &&
            zone->surface != PC_SURFACE_ASPHALT) {
            spot->border = get_border(x - zone->left, y - zone->top,
                                      zone->width, zone->height);
            get_inward(spot->inward, zone, x, y);
        }
    } else {
        return;
    }
    spot->wet = 0.0f;
    spot->terrain = pc_surfaces[spot->surface].terrain;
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

static void clear_spot(PC_SPOT *spot)
{
    spot->inward[0] = spot->inward[1] = 0.0f;
    spot->terrain = PC_TERRAIN_ASPHALT;
    spot->surface = PC_SURFACE_ASPHALT;
    spot->paved = false;
    spot->median = spot->bridge = spot->sidewalk = false;
    spot->border = NO_BORDER;
    spot->shadow = false;
    spot->shore = NO_BORDER;
    spot->wet = 0.0f;
    spot->seawall = false;
    spot->beach = 0.0f;
    spot->shore_along = 0.0f;
    spot->district = 0;
    spot->strip.path = NULL;
    spot->wall = -NO_BORDER;
}

/* What there is but for buildings and roads; planks: with the piers. */
static void find_ground(PC_SPOT *spot, const PC_LEVEL *level,
                        const PC_ROAD_NETWORK *network, float x, float y,
                        bool planks)
{
    if (level->sea) {
        _pc_find_shore(spot, network, x, y);
    } else {
        spot->surface = PC_SURFACE_PAVING;
    }
    take_cover(spot, level, network, x, y, planks);
}

bool _pc_is_water(const PC_LEVEL *level, const PC_ROAD_NETWORK *network,
                  float x, float y)
{
    PC_SPOT spot;

    clear_spot(&spot);
    find_ground(&spot, level, network, x, y, true);

    return spot.shore <= 0.0f;
}

/* True on the water where a bridge comes between it and the sun. */
static bool is_under_bridge(const PC_SPOT *spot,
                            const PC_ROAD_NETWORK *network, float x, float y)
{
    PC_ROAD_HIT road;

    if (network->bare || spot->shore > 0.0f ||
        spot->road.edge > PC_RAIL_WIDTH + 1.4143f * BRIDGE_SHADOW) {
        return false;
    }
    pc_find_road(&road, network, x - BRIDGE_SHADOW, y - BRIDGE_SHADOW);

    return road.bridge != NULL && road.edge < PC_RAIL_WIDTH;
}

static void finish_ground(PC_SPOT *spot, const PC_LEVEL *level,
                          const PC_ROAD_NETWORK *network, float x, float y)
{
    if (level->sea) {
        _pc_find_wall(spot, network, x, y);
        spot->shadow = spot->shadow || is_under_bridge(spot, network, x, y);
    }
    spot->paved = spot->surface == PC_SURFACE_PAVING && spot->shore > 0.0f;
}

void _pc_get_under(PC_SPOT *spot, const PC_LEVEL *level,
                   const PC_ROAD_NETWORK *network, float x, float y)
{
    clear_spot(spot);
    spot->building = NULL;
    spot->road = (PC_ROAD_HIT){0};
    spot->road.edge = spot->road.other = NO_BORDER;
    spot->shadow = find_building(level, x, y, PC_SHADOW) != NULL;
    find_ground(spot, level, network, x, y, false);
    finish_ground(spot, level, network, x, y);
}

void _pc_get_coast(PC_SPOT *spot, const PC_ROAD_NETWORK *network, float x,
                   float y)
{
    clear_spot(spot);
    _pc_find_shore(spot, network, x, y);
}

/*
 * Out of the city a road has no pavement of its own: what is green beside it is
 * paved, so that nobody walks on the verge or on the road.
 */
static void lay_sidewalk(PC_SPOT *spot)
{
    if (spot->road.edge >= PC_SIDEWALK ||
        (spot->surface != PC_SURFACE_GRASS &&
         spot->surface != PC_SURFACE_MEADOW)) {
        return;
    }
    spot->sidewalk = true;
    spot->surface = PC_SURFACE_PAVING;
    spot->terrain = pc_surfaces[PC_SURFACE_PAVING].terrain;
    spot->border = NO_BORDER; /* no stone of a square */
}

/* What is at the point, bridges and piers too. */
static void find_spot(PC_SPOT *spot, const PC_LEVEL *level,
                      const PC_ROAD_NETWORK *network, float x, float y)
{
    clear_spot(spot);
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
            spot->surface = PC_SURFACE_GRASS;
            spot->border = depth; /* stone all around, also at its ends */
            if (depth >= PC_MEDIAN_HALF - spot->road.offset) { /* a side */
                spot->inward[0] = -spot->road.away[0];
                spot->inward[1] = -spot->road.away[1];
            }
            return;
        }
        spot->bridge = spot->road.bridge != NULL && spot->road.roads == 1;
    } else {
        spot->bridge = _pc_is_rail(&spot->road);
    }
    if (spot->bridge) {
        spot->surface = PC_SURFACE_CONCRETE;
    }
    if (spot->bridge || spot->road.roads > 0) {
        return;
    }
    find_ground(spot, level, network, x, y, true);
    lay_sidewalk(spot);
    finish_ground(spot, level, network, x, y);
}

void pc_get_level_spot(PC_SPOT *spot, const PC_LEVEL *level,
                       const PC_ROAD_NETWORK *network, float x, float y)
{
    find_spot(spot, level, network, x, y);
    /* Beside a bridge too: nothing of it is painted on the water. */
    if (network->bare && level->sea && spot->building == NULL &&
        (_pc_is_deck(spot) || spot->road.bridge != NULL)) {
        PC_SPOT under;

        _pc_get_under(&under, level, network, x, y);
        if (under.shore <= under.beach) {
            *spot = under;
        }
    }
}
