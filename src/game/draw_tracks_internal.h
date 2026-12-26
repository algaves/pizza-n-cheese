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

#define _PC_BATCH (PC_MAX_DRAW_VERTICES / 4) /* quads a call */

/* Strips waiting to be drawn; quads 0 to start. */
typedef struct _PC_BUFFER {
    PC_VERTEX vertices[4 * _PC_BATCH];
    int indices[6 * _PC_BATCH];
    int quads;
} _PC_BUFFER;

/* A full buffer is drawn; flush draws what is left. */
void _pc_add_piece(PC_GRAPHICS *g, const PC_TEXTURE *texture, _PC_BUFFER *b,
                   const PC_QUAD *p, const float eye[2]);
void _pc_flush(PC_GRAPHICS *g, const PC_TEXTURE *texture, _PC_BUFFER *b);
/* The ripples of the van that stands, or its line of foam. */
void _pc_draw_hull(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                   _PC_LAYER layer, const float eye[2],
                   const _PC_SCOPE *scope, bool collar);

/* The same of the boats, on the sea. */
void _pc_draw_boat_foam(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                        const float eye[2], const _PC_SCOPE *scope,
                        bool software);

/* The marks, bow waves, ripples and foam of a layer. */
void _pc_draw_strips(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                     _PC_LAYER layer, const float eye[2],
                     const _PC_SCOPE *scope, bool software, bool near);
/* The glints and laps of a layer. */
void _pc_draw_water(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                    _PC_LAYER layer, const float eye[2],
                    const _PC_SCOPE *scope);

#endif
