#ifndef _PC_DRAW_BUILDING_INTERNAL_H
#define _PC_DRAW_BUILDING_INTERNAL_H

/* Shared by the files that draw a building with volume. */

#include "drive_scene_internal.h"

/*
 * A building with a look as it is drawn: in its own pixels, from its middle, as
 * if it faced south, with the eye turned into them. So a turned set of pictures
 * is only a matter of which part of them goes where.
 */
typedef struct _PC_SOLID {
    const PC_BUILDING_LOOK *look; /* what it is drawn as */
    const PC_BUILDING_ART *art;
    int quarters;       /* clockwise, that the pictures show it turned */
    PC_VEC2 middle;     /* in the world */
    float c, s;         /* of its turn, clockwise */
    float stretch[3];   /* to the size of what it stands for */
    PC_VEC2 eye;        /* turned and stretched back */
    float zoom;         /* screen pixels per world pixel */
} _PC_SOLID;

/* A point of it, height over the ground, as seen in the world. */
void _pc_place_point(const _PC_SOLID *solid, float x, float y, float height,
                     float *out_x, float *out_y);

/* u and v from 0 to 1, kept half a texel inside the texture. */
void _pc_place_vertex(const _PC_SOLID *solid, PC_VERTEX *v, float x, float y,
                      float height, const PC_TEXTURE *texture, float u,
                      float w);

/* Four vertices around. */
void _pc_draw_quad(PC_GRAPHICS *g, const PC_TEXTURE *texture,
                   const PC_VERTEX v[4]);

/*
 * Which of count copies, each half of the one before, has enough for wanted
 * texels in a pixel; the first has density.
 */
int _pc_choose_copy(float density, float wanted, int count);

/*
 * Each side's way, (x, y), to the right as seen from its front; (-y, x) points
 * out of it.
 */
extern const float _pc_side_ways[PC_BUILDING_SIDES][2];

/* An outline with round corners, along the south from west to east. */
#define _PC_MAX_RING 80
typedef struct _PC_RING {
    int count;
    PC_VEC2 points[_PC_MAX_RING];
    PC_BUILDING_SIDE sides[_PC_MAX_RING]; /* that the next wall belongs to */
} _PC_RING;

void _pc_make_ring(_PC_RING *ring, const _PC_SOLID *solid, float grow);

/* The walls that face the eye, their edge and the awnings. */
void _pc_draw_walls(PC_GRAPHICS *g, const _PC_SOLID *solid);
/* The roof and what stands on it. */
void _pc_draw_roof(PC_GRAPHICS *g, const _PC_SOLID *solid);
void _pc_draw_blocks(PC_GRAPHICS *g, const _PC_SOLID *solid,
                     const PC_TEXTURE *texture);
/* A corner of something on the roof: its picture is by place, from above. */
void _pc_place_on_roof(const _PC_SOLID *solid, PC_VERTEX *v,
                       const PC_TEXTURE *texture, float x, float y,
                       float height);

/* A building without pictures: plain walls with windows. */
void _pc_draw_block(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                    const PC_BUILDING *b, const PC_VEC2 center, float scale);

#endif
