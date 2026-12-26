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

/*
 * draw_decks.c: a chunk's bridges and piers, or their shadow on the water. A
 * clear span is see-through over the player who passes under it.
 */
void _pc_draw_deck(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, int column,
                   int row, const CELL *cell, float scale, bool shadow,
                   const PC_POSE *player);
/*
 * Those of a chunk's PC_SEA_SQUARES x PC_SEA_SQUARES squares whose bits are
 * set, from a chunk's texture, moved by (off, off) in the world. Each run of
 * them goes lap past its sides.
 */
void _pc_draw_squares(PC_GRAPHICS *g, const PC_TEXTURE *texture,
                      const CELL *cell, uint64_t squares, float scale,
                      float off, float lap, PC_COLOR color);

/* What draws the land's edge needs to know of the frame. */
typedef struct _PC_COAST_VIEW {
    PC_GRAPHICS *g;
    const PC_HEIGHTS *h;
    const uint8_t *light; /* on the walls */
    float eye[2];
} _PC_COAST_VIEW;

/* draw_seawalls.c: a cell's walls, or their stone tops. */
void _pc_draw_coast_edges(const _PC_COAST_VIEW *v, const PC_LAND_CUT *cut,
                          bool tops);

/* relief_light.c: what the shadows leave of the light on the coast's walls. */
void _pc_fill_wall_light(PC_DRIVE_SCENE *scene);

/* The posts of the piers and bridges: found once (place_posts.c), */
#define _PC_POST_HALF 6.0f /* half its width */
void _pc_place_posts(PC_DRIVE_SCENE *scene);
/* and drawn under them, and the wooden ones' heads over them. */
void _pc_draw_posts(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, float cx,
                    float cy, float radius, const float eye[2], bool heads);
float _pc_get_wall_light(const uint8_t *light, float x, float y);

/* draw_mound.c: a mound of sand that leads down from the land. */
void _pc_draw_mound(PC_GRAPHICS *g, const PC_RAMP *r, const PC_TEXTURE *sand,
                    const float eye[2], const uint8_t *light);

/* draw_ramps.c: a slipway, over the sea drop below the land, seen from eye. */
void _pc_draw_ramp(PC_GRAPHICS *g, const PC_RAMP *r, float drop,
                   const float eye[2], const uint8_t *light);

#endif
