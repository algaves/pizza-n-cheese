/*
 * The state and order of the crates and cones as they are drawn (DESIGN.md
 * "Crates and cones"). A picture only: nothing in the world depends on it.
 * No SDL.
 */
#ifndef PC_SOLIDS_H
#define PC_SOLIDS_H

#include <stdbool.h>

#include "pc/body.h"
#include "pc/types.h"

/* The poses of a cone that fell, and the blocks of props/cone_fall.png. */
typedef enum PC_CONE_POSE {
    PC_CONE_FALLING_28,
    PC_CONE_FALLING_56,
    PC_CONE_FALLING_84,
    PC_CONE_ROLLING,
    PC_CONE_LYING_NEAR,
    PC_CONE_LYING_FAR
} PC_CONE_POSE;

#define PC_CONE_FALL_STEPS 25 /* from standing to the ground */

typedef struct PC_CONE {
    bool fallen;
    int steps;  /* since it fell, up to PC_CONE_FALL_STEPS */
    float turn; /* from its body's angle to the way its tip lies, degrees */
    float slid; /* px gone sideways, modulo 10 */
    PC_VEC2 at; /* its body's place at the last step */
} PC_CONE;

/* Standing, where the body is. */
void pc_init_cone(PC_CONE *cone, const PC_BODY *body);
/* Once after each step of the world. */
void pc_step_cone(PC_CONE *cone, const PC_BODY *body);
/* Of a fallen one, at speed px/s and distance px from the eye. */
PC_CONE_POSE pc_get_cone_pose(const PC_CONE *cone, float speed,
                              float distance);

/* A square footprint of what stands. */
typedef struct PC_FOOTPRINT {
    PC_VEC2 at;
    float half, angle; /* px, degrees */
} PC_FOOTPRINT;

#define PC_MAX_FOOTPRINTS 8

/*
 * Writes into order the indices of the count footprints (at most
 * PC_MAX_FOOTPRINTS), each before those that cover it as seen from eye.
 */
void pc_sort_footprints(const PC_FOOTPRINT *footprints, int count,
                        const PC_VEC2 eye, int *order);

#endif
