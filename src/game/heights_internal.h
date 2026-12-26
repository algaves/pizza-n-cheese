#ifndef _PC_HEIGHTS_INTERNAL_H
#define _PC_HEIGHTS_INTERNAL_H

#include "pc/bake.h"
#include "pc/heights.h"

/*
 * heights_fine.c: gives a cell a finer grid if the land's edge runs through it.
 * Its corners must be there. False if there is no room for one more.
 */
bool _pc_refine_heights(PC_HEIGHTS *h, const PC_NEARBY *near, int column,
                        int row);

#endif
