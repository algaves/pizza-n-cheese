/* The picture chosen for each cell around a 3x3 patch of grass. */
#include "check.h"
#include "drive_scene_internal.h"

#define SIDE 11

int main(void)
{
    static uint8_t tiles[SIDE * SIDE]; /* asphalt */
    const PC_TERRAIN_MAP map = {tiles, SIDE, SIDE, 40.0f, 0.0f, 0.0f};
    int column, row, tile;

    for (row = 4; row <= 6; row++) {
        for (column = 4; column <= 6; column++) {
            tiles[row * SIDE + column] = PC_TERRAIN_GRASS;
        }
    }

    tile = _pc_get_ground_tile(&map, 5, 5);
    CHECK(tile >= _PC_TILE_GRASS && tile < _PC_TILE_GRASS + 4);
    CHECK(_pc_get_ground_tile(&map, 5, 3) == _PC_TILE_CURB_N);
    CHECK(_pc_get_ground_tile(&map, 7, 5) == _PC_TILE_CURB_E);
    CHECK(_pc_get_ground_tile(&map, 5, 7) == _PC_TILE_CURB_S);
    CHECK(_pc_get_ground_tile(&map, 3, 5) == _PC_TILE_CURB_W);
    CHECK(_pc_get_ground_tile(&map, 3, 3) == _PC_TILE_CURB_OUTER_NW);
    CHECK(_pc_get_ground_tile(&map, 7, 3) == _PC_TILE_CURB_OUTER_NE);
    CHECK(_pc_get_ground_tile(&map, 3, 7) == _PC_TILE_CURB_OUTER_SW);
    CHECK(_pc_get_ground_tile(&map, 7, 7) == _PC_TILE_CURB_OUTER_SE);
    /* North of the patch: the yellow line beside the curb, then the lane. */
    CHECK(_pc_get_ground_tile(&map, 5, 2) == _PC_TILE_EDGE_S);
    CHECK(_pc_get_ground_tile(&map, 5, 1) == _PC_TILE_LANE_H);
    CHECK(_pc_get_ground_tile(&map, 2, 5) == _PC_TILE_EDGE_E);
    CHECK(_pc_get_ground_tile(&map, 9, 5) == _PC_TILE_LANE_V);
    /* Far from any patch, and outside the map: plain or marked asphalt. */
    CHECK(_pc_get_ground_tile(&map, 0, 0) < _PC_TILE_EDGE_N);
    CHECK(_pc_get_ground_tile(&map, -40, -7) < _PC_TILE_EDGE_N);

    return report();
}
