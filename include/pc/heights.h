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

/*
 * A cell that the land's edge runs through has a finer grid, so that the edge
 * is drawn, and stops a vehicle, where the baked picture has it.
 */
#define PC_FINE 4 /* parts of a cell, each way */
#define PC_FINE_STEP (PC_HEIGHT_CELL / PC_FINE)
#define PC_MAX_FINE_CELLS 4096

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

/* The land's edge in a cell. Cells that touch agree on what they share. */
typedef struct PC_FINE_CELL {
    float inland[PC_FINE + 1][PC_FINE + 1]; /* > 0: land */
    /*
     * Where it crosses the grid's lines, found in the level, in 255ths of a
     * step from the west and from the north; only between land and no land.
     */
    uint8_t across[PC_FINE + 1][PC_FINE], down[PC_FINE][PC_FINE + 1];
    uint16_t sand; /* a bit per part, by rows: its coast is no sea wall */
} PC_FINE_CELL;

#define PC_FLAT_SOLID 1 /* and nothing passes under it */
#define PC_FLAT_SPAN 2  /* only a clear span: what is low goes on below */

typedef struct PC_HEIGHTS {
    float drop; /* from the land to the sea; 0 and nothing has a height */
    int ramp_count;
    PC_RAMP ramps[PC_MAX_RAMPS];
    PC_COAST nodes[PC_HEIGHT_NODES]; /* at the cells' corners, under a deck */
    /*
     * PC_FLAT_* of the cells with a pier or a bridge: for what stands on them
     * all of the cell is at the land's height.
     */
    uint8_t flat[PC_HEIGHT_SIDE * PC_HEIGHT_SIDE];
    int fine_count;
    uint16_t fine_at[PC_HEIGHT_SIDE * PC_HEIGHT_SIDE]; /* 0, or index + 1 */
    PC_FINE_CELL fine[PC_MAX_FINE_CELLS];
} PC_HEIGHTS;

/* False if the coast is too long for it. */
bool pc_fill_heights(PC_HEIGHTS *h, const PC_LEVEL *level,
                     const PC_ROAD_NETWORK *network);

/* A cell's corners, clockwise from the north west; past the field, open sea. */
void pc_get_height_cell(const PC_HEIGHTS *h, int column, int row,
                        PC_COAST corners[4]);
/* The same under the piers and bridges: what the ground is drawn from. */
void pc_get_bare_cell(const PC_HEIGHTS *h, int column, int row,
                      PC_COAST corners[4]);

/* NULL if the land's edge does not run through the cell. */
const PC_FINE_CELL *pc_find_fine_cell(const PC_HEIGHTS *h, int column,
                                      int row);

/* A part of the land in a cell: up to 6 corners. */
typedef struct PC_LAND_PIECE {
    PC_VEC2 points[6];
    int count;
} PC_LAND_PIECE;

/* A straight piece of its edge, with the land on its right. */
typedef struct PC_LAND_EDGE {
    PC_VEC2 from, to;
    bool sand; /* over a beach; else a sea wall */
} PC_LAND_EDGE;

typedef struct PC_LAND_CUT {
    int piece_count, edge_count;
    PC_LAND_PIECE pieces[PC_FINE * PC_FINE];
    PC_LAND_EDGE edges[2 * PC_FINE * PC_FINE];
} PC_LAND_CUT;

/* land_cut.c: the land in a cell that has a fine one. */
void pc_cut_land(PC_LAND_CUT *cut, const PC_FINE_CELL *fine, int column,
                 int row);

/* The height of the coast itself, without ramps. */
float pc_get_coast_height(const PC_HEIGHTS *h, const PC_COAST *coast);

/* The ramp under a point, and how far down it, 0 to 1; else NULL. */
const PC_RAMP *pc_find_ramp(const PC_HEIGHTS *h, float x, float y,
                            float *along);

/* The height of what one stands on. */
float pc_get_height(const PC_HEIGHTS *h, float x, float y);

/* The same for what is down on the sea or the sand: under the clear spans. */
float pc_get_height_below(const PC_HEIGHTS *h, float x, float y);
/* True in a cell with a pier or a bridge: the water beside it counts as high. */
bool pc_has_deck(const PC_HEIGHTS *h, float x, float y);
/* True in a cell with a clear span, where those two may differ. */
bool pc_has_span(const PC_HEIGHTS *h, float x, float y);

/*
 * Downhill, as long as the rise over the run; 0, 0 on level ground. below: of
 * what is under a clear span.
 */
void pc_get_slope(const PC_HEIGHTS *h, float x, float y, bool below,
                  PC_VEC2 downhill);

#endif
