#ifndef _PC_TRACKS_INTERNAL_H
#define _PC_TRACKS_INTERNAL_H

/* Shared by the files that make up the tracks, the spray and the sinking. */

#include <math.h>

#include "pc/terrain.h"
#include "pc/timestep.h"
#include "pc/tracks.h"

#define _PC_STEP_S ((float)(PC_STEP_MS / 1000.0))
#define _PC_PPM 9.0f    /* px a metre */
#define _PC_JUMP 20.0f  /* px in a step: it was put there */

static inline float _pc_clamp(float v, float low, float high)
{
    return v < low ? low : v > high ? high : v;
}

/* The smoothstep, 0 up to a and 1 from b; a may be over b. */
static inline float _pc_smooth(float a, float b, float v)
{
    const float t = _pc_clamp((v - a) / (b - a), 0.0f, 1.0f);

    return t * t * (3.0f - 2.0f * t);
}

static inline float _pc_mix(float a, float b, float t)
{
    return a + (b - a) * t;
}

/* -1 to 1, the next of the ring's generator. */
float _pc_get_tracks_random(PC_TRACKS *t);

/*
 * A new puff at (x, y), born now, at the height of the land or sea there, with
 * drag 5. The caller may change the rest.
 */
PC_SPRAY_PUFF *_pc_add_spray(PC_TRACKS *t, const PC_WORLD *w,
                             PC_SPRAY_ROW row, float x, float y, float vx,
                             float vy, float from, float to, float life);

/* True if the point is over water or sea. */
bool _pc_is_wet(const PC_WORLD *w, float x, float y);

/* The place (x along, y across) of the craft, world px. */
void _pc_place(const PC_CRAFT *c, float x, float y, PC_VEC2 out);

/*
 * The splash of a vehicle that goes into water: deep is into the sea, where it
 * stays; share of the splashes are thrown.
 */
void _pc_splash(PC_TRACKS *t, const PC_WORLD *w, const PC_CRAFT *c, bool deep,
                float share);

void _pc_step_sinking(PC_TRACKS *t, const PC_WORLD *w);

#endif
