/*
 * Prototype of real height differences (docs/plans/elevation.md). The land is
 * at 0 and the sea PC_SEA_DROP below. A coast without a beach is a sea wall of
 * that height. A beach has a wall where its sand begins, and the sand then
 * falls gently to the water, so that a vehicle can drive on it. Ramps lead
 * down. Heights are in world pixels, negative below the land. No SDL.
 */
#ifndef PC_HEIGHTS_H
#define PC_HEIGHTS_H

#include <stdbool.h>
#include <stdint.h>

#include "pc/level.h"

#define PC_SEA_DROP 36.0f /* 4 m */
/* The sand's slope, which on sand a vehicle still climbs, and at most */
#define PC_SAND_SLOPE 0.08f
#define PC_SAND_FALL 12.0f /* how far it falls */

#define PC_HEIGHT_CELL 40.0f
#define PC_HEIGHT_SIDE 232 /* cells each way: the ground's 29 chunks */
#define PC_HEIGHT_ORIGIN (-PC_HEIGHT_SIDE * PC_HEIGHT_CELL / 2.0f)
#define PC_HEIGHT_NODES ((PC_HEIGHT_SIDE + 1) * (PC_HEIGHT_SIDE + 1))

typedef struct PC_RAMP {
    PC_VEC2 top;  /* the middle of its upper end, on the land */
    PC_VEC2 axis; /* unit, downhill */
    float length, half_width;
    float fall; /* to what is at its lower end */
    bool sand;  /* a mound */
} PC_RAMP;

/* The coast at a point: > 0 inland of the waterline and of the sand. */
typedef struct PC_COAST {
    float shore, inland;
    float beach; /* how deep the sand is, or 0 */
} PC_COAST;

typedef struct PC_HEIGHTS {
    float drop; /* from the land to the sea; 0 and nothing has a height */
    int ramp_count;
    PC_RAMP ramps[PC_MAX_RAMPS];
    PC_COAST nodes[PC_HEIGHT_NODES]; /* at the cells' corners, under a deck */
    /*
     * Cells with a pier or a bridge: for what stands on them all of the cell
     * is at the land's height.
     */
    uint8_t flat[PC_HEIGHT_SIDE * PC_HEIGHT_SIDE];
} PC_HEIGHTS;

void pc_fill_heights(PC_HEIGHTS *h, const PC_LEVEL *level,
                     const PC_ROAD_NETWORK *network);

/* A cell's corners, clockwise from the north west; past the field, open sea. */
void pc_get_height_cell(const PC_HEIGHTS *h, int column, int row,
                        PC_COAST corners[4]);
/* The same under the piers and bridges: what the ground is drawn from. */
void pc_get_bare_cell(const PC_HEIGHTS *h, int column, int row,
                      PC_COAST corners[4]);

/* The height of the coast itself, without ramps. */
float pc_get_coast_height(const PC_HEIGHTS *h, const PC_COAST *coast);

/* The ramp under a point, and how far down it, 0 to 1; else NULL. */
const PC_RAMP *pc_find_ramp(const PC_HEIGHTS *h, float x, float y,
                            float *along);

/* The height of what one stands on. */
float pc_get_height(const PC_HEIGHTS *h, float x, float y);

/* Downhill, as long as the rise over the run; 0, 0 on level ground. */
void pc_get_slope(const PC_HEIGHTS *h, float x, float y, PC_VEC2 downhill);

#endif
