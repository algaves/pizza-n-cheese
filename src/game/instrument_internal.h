/* What the files that draw the instrument share. */
#ifndef _PC_INSTRUMENT_INTERNAL_H
#define _PC_INSTRUMENT_INTERNAL_H

#include <math.h>

#include "drive_scene_internal.h"

#define _PC_DEG_TO_RAD (3.14159265358979323846f / 180.0f)

typedef struct _PC_DIAL {
    PC_GRAPHICS *g;
    const PC_INSTRUMENT *in;
    float x, y, scale; /* its middle in the window */
} _PC_DIAL;

/* draw_instrument.c: places are pixels of the 640 x 480 screen from its middle. */

/* A picture, or a part of it, upright: width x height about (x, y). */
void _pc_put_part(const _PC_DIAL *d, PC_HUD picture, float x, float y,
                  float width, float height, float u0, float v0, float u1,
                  float v1);
/* One made to its very size: copied 1 to 1. */
void _pc_put_dial(const _PC_DIAL *d, PC_HUD picture, float x, float y);
/* Turned about its own middle, degrees clockwise. */
void _pc_turn_dial(const _PC_DIAL *d, PC_HUD picture, float x, float y,
                   float width, float height, float angle);

/* draw_counter.c: the time of the order that the guide points to, or shut. */
void _pc_draw_time_left(const _PC_DIAL *d, const PC_WORLD *w);

/* draw_signs.c: left of the instrument, what lasts a while: sailing, cooking. */
void _pc_draw_signs(const _PC_DIAL *d, const PC_WORLD *w);

/*
 * draw_dial_map.c, the version with the map: the glass and what is on it, under
 * the frame.
 */
void _pc_draw_dial_map(const _PC_DIAL *d, const PC_WORLD *w, const float at[2],
                       float heading, float angle);

#endif
