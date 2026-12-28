/*
 * An index by place of what stands still, so that who looks for what is near
 * does not look at the whole map. Plain data, in world pixels. No SDL.
 */
#ifndef PC_CELLS_H
#define PC_CELLS_H

#include <stdint.h>

#include "pc/types.h"

#define PC_CELL_SIZE 320.0f
#define PC_CELL_SIDE 28          /* cells each way: all of the map */
#define PC_MAX_CELL_ITEMS 2048   /* as the most props */

/*
 * Each item is in one cell, that of its middle, or the nearest if it is off
 * the map: so all of them always fit.
 */
typedef struct PC_CELLS {
    float reach; /* farthest that one goes from its middle, on an axis */
    /* A cell's items are those from its first to the next one's, in order. */
    uint16_t first[PC_CELL_SIDE * PC_CELL_SIDE + 1];
    uint16_t items[PC_MAX_CELL_ITEMS];
} PC_CELLS;

/* The items are 0 to count - 1, at most PC_MAX_CELL_ITEMS. */
void pc_fill_cells(PC_CELLS *c, PC_VEC2 *middles, int count,
                   float reach);

/*
 * Writes into found, which has room for PC_MAX_CELL_ITEMS, every item that may
 * reach into the box, and some that do not. In ascending order. Returns how
 * many.
 */
int pc_find_in_cells(const PC_CELLS *c, const PC_VEC2 low, const PC_VEC2 high,
                     uint16_t *found);

#endif
