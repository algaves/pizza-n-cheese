/*
 * What lies on the streets for the player to drive over. Only he takes them,
 * and each comes back after a while. World pixels, y down. No SDL.
 */
#ifndef PC_ITEM_H
#define PC_ITEM_H

#include "pc/types.h"

typedef enum PC_ITEM_KIND {
    PC_ITEM_FUEL,   /* half a tank */
    PC_ITEM_WRENCH, /* half of the damage that a part can have, off each */
    PC_ITEM_HELM,   /* the van sails for PC_SAIL_STEPS */
    PC_ITEM_KINDS
} PC_ITEM_KIND;

#define PC_MAX_ITEMS 64
#define PC_SAIL_STEPS 7200 /* one minute */

typedef struct PC_ITEM {
    PC_VEC2 at; /* its middle, on the land */
    int kind;   /* PC_ITEM_KIND */
    int wait;   /* steps until it is there again; 0 while it is */
} PC_ITEM;

#endif
