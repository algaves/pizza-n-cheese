#ifndef _PC_TRACKS_INTERNAL_H
#define _PC_TRACKS_INTERNAL_H

/* Shared by the files that make up the tracks, the spray and the sinking. */

#include <math.h>

#include "pc/terrain.h"
#include "pc/timestep.h"
#include "pc/tracks.h"
#include "pc/tyre_slip.h"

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
 * A new puff at (x, y), born now, at the height of the land or sea there (below
 * a clear span if the player is), with drag 5. The caller may change the rest.
 */
PC_SPRAY_PUFF *_pc_add_spray(PC_TRACKS *t, const PC_WORLD *w,
                             PC_SPRAY_ROW row, float x, float y, float vx,
                             float vy, float from, float to, float life);

/* True if the point is over water or sea; below: under a clear span too. */
bool _pc_is_wet(const PC_WORLD *w, float x, float y, bool below);

/* The place (x along, y across) of the craft, world px. */
void _pc_place(const PC_CRAFT *c, float x, float y, PC_VEC2 out);

/*
 * The splash of a vehicle that goes into water: deep is into the sea, where it
 * stays; share of the splashes are thrown.
 */
void _pc_splash(PC_TRACKS *t, const PC_WORLD *w, const PC_CRAFT *c, bool deep,
                float share);

/* The craft of a vehicle of the world. */
void _pc_make_craft(const PC_WORLD *w, const PC_WORLD_VEHICLE *v, float yaw,
                    PC_CRAFT *c);

/* A mark's row, strength, width (1 is 8 px) and life in s. */
typedef struct LOOK {
    int row;
    float strength, width, life;
} _PC_LOOK;

/*
 * The piece that a wheel has begun follows it to at, and is closed each
 * PC_PIECE px; full says that this step closes it. A look of strength 0 leaves
 * nothing. below: under a clear span, not on it.
 */
void _pc_lay_mark(PC_TRACKS *t, const PC_WORLD *world, PC_WHEEL *w,
                  const PC_VEC2 at, const _PC_LOOK *look, bool full,
                  bool below);

/* What a tyre's slip is, over the ground. */
typedef struct _PC_UNDER {
    PC_TYRE_GROUND ground; /* of the rear wheel that slips most */
    float slip;             /* its, m/s */
    PC_VEC2 push;           /* the rear patches' mean velocity, m/s */
    bool front_wet;         /* a front wheel is in water */
} _PC_UNDER;

/*
 * Lays the tracks of one vehicle and says what its rear tyres are doing.
 * quiet: rear wheels only, and slipping marks only.
 */
void _pc_step_tyres(PC_TRACKS *t, const PC_WORLD *w, const PC_LEVEL *level,
                    const PC_ROAD_NETWORK *network, const PC_CRAFT *c,
                    PC_WHEELS *g, float wheel, float throttle, bool handbrake,
                    bool quiet, _PC_UNDER *under);
/* What flies from them. */
void _pc_emit_spray(PC_TRACKS *t, const PC_WORLD *w, const PC_CRAFT *c,
                    PC_WHEELS *g, const _PC_UNDER *under);
/* Those who leave tracks. */
void _pc_step_vehicles(PC_TRACKS *t, const PC_WORLD *w, const PC_LEVEL *level,
                       const PC_ROAD_NETWORK *network,
                       const PC_CONTROLS *input);

/* As pc_step_wake, for a boat with that memory. */
void _pc_step_wake(PC_TRACKS *t, PC_WAKE *wake, const PC_WORLD *w,
                   const PC_LEVEL *level, const PC_ROAD_NETWORK *network,
                   const PC_CRAFT *c, const PC_HULL *hull, float throttle);
/* The wakes of the nearest boats that sail. */
void _pc_step_boat_wakes(PC_TRACKS *t, const PC_WORLD *w,
                         const PC_LEVEL *level,
                         const PC_ROAD_NETWORK *network);

/* Waves do not climb ashore: an eighth looks in each step. */
void _pc_keep_waves_wet(PC_TRACKS *t, const PC_WORLD *w);

void _pc_step_sinking(PC_TRACKS *t, const PC_WORLD *w);

#endif
