#ifndef _PC_WORLD_INTERNAL_H
#define _PC_WORLD_INTERNAL_H

/* Shared by the files that make up the demo scene. */

#include <stdint.h>

#define _PC_BOULDER_LANE 200.0f /* y it patrols along */

/* Fills the PC_MAP_SIDE by PC_MAP_SIDE terrain grid of the demo. */
void _pc_init_tiles(uint8_t *tiles);

#endif
