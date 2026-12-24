#ifndef _PC_WORLD_INTERNAL_H
#define _PC_WORLD_INTERNAL_H

/* Shared by the files that make up the demo scene. */

#include <stdint.h>

#include "pc/world.h"


#define _PC_BOULDER_LANE 200.0f /* y it patrols along */

void _pc_add_parked_bodies(PC_WORLD *w, const PC_LEVEL *level);
void _pc_add_buildings(PC_WORLD *w, const PC_LEVEL *level);

/*
 * Copies to out, which holds PC_MAX_BUILDINGS, those that one of the bodies
 * may be touching. Returns how many.
 */
int _pc_find_near_buildings(const PC_WORLD *w, const PC_BODY *bodies,
                            int count, PC_BODY *out);

/* Fills the PC_MAP_SIDE by PC_MAP_SIDE terrain grid of the demo. */
void _pc_init_tiles(uint8_t *tiles);

#endif
