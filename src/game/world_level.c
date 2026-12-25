/* The level's terrain on the world's tile grid. */
#include "pc/world.h"

#include "world_internal.h"

void pc_apply_level(PC_WORLD *w, const PC_LEVEL *level,
                    const PC_ROAD_NETWORK *network)
{
    const PC_TERRAIN_MAP map = pc_get_world_map(w);
    PC_SPOT spot;
    int column, row;

    _pc_add_buildings(w, level);
    _pc_add_parked_bodies(w, level);
    for (row = 0; row < map.rows; row++) {
        for (column = 0; column < map.columns; column++) {
            pc_get_level_spot(&spot, level, network,
                              map.origin_x + (column + 0.5f) * map.tile_size,
                              map.origin_y + (row + 0.5f) * map.tile_size);
            w->tiles[row * map.columns + column] = (uint8_t)spot.terrain;
        }
    }
    _pc_add_traffic(w, level, network);
    _pc_add_props(w, level, network); /* clear of all the rest */
}
