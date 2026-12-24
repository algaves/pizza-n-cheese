/* Demo scene, grown from pycarphysics (examples/demo_0.py). No SDL. */
#ifndef PC_WORLD_H
#define PC_WORLD_H

#include <stdint.h>

#include "pc/body.h"
#include "pc/camera.h"
#include "pc/controls.h"
#include "pc/handling.h"
#include "pc/level.h"
#include "pc/terrain.h"
#include "pc/vehicle.h"

#define PC_MAP_SIDE 224       /* tiles per row and per column */
#define PC_TILE_SIZE 10.0f    /* pixels */

/* Indices into PC_WORLD.bodies. The car is not one of them. */
typedef enum PC_WORLD_BODY {
    PC_WORLD_WALL, /* kinematic, spins */
    PC_WORLD_CONE, /* first of PC_WORLD_CONES */
    PC_WORLD_CRATE = PC_WORLD_CONE + 4,
    PC_WORLD_HEAVY_CRATE,
    PC_WORLD_BOULDER, /* patrols back and forth */
    PC_WORLD_BODY_COUNT
} PC_WORLD_BODY;

#define PC_WORLD_CONES (PC_WORLD_CRATE - PC_WORLD_CONE)

/* Plain data: a copy is a complete, independent world. */
typedef struct PC_WORLD {
    PC_VEHICLE car;
    PC_HANDLING handling;
    PC_BODY bodies[PC_WORLD_BODY_COUNT];
    /* Static; only those near something that moves reach the solver. */
    int building_count;
    PC_BODY buildings[PC_MAX_BUILDINGS];
    int parked_count;
    PC_BODY parked[PC_MAX_PARKED];
    float patrol;      /* the boulder's direction along x, 1 or -1 */
    PC_POLYGON sensor; /* follows the car and detects what is ahead */
    bool sensor_hit;
    PC_CAMERA view;
    uint8_t tiles[PC_MAP_SIDE * PC_MAP_SIDE]; /* PC_TERRAIN_TYPE */
} PC_WORLD;

void pc_init_world(PC_WORLD *w);

/*
 * Replaces the terrain with the level's: each tile gets what
 * pc_get_level_spot gives at its center, and adds its buildings' and parked vehicles' bodies.
 */
void pc_apply_level(PC_WORLD *w, const PC_LEVEL *level,
                    const PC_ROAD_NETWORK *network);

/* Advances one fixed step of PC_STEP_MS. */
void pc_step_world(PC_WORLD *w, const PC_CONTROLS *input);

/* The terrain of the world. It points into w, so do not keep it past w. */
PC_TERRAIN_MAP pc_get_world_map(const PC_WORLD *w);

#endif
