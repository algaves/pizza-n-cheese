#ifndef _PC_RELIEF_INTERNAL_H
#define _PC_RELIEF_INTERNAL_H

#include "drive_scene_internal.h"

/* A cell of the ground: its place in a texture that may hold others too. */
typedef struct CELL {
    const PC_TEXTURE *texture;
    float x, y;  /* its corner in the world */
    float u, v;  /* and in the texture */
    float size;  /* its side, of the texture's */
    float texel; /* world pixels */
} CELL;

/* draw_terrain.c */
CELL _pc_find_cell(const PC_GROUND_PICTURE *ground, int column, int row);
void _pc_draw_ground_cell(PC_GRAPHICS *g, const CELL *cell, float scale);

#endif
