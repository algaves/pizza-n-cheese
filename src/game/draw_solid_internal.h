#ifndef _PC_DRAW_SOLID_INTERNAL_H
#define _PC_DRAW_SOLID_INTERNAL_H

/* Shared by what draws the crates and the cones. */

#include "draw_prop_internal.h"

/* A crate's collider and height, world pixels. */
typedef struct _PC_CRATE {
    float half, height;
} _PC_CRATE;

/* Of a height, how far east and south its shadow falls. */
#define _PC_CAST 0.594f

/* NULL if the body is no crate. */
const _PC_CRATE *_pc_get_crate(int body);

static inline bool _pc_is_cone(int body)
{
    return body >= PC_WORLD_CONE && body < PC_WORLD_CONE + PC_WORLD_CONES;
}

/* True if the body is drawn from assets/props/, and not as its flat sprite. */
static inline bool _pc_has_solid_art(const PC_DRIVE_SCENE *scene, int body)
{
    if (_pc_is_cone(body)) {
        return scene->cone_stand != NULL && scene->cone_fall != NULL;
    }
    return _pc_get_crate(body) != NULL &&
           scene->crate_art[body - PC_WORLD_CRATE] != NULL;
}

/* draw_crates.c */
void _pc_draw_crate(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, int body,
                    const PC_POSE *pose, const PC_VEC2 eye, float zoom);

/* draw_cones.c */
void _pc_draw_standing_cone(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                            const PC_POSE *pose, const PC_VEC2 eye);
void _pc_draw_fallen_cone(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                          int body, const PC_POSE *pose, const PC_VEC2 eye);
/* The outline of a cone's shadow, before it is made convex: 6 points. */
void _pc_get_cone_shade(const PC_DRIVE_SCENE *scene, int body,
                        const PC_POSE *pose, const PC_VEC2 eye,
                        PC_VEC2 points[6]);

#endif
