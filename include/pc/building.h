/*
 * The types of building that a level names: their size, and the form their
 * pictures are drawn over (DESIGN.md, "Buildings"). Pixels, from the middle of
 * the footprint, x east and y south, as one that faces south. No SDL.
 */
#ifndef PC_BUILDING_H
#define PC_BUILDING_H

#include <stdbool.h>

#include "pc/color.h"
#include "pc/types.h"

/* What stands on a roof: a part of its picture, raised over plain sides. */
typedef struct PC_BUILDING_BLOCK {
    float low, high;
    bool slope;    /* instead, it rises up to the next block's outline */
    PC_COLOR side;
    int count;
    PC_VEC2 outline[24]; /* convex, along the south from west to east */
} PC_BUILDING_BLOCK;

/* The sides of a building that faces south, as seen going around it. */
typedef enum PC_BUILDING_SIDE {
    PC_SIDE_SOUTH,
    PC_SIDE_EAST,
    PC_SIDE_NORTH,
    PC_SIDE_WEST,
    PC_BUILDING_SIDES
} PC_BUILDING_SIDE;

#define PC_AWNING_DEPTH 14.0f

typedef struct PC_AWNING {
    PC_BUILDING_SIDE side;
    float middle; /* along the side, to the right as seen from its front */
    float width;
    float high, low; /* at the wall, and PC_AWNING_DEPTH out */
} PC_AWNING;

/* A type's form, for all of its colours. */
typedef struct PC_BUILDING_FORM {
    float radius;        /* of its corners */
    float overhang;      /* of the roof's edge */
    float low, high;     /* that edge */
    float ridge;         /* over the edge, or 0: a flat roof */
    float half_ridge;    /* its length each way from the middle */
    PC_AWNING awnings[4];
    int awning_count;
    const PC_BUILDING_BLOCK *blocks; /* those of all its colours come first */
    int block_count;
} PC_BUILDING_FORM;

/* A name: a type in one of its colours. */
typedef struct PC_BUILDING_LOOK {
    const char *name;
    float width, height; /* the footprint */
    int floors;
    /* Which one's pictures are drawn, stretched, while it has none: or itself. */
    int stand_in;
    const PC_BUILDING_FORM *form; /* NULL for one that is always stood in for */
    const PC_BUILDING_BLOCK *blocks;
    int block_count;
} PC_BUILDING_LOOK;

#define PC_DRAWN_LOOKS 49 /* the first ones have a form */
#define PC_BUILDING_LOOKS 49

extern const PC_BUILDING_LOOK pc_building_looks[PC_BUILDING_LOOKS];

/* NULL if there is no such name. */
const PC_BUILDING_LOOK *pc_find_building_look(const char *name);

/*
 * A set of pictures shows the building turned by 0 to 3 quarters clockwise.
 * This is the nearest to its degrees of those there are; -1 if none is.
 */
int pc_choose_building_turn(float angle, const bool there[4]);

/* The form's block, or the look's own after them. */
const PC_BUILDING_BLOCK *pc_get_building_block(const PC_BUILDING_LOOK *look,
                                               int index);

#endif
