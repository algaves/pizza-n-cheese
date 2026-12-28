/* Ground types and the tile map that places them. */
#ifndef PC_TERRAIN_H
#define PC_TERRAIN_H

#include <stdint.h>

#include "pc/types.h"

typedef enum PC_TERRAIN_TYPE {
    PC_TERRAIN_ASPHALT, /* the identity: the car drives as with no map */
    PC_TERRAIN_DIRT,
    PC_TERRAIN_GRAVEL,
    PC_TERRAIN_GRASS,
    PC_TERRAIN_SAND,
    PC_TERRAIN_MUD,
    PC_TERRAIN_WATER, /* shallow */
    PC_TERRAIN_ICE,
    PC_TERRAIN_SEA, /* deep: vehicles sink */
    PC_TERRAIN_COUNT
} PC_TERRAIN_TYPE;

struct PC_TERRAIN {
    /* Effect on the car's tires */
    float grip;      /* scales tire friction */
    float stiffness; /* scales cornering stiffness */
    float rolling;   /* extra rolling resistance, times the weight */
    float drag;      /* extra drag, N per (m/s)^2 */
    /* Effect on loose bodies */
    float slide;     /* Coulomb coefficient against the ground */
    float damping;   /* 1/s, viscous slowing; 0 on asphalt */
};

/* A grid of PC_TERRAIN_TYPE values, row by row, in world pixels. */
struct PC_TERRAIN_MAP {
    const uint8_t *tiles; /* columns * rows entries, not owned */
    int columns;
    int rows;
    float tile_size;      /* pixels */
    float origin_x;       /* pixel position of the first tile's corner */
    float origin_y;
    PC_TERRAIN_TYPE outside; /* what there is past the grid */
};

/* Unknown types give asphalt. */
const PC_TERRAIN *pc_get_terrain(PC_TERRAIN_TYPE type);

/* map->outside past the grid; asphalt when map is NULL. */
PC_TERRAIN_TYPE pc_get_terrain_at(const PC_TERRAIN_MAP *map, float x, float y);

#endif
