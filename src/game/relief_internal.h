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
/* Over a chunk's still picture, its open sea as the loop has it now. */
void _pc_draw_deep(PC_GRAPHICS *g, const PC_GROUND_PICTURE *ground,
                   int column, int row, const CELL *cell, float scale);

/* relief_light.c: what the shadows leave of the light on the coast's walls. */
void _pc_fill_wall_light(PC_DRIVE_SCENE *scene);
float _pc_get_wall_light(const uint8_t *light, float x, float y);

/* draw_mound.c: a mound of sand that leads down from the land. */
void _pc_draw_mound(PC_GRAPHICS *g, const PC_RAMP *r, const PC_TEXTURE *sand,
                    const float eye[2], const uint8_t *light);

/* draw_ramps.c: a slipway, over the sea drop below the land, seen from eye. */
void _pc_draw_ramp(PC_GRAPHICS *g, const PC_RAMP *r, float drop,
                   const float eye[2], const uint8_t *light);

#endif
