#ifndef _PC_DRAW_PROP_INTERNAL_H
#define _PC_DRAW_PROP_INTERNAL_H

/*
 * Shared by what draws the posts and the trees. With height they are built of
 * the parts of DESIGN.md "Props with height": a point at a height is seen from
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
/* The same for a whole picture of one cell, at a height over the ground. */
void _pc_draw_at_height(PC_GRAPHICS *g, const PC_TEXTURE *texture,
                        const PC_VEC2 ground, float height, float side,
                        const PC_VEC2 eye);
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

/*
 * draw_tall_posts.c: everything over the foot. The pole is drawn from the
 * height base, over what hides it below.
 */
void _pc_draw_tall_lamp(PC_GRAPHICS *g, const PC_POST_PARTS *art,
                        const PC_PROP *lamp, float base, const PC_VEC2 eye);
/* lit is the lamp that shines, as pc_get_lamp says. */
void _pc_draw_tall_signal(PC_GRAPHICS *g, const PC_POST_PARTS *art,
                          const PC_LIGHT *light, int lit, float base,
                          const PC_VEC2 eye);
/* draw_signal_head.c: its sides, its face and the lit lens. */
void _pc_draw_signal_head(PC_GRAPHICS *g, const PC_POST_PARTS *art,
                          const PC_VEC2 foot, float degrees, int lit,
                          const PC_VEC2 eye);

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
