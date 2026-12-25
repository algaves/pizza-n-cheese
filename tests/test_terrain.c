#include "pc/terrain.h"

#include "check.h"

/* 3 columns x 2 rows, row by row */
static const uint8_t tiles[] = {
    PC_TERRAIN_SAND, PC_TERRAIN_MUD, PC_TERRAIN_ICE,
    PC_TERRAIN_WATER, PC_TERRAIN_GRASS, PC_TERRAIN_ASPHALT,
};

int main(void)
{
    PC_TERRAIN_MAP map = {tiles, 3, 2, 10.0f, 0.0f, 0.0f,
                          PC_TERRAIN_ASPHALT};

    /* tile edges: each tile starts at its low corner */
    CHECK(pc_get_terrain_at(&map, 0.0f, 0.0f) == PC_TERRAIN_SAND);
    CHECK(pc_get_terrain_at(&map, 9.9f, 9.9f) == PC_TERRAIN_SAND);
    CHECK(pc_get_terrain_at(&map, 10.0f, 0.0f) == PC_TERRAIN_MUD);
    CHECK(pc_get_terrain_at(&map, 0.0f, 10.0f) == PC_TERRAIN_WATER);
    CHECK(pc_get_terrain_at(&map, 25.0f, 0.0f) == PC_TERRAIN_ICE);

    /* negative coordinates: floor, not truncation, so -0.5 is tile -1 */
    CHECK(pc_get_terrain_at(&map, -0.5f, 0.5f) == PC_TERRAIN_ASPHALT);
    CHECK(pc_get_terrain_at(&map, 0.5f, -0.5f) == PC_TERRAIN_ASPHALT);

    /* non-zero origin: the first tile's corner is at (-20, 5) */
    PC_TERRAIN_MAP shifted = {tiles, 3, 2, 10.0f, -20.0f, 5.0f,
                          PC_TERRAIN_ASPHALT};
    CHECK(pc_get_terrain_at(&shifted, -20.0f, 5.0f) == PC_TERRAIN_SAND);
    CHECK(pc_get_terrain_at(&shifted, -10.5f, 14.9f) == PC_TERRAIN_SAND);
    CHECK(pc_get_terrain_at(&shifted, -9.9f, 5.0f) == PC_TERRAIN_MUD);
    CHECK(pc_get_terrain_at(&shifted, -20.0f, 4.9f) == PC_TERRAIN_ASPHALT);
    CHECK(pc_get_terrain_at(&shifted, -20.1f, 5.0f) == PC_TERRAIN_ASPHALT);

    /* out of bounds: past the last column or row, and far away */
    CHECK(pc_get_terrain_at(&map, 30.0f, 0.0f) == PC_TERRAIN_ASPHALT);
    CHECK(pc_get_terrain_at(&map, 0.0f, 20.0f) == PC_TERRAIN_ASPHALT);
    CHECK(pc_get_terrain_at(&map, 1e9f, -1e9f) == PC_TERRAIN_ASPHALT);

    /* NULL map and NULL tiles */
    CHECK(pc_get_terrain_at(NULL, 0.0f, 0.0f) == PC_TERRAIN_ASPHALT);
    PC_TERRAIN_MAP empty = {NULL, 3, 2, 10.0f, 0.0f, 0.0f,
                          PC_TERRAIN_ASPHALT};
    CHECK(pc_get_terrain_at(&empty, 0.0f, 0.0f) == PC_TERRAIN_ASPHALT);

    /* unknown stored type gives asphalt */
    uint8_t unknown_tiles[] = {200};
    PC_TERRAIN_MAP unknown = {unknown_tiles, 1, 1, 10.0f, 0.0f, 0.0f,
                          PC_TERRAIN_ASPHALT};
    CHECK(pc_get_terrain_at(&unknown, 1.0f, 1.0f) == PC_TERRAIN_ASPHALT);
    CHECK(pc_get_terrain((PC_TERRAIN_TYPE)PC_TERRAIN_COUNT) ==
          pc_get_terrain(PC_TERRAIN_ASPHALT));

    /* table values, spot checks */
    CHECK(pc_get_terrain(PC_TERRAIN_ASPHALT)->grip == 1.0f);
    CHECK(pc_get_terrain(PC_TERRAIN_SAND)->drag == 2.0f);
    CHECK(pc_get_terrain(PC_TERRAIN_WATER)->drag == 10.0f);
    CHECK(pc_get_terrain(PC_TERRAIN_MUD)->damping == 0.5f);
    CLOSE(pc_get_terrain(PC_TERRAIN_ICE)->grip, 0.12, 1e-6);
    CLOSE(pc_get_terrain(PC_TERRAIN_WATER)->damping, 1.5, 1e-6);

    return report();
}
