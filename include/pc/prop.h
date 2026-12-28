/*
 * Trees and street lamps. A table, not nodes or bodies: there may be many, and
 * only those near something matter. World pixels, y down. No SDL.
 */
#ifndef PC_PROP_H
#define PC_PROP_H

#include <stdbool.h>
#include <stdint.h>

#include "pc/types.h"

typedef enum PC_PROP_KIND {
    PC_PROP_BASIL,
    PC_PROP_FIR,
    PC_PROP_PALM,
    PC_PROP_LAMP,        /* on a curb */
    PC_PROP_LAMP_DOUBLE, /* on a median */
    PC_PROP_KINDS,
    /*
     * A level may have these too, but PC_WORLD.props does not: the port's are
     * in PC_WORLD.boats, and parasols have no picture yet.
     */
    PC_PROP_PARASOL = PC_PROP_KINDS,
    PC_PROP_BOAT,
    PC_PROP_SHIP,
    PC_PROP_CRANE,
    PC_LEVEL_PROP_KINDS
} PC_PROP_KIND;

#define PC_TREE_KINDS 3  /* the first ones; they and the lamps are solid */
#define PC_TREE_SHAPES 4 /* pictures of each tree */
#define PC_MAX_PROPS 2048

typedef struct PC_PROP {
    PC_VEC2 foot;
    float angle;   /* degrees clockwise from east: a lamp's road is on its left */
    uint8_t kind;  /* PC_PROP_KIND */
    uint8_t shape; /* a tree's, below PC_TREE_SHAPES */
} PC_PROP;

typedef struct PC_PROPS {
    int count;
    int on_road; /* of the level's own, left out because they stand on one */
    PC_PROP items[PC_MAX_PROPS];
} PC_PROPS;

static inline bool pc_is_tree(int kind)
{
    return kind < PC_TREE_KINDS;
}

#endif
