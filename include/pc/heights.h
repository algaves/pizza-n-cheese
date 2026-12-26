/*
 * Prototype of real height differences (docs/plans/elevation.md): the sea lies
 * below the land, with one slipway ramp down to it. Heights are in world
 * pixels, 0 on land and negative below. No SDL.
 */
#ifndef PC_HEIGHTS_H
#define PC_HEIGHTS_H

#include <stdbool.h>
#include <stdint.h>

#include "pc/level.h"

#define PC_HEIGHT_CELL 40.0f
#define PC_SEA_DROP 36.0f /* 4 m, from the land down to the sea */
#define PC_HEIGHT_SIDE 232 /* cells each way: the ground's 29 chunks */
#define PC_HEIGHT_ORIGIN (-PC_HEIGHT_SIDE * PC_HEIGHT_CELL / 2.0f)

/* A slipway from the top of the sea wall out into the water. */
typedef struct PC_RAMP {
    PC_VEC2 top;  /* the middle of its upper end */
    PC_VEC2 axis; /* unit, downhill */
    float length, half_width;
} PC_RAMP;

typedef struct PC_HEIGHTS {
    float drop; /* from the land to the sea; 0 and nothing has a height */
    PC_RAMP ramp;
    /* Signed distance to the shore at the cells' corners, > 0 on land */
    float shore[(PC_HEIGHT_SIDE + 1) * (PC_HEIGHT_SIDE + 1)];
    /* Cells with a pier or a bridge: all of them stay at the land's height */
    uint8_t flat[PC_HEIGHT_SIDE * PC_HEIGHT_SIDE];
} PC_HEIGHTS;

void pc_fill_heights(PC_HEIGHTS *h, const PC_LEVEL *level,
                     const PC_ROAD_NETWORK *network);

/* A cell's corners, clockwise from the north west; all > 0 past the field. */
void pc_get_height_cell(const PC_HEIGHTS *h, int column, int row,
                        float shore[4]);

/* How far down the ramp a point is, 0 to 1, or -1 off it. */
float pc_get_ramp_place(const PC_HEIGHTS *h, float x, float y);

/* The height of what one stands on. */
float pc_get_height(const PC_HEIGHTS *h, float x, float y);

#endif
