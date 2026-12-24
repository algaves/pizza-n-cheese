/* Which picture each map cell gets. Only looks: the terrain stays as it is. */
#include "drive_scene_internal.h"

#define ROAD_REACH 3 /* tiles from a patch to the middle of a street */

static bool is_ground(const PC_TERRAIN_MAP *map, int column, int row)
{
    return column >= 0 && row >= 0 && column < map->columns &&
           row < map->rows &&
           map->tiles[row * map->columns + column] != PC_TERRAIN_ASPHALT;
}

/* Tiles to the nearest non-asphalt cell that way, or 0 if not within reach. */
static int reach(const PC_TERRAIN_MAP *map, int column, int row, int dx,
                 int dy)
{
    int k;

    for (k = 1; k <= ROAD_REACH; k++) {
        if (is_ground(map, column + k * dx, row + k * dy)) {
            return k;
        }
    }
    return 0;
}

/* The same value for a cell every time, also for negative ones. */
static unsigned hash_cell(int column, int row)
{
    unsigned h = (unsigned)column * 73856093u ^ (unsigned)row * 19349663u;

    h ^= h >> 13;
    h *= 0x5bd1e995u;

    return h ^ (h >> 15);
}

/* A street around every patch: a curb ring, then lines on the road. */
static int street_tile(const PC_TERRAIN_MAP *map, int column, int row)
{
    const int n = reach(map, column, row, 0, -1);
    const int s = reach(map, column, row, 0, 1);
    const int w = reach(map, column, row, -1, 0);
    const int e = reach(map, column, row, 1, 0);
    const unsigned h = hash_cell(column, row);

    /* The curb's name says where the road is: away from the patch. */
    if (s == 1) {
        return _PC_TILE_CURB_N;
    }
    if (w == 1) {
        return _PC_TILE_CURB_E;
    }
    if (n == 1) {
        return _PC_TILE_CURB_S;
    }
    if (e == 1) {
        return _PC_TILE_CURB_W;
    }
    if (is_ground(map, column - 1, row + 1)) {
        return _PC_TILE_CURB_OUTER_NE;
    }
    if (is_ground(map, column + 1, row + 1)) {
        return _PC_TILE_CURB_OUTER_NW;
    }
    if (is_ground(map, column - 1, row - 1)) {
        return _PC_TILE_CURB_OUTER_SE;
    }
    if (is_ground(map, column + 1, row - 1)) {
        return _PC_TILE_CURB_OUTER_SW;
    }

    /* Lines stop where two streets cross. */
    if ((n || s) && !(w || e)) {
        if (n == 2) {
            return _PC_TILE_EDGE_N;
        }
        if (s == 2) {
            return _PC_TILE_EDGE_S;
        }
        return _PC_TILE_LANE_H;
    }
    if ((w || e) && !(n || s)) {
        if (w == 2) {
            return _PC_TILE_EDGE_W;
        }
        if (e == 2) {
            return _PC_TILE_EDGE_E;
        }
        return _PC_TILE_LANE_V;
    }

    /* One open asphalt tile in ten has a stain, a crack or a repair. */
    return h % 10 ? _PC_TILE_ASPHALT : _PC_TILE_ASPHALT + 1 + (h >> 8) % 3;
}

int _pc_get_ground_tile(const PC_TERRAIN_MAP *map, int column, int row)
{
    /* The first picture and how many there are, by terrain. */
    static const struct {
        uint8_t first, count;
    } art[PC_TERRAIN_COUNT] = {
        [PC_TERRAIN_DIRT] = {_PC_TILE_DIRT, 2},
        [PC_TERRAIN_GRAVEL] = {_PC_TILE_GRAVEL, 2},
        [PC_TERRAIN_GRASS] = {_PC_TILE_GRASS, 4},
        [PC_TERRAIN_SAND] = {_PC_TILE_SAND, 2},
        [PC_TERRAIN_MUD] = {_PC_TILE_MUD, 2},
        [PC_TERRAIN_WATER] = {_PC_TILE_WATER, 2},
        [PC_TERRAIN_ICE] = {_PC_TILE_ICE, 2},
    };
    int type;

    if (!is_ground(map, column, row)) {
        return street_tile(map, column, row);
    }
    type = map->tiles[row * map->columns + column];
    if (type >= PC_TERRAIN_COUNT) {
        return _PC_TILE_ASPHALT;
    }
    return art[type].first + hash_cell(column, row) % art[type].count;
}
