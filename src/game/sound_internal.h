#ifndef _PC_SOUND_INTERNAL_H
#define _PC_SOUND_INTERNAL_H

/* Shared by the files that make up the sound. */

#include "pc/vehicle_sound.h"

#include "tracks_internal.h"
#include "world_internal.h"

#define _PC_SEAT_DONE 1000 /* steps: nothing of getting out or in is left */

/* A gain from dB. */
static inline float _pc_gain(float db)
{
    return powf(10.0f, db / 20.0f);
}

/* 0 to 1, the next of the mix's own generator. */
float _pc_get_sound_random(uint32_t *state);

/* The speed of a vehicle along its nose and to its right, m/s. */
void _pc_get_motion(const PC_WORLD_VEHICLE *v, float *f, float *r);
/* The terrain's grip under its rear axle. */
float _pc_get_rear_grip(const PC_WORLD *w, const PC_POLYGON *shape);
/* The gain of a sound at a place, from how far the camera looks. */
float _pc_get_distance_gain(const PC_WORLD *w, const PC_VEC2 at);

/*
 * Where a loop goes: its gain passes a one-pole of 50 ms, and a change of
 * sample goes through 0 in fade seconds.
 */
void _pc_set_loop(PC_SOUND_MIX *m, int slot, int sample, float gain,
                  float pitch, float fade);
void _pc_place_loop(PC_SOUND_MIX *m, int slot, const PC_VEC2 at);
/* At once to silence. */
void _pc_hush_loops(PC_SOUND_MIX *m);

/*
 * A one-shot, if a crash voice is free or has a lesser one: the player's
 * before others, then the louder. at NULL is not placed.
 */
bool _pc_play_shot(PC_SOUND_MIX *m, PC_SOUND sample, float gain, float pitch,
                   const float *at, bool player);
/* A player's one-shot on a voice of its own, not placed. */
void _pc_queue_shot(PC_SOUND_MIX *m, PC_SOUND sample, int voice, float db,
                    float pitch);
/* One of the family's variants, never the one that played last. */
PC_SOUND _pc_pick_variant(PC_SOUND_MIX *m, PC_SOUND first, int variants);

/* The pair of a hit, either way round, or NULL; and its limits. */
PC_SOUND_PAIR *_pc_find_pair(PC_SOUND_MIX *m, const PC_HIT *h);
bool _pc_may_pair_sound(PC_SOUND_PAIR *p, float severity);
/* p is its pair, or NULL if it has none yet. */
void _pc_remember_pair(PC_SOUND_MIX *m, PC_SOUND_PAIR *p, const PC_HIT *h,
                       float severity);

/*
 * The sample of a tyre's voice: of three, the second the first time, then any
 * but the last, chosen when the wheels come onto the ground.
 */
PC_SOUND _pc_pick_tyre(PC_SOUND_MIX *m, PC_TYRE_VARIANTS *v,
                       const PC_TYRE_VOICE *voice);

/* The doors and the engine's start and stop; before the player's engine. */
void _pc_step_seat_sound(PC_SOUND_MIX *m, const PC_WORLD *w);
/*
 * While the engine starts: sets its revs and returns what its loops are times.
 */
float _pc_get_start_gain(const PC_SOUND_MIX *m, const PC_WORLD *w,
                         PC_ENGINE_SOUND *e);
/* One step of the stop: a loop's gain on its way to 0. */
float _pc_get_stop_gain(const PC_SOUND_MIX *m, float gain);
void _pc_step_pizza_sound(PC_SOUND_MIX *m, const PC_WORLD *w);
void _pc_step_player_engine(PC_SOUND_MIX *m, const PC_WORLD *w, float quiet);
void _pc_step_traffic_engines(PC_SOUND_MIX *m, const PC_WORLD *w);
void _pc_step_tyre_sound(PC_SOUND_MIX *m, const PC_WORLD *w,
                         const PC_TRACKS *t, const PC_CONTROLS *input,
                         float quiet);
void _pc_step_crashes(PC_SOUND_MIX *m, const PC_WORLD *w);
void _pc_step_scrape(PC_SOUND_MIX *m, const PC_WORLD *w);
void _pc_step_horn(PC_SOUND_MIX *m, const PC_WORLD *w,
                   const PC_CONTROLS *input);
void _pc_step_traffic_horn(PC_SOUND_MIX *m, const PC_WORLD *w);
/* Landings and splashes: before the crashes, which they come before. */
void _pc_step_falls(PC_SOUND_MIX *m, const PC_WORLD *w, const PC_TRACKS *t);
void _pc_step_water_loop(PC_SOUND_MIX *m, const PC_WORLD *w,
                         const PC_TRACKS *t);
/* The sirens of the vehicles on duty. */
void _pc_step_sirens(PC_SOUND_MIX *m, const PC_WORLD *w);
void _pc_step_sea(PC_SOUND_MIX *m, const PC_WORLD *w);

#endif
