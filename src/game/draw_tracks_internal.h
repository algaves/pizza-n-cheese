#ifndef _PC_DRAW_TRACKS_INTERNAL_H
#define _PC_DRAW_TRACKS_INTERNAL_H

/* Shared by the files that draw the effects. */

#include "pc/building_view.h"

#include "drive_scene_internal.h"

/* As seen from above the eye, what is z from the land; returns the scale. */
static inline float _pc_lower(PC_VEC2 at, float z, const float eye[2])
{
    const float k = pc_get_height_scale(z);

    at[0] = eye[0] + (at[0] - eye[0]) * k;
    at[1] = eye[1] + (at[1] - eye[1]) * k;
    return k;
}

static inline bool _pc_is_low(float z, bool top)
{
    return z < -0.5f && !top;
}

/* The marks, bow waves, ripples and foam of a layer. */
void _pc_draw_strips(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                     _PC_LAYER layer, const float eye[2],
                     const _PC_SCOPE *scope, bool software, bool near);
/* The glints and laps of a layer. */
void _pc_draw_water(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                    _PC_LAYER layer, const float eye[2],
                    const _PC_SCOPE *scope);

#endif
