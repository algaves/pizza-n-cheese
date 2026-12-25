/*
 * Which chunks of the ground are baked, and which is next. The ground is a
 * grid of side x side cells of PC_CHUNK_PIXELS centred on the origin, of any
 * size; the pool has a slot for each cell of a window around the camera. It
 * depends only on what is asked, so the same path bakes the same cells. The
 * caller bakes and holds the pictures. No SDL.
 */
#ifndef PC_GROUND_CACHE_H
#define PC_GROUND_CACHE_H

#include <stdbool.h>

#include "pc/types.h"

#define PC_GROUND_WINDOW 9 /* cells each way, odd: past the widest view */
#define PC_GROUND_SLOTS (PC_GROUND_WINDOW * PC_GROUND_WINDOW)

typedef struct PC_GROUND_CACHE {
    int side;
    int cells[PC_GROUND_SLOTS]; /* row * side + column, or -1 */
    int baking;                 /* the cell being baked, or -1 */
    int row; /* the caller's: how much of it is done, 0 for a new one */
} PC_GROUND_CACHE;

/* What to bake for. */
typedef struct PC_GROUND_SIGHT {
    PC_VEC2 center; /* the camera's */
    PC_VEC2 ahead;  /* where it will soon be */
    float angle;    /* the world's rotation on screen, degrees */
    PC_VEC2 half;   /* half the screen's width and height, world pixels */
    float margin;   /* to be ready around them, turned any way */
} PC_GROUND_SIGHT;

void pc_init_ground_cache(PC_GROUND_CACHE *c, int side);

/* World x and y of the first cell's corner. */
float pc_get_ground_origin(const PC_GROUND_CACHE *c);

/* Where the cell's picture is; -1 if it is not baked, or no cell. */
int pc_get_ground_slot(const PC_GROUND_CACHE *c, int column, int row);

/*
 * Sets c->baking: the cell begun, or if there is none, or it was left behind,
 * the next: what is in sight, then what will be soonest on the way
 * ahead, then what is near. False if all that was asked is baked.
 */
bool pc_plan_ground(PC_GROUND_CACHE *c, const PC_GROUND_SIGHT *sight);

/*
 * Ends the cell being baked, in the same step as the plan, and returns its
 * slot. The cell that was there, if any, is outside the window.
 */
int pc_finish_ground(PC_GROUND_CACHE *c);

#endif
