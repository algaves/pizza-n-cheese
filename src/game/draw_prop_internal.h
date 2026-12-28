#ifndef _PC_DRAW_PROP_INTERNAL_H
#define _PC_DRAW_PROP_INTERNAL_H

/*
 * Shared by what draws the posts and the trees. With height they are built of
 * the parts of DESIGN.md "Posts as solids" and "Props with height": a point at a height is seen from
 * the eye as the walls are.
 */

#include "drive_scene_internal.h"

/* A part shows no farther out than its foot by this much of its distance. */
#define _PC_LEAN 0.13f

/* A post's: along the traffic's way, to its left, and up, in world pixels. */
typedef struct _PC_PART {
    float along, left, up;
} _PC_PART;

/* Where the part of a post that faces degrees is over the ground. */
void _pc_place_part(PC_VEC2 out, const PC_VEC2 foot, float degrees,
                    _PC_PART part);
/* Where it is seen, from above eye. */
void _pc_project_part(PC_VEC2 out, const PC_VEC2 foot, float degrees,
                      _PC_PART part, const PC_VEC2 eye);
/* A point at a height; returns how much larger what is there looks. */
float _pc_project_prop(PC_VEC2 out, const PC_VEC2 ground, float height,
                       const PC_VEC2 eye);

/*
 * Cell of cells in a row, as a square side wide around middle, never turned.
 * Nothing without its texture.
 */
void _pc_draw_above(PC_GRAPHICS *g, const PC_TREE_PICTURE *art,
                    const PC_VEC2 middle, float side, int cell, int cells,
                    float opacity);
/*
 * A strip across the texture along the 2 or 3 points, as seen, each at its v.
 * Its width is width world pixels.
 */
void _pc_draw_strip(PC_GRAPHICS *g, const PC_TEXTURE *texture,
                    const PC_VEC2 *points, const float *v, int count,
                    float width);

/*
 * A flat post's cell, in world pixels, along the traffic's way and to its left
 * (see DESIGN.md): its size, and its middle from the foot.
 */
typedef struct _PC_POST {
    float width, height, along, left;
} _PC_POST;

/*
 * draw_flat_posts.c: the cell of the heading, of 4 by 4, if it is in sight;
 * nothing without its texture.
 */
void _pc_draw_post(PC_GRAPHICS *g, const PC_TEXTURE *atlas, _PC_POST place,
                   const PC_VEC2 foot, float degrees, const _PC_SCOPE *scope);
/* One without height, or its shadow. */
void _pc_draw_flat_lamp(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                        bool shadow, const PC_PROP *lamp,
                        const _PC_SCOPE *scope);
void _pc_draw_flat_signal(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                          bool shadow, const PC_LIGHT *light, int lit,
                          const _PC_SCOPE *scope);

/* A corner of a solid: x out, y left of x, up, and its texel. */
typedef struct _PC_CORNER {
    float x, y, up, u, v;
} _PC_CORNER;

/* Faces of one picture, gathered for one draw call. */
typedef struct _PC_FACES {
    PC_GRAPHICS *g;
    const PC_TEXTURE *texture;
    PC_VEC2 foot, eye;
    float degrees; /* that the post faces */
    int vertex_count, index_count;
    PC_VERTEX vertices[PC_MAX_DRAW_VERTICES];
    int indices[3 * PC_MAX_DRAW_VERTICES];
} _PC_FACES;

/* draw_post_faces.c */
void _pc_begin_faces(_PC_FACES *f, PC_GRAPHICS *g, const PC_TEXTURE *texture,
                     const PC_VEC2 foot, float degrees, const PC_VEC2 eye);
void _pc_flush_faces(_PC_FACES *f);
/*
 * Adds a face, its part turned by turn, unless it is turned away. du and dv
 * are added to its texels.
 */
void _pc_add_face(_PC_FACES *f, const _PC_CORNER *corners, int count,
                  float turn, float du, float dv);
/* The same, from the block of posts.png lit for the face's side. */
void _pc_add_side(_PC_FACES *f, const _PC_CORNER *corners, int count,
                  float turn, float side);

/* draw_tall_posts.c: the foot, under the vehicles. */
void _pc_draw_post_foot(PC_GRAPHICS *g, const PC_POST_PARTS *art,
                        const PC_VEC2 foot, float degrees, const PC_VEC2 eye);
/* Everything over the foot. The pole is drawn from the height base. */
void _pc_draw_tall_lamp(PC_GRAPHICS *g, const PC_POST_PARTS *art,
                        const PC_PROP *lamp, float base, const PC_VEC2 eye);
/* lit is the lamp that shines, as pc_get_lamp says. */
void _pc_draw_tall_signal(PC_GRAPHICS *g, const PC_POST_PARTS *art,
                          const PC_LIGHT *light, int lit, float base,
                          const PC_VEC2 eye);
/* draw_signal_head.c: without lit_texture no lamp shines. */
void _pc_add_signal_head(_PC_FACES *f, const PC_TEXTURE *lit_texture, int lit);
/* draw_globe.c: the globe of a lamp, over middle. */
void _pc_add_globe(_PC_FACES *f, const PC_VEC2 middle);

/*
 * post_hidden.c: the buildings hide what stands at point from the ground up to
 * this height, as seen from above eye; 0 if none does.
 */
float _pc_get_hidden_height(const PC_DRIVE_SCENE *scene, const PC_VEC2 point,
                            const PC_VEC2 eye);
/*
 * True if a post goes under the buildings: its head is hidden, or all of its
 * pole. Else base is up to where the pole is, to be left out.
 */
bool _pc_is_post_behind(const PC_DRIVE_SCENE *scene, const PC_VEC2 foot,
                        const PC_VEC2 head, const PC_VEC2 eye, float *base);

/* Where a tree's canopy is drawn, its cell's side, and the pictures'. */
void _pc_place_canopy(const PC_TREE_ART *art, const PC_PROP *tree,
                      const PC_VEC2 eye, PC_VEC2 middle, float *side);

#endif
