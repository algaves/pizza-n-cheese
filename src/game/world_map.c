#include "pc/world.h"

#include "world_internal.h"

#define MAP_ORIGIN (-PC_MAP_SIDE / 2 * PC_TILE_SIZE)
#define PATCH_SIDE 40  /* tiles (400 px), leaving streets 160 px wide */
#define PATCH_PITCH 56 /* tiles between patches; asphalt fills the gaps */

/*
 * One square patch of each terrain around the start, at (column, row) patch
 * steps from the center. The center and the north east one stay asphalt.
 */
void _pc_init_tiles(uint8_t *tiles)
{
    static const struct {
        int column, row;
        PC_TERRAIN_TYPE type;
    } patches[] = {
        {1, 0, PC_TERRAIN_DIRT},   {1, 1, PC_TERRAIN_GRAVEL},
        {0, 1, PC_TERRAIN_GRASS},  {-1, 1, PC_TERRAIN_SAND},
        {-1, 0, PC_TERRAIN_MUD},   {-1, -1, PC_TERRAIN_WATER},
        {0, -1, PC_TERRAIN_ICE},
    };
    const int first = (PC_MAP_SIDE - PATCH_SIDE) / 2;
    int i, column, row;

    for (i = 0; i < PC_MAP_SIDE * PC_MAP_SIDE; i++) {
        tiles[i] = PC_TERRAIN_ASPHALT;
    }
    for (i = 0; i < (int)(sizeof(patches) / sizeof(patches[0])); i++) {
        const int left = first + patches[i].column * PATCH_PITCH;
        const int top = first + patches[i].row * PATCH_PITCH;

        for (row = top; row < top + PATCH_SIDE; row++) {
            for (column = left; column < left + PATCH_SIDE; column++) {
                tiles[row * PC_MAP_SIDE + column] = (uint8_t)patches[i].type;
            }
        }
    }
}

PC_TERRAIN_MAP pc_get_world_map(const PC_WORLD *w)
{
    const PC_TERRAIN_MAP map = {w->tiles,     PC_MAP_SIDE, PC_MAP_SIDE,
                                PC_TILE_SIZE, MAP_ORIGIN,  MAP_ORIGIN,
                                w->outside};

    return map;
}
