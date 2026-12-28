/* One step of the whole mix, and what the parts of it share. */
#include <string.h>

#include "sound_internal.h"

#define POLE 0.05f        /* s, of every loop's gain */
#define DUCK_SECONDS 0.4f
#define DUCK_DB -4.0f
#define EAR 80.0f         /* px: full volume within */
#define FAR_FROM 500.0f   /* px: and silent from FAR_TO */
#define FAR_TO 700.0f

float _pc_get_sound_random(uint32_t *state)
{
    *state = *state * 1664525u + 1013904223u;
    return (float)(*state >> 16) / 65536.0f;
}

void _pc_get_motion(const PC_WORLD_VEHICLE *v, float *f, float *r)
{
    const float angle = v->shape->angle * 3.14159265f / 180.0f;

    *f = (v->velocity[0] * cosf(angle) + v->velocity[1] * sinf(angle)) /
         _PC_PPM;
    *r = (-v->velocity[0] * sinf(angle) + v->velocity[1] * cosf(angle)) /
         _PC_PPM;
}

float _pc_get_rear_grip(const PC_WORLD *w, const PC_POLYGON *shape)
{
    const float angle = shape->angle * 3.14159265f / 180.0f;
    const float back = PC_REAR_AXLE * _PC_PPM;
    const PC_TERRAIN_MAP map = pc_get_world_map(w);

    return pc_get_terrain(pc_get_terrain_at(
                              &map, shape->center[0] - back * cosf(angle),
                              shape->center[1] - back * sinf(angle)))
        ->grip;
}

float _pc_get_distance_gain(const PC_WORLD *w, const PC_VEC2 at)
{
    const PC_PLAYER *p = &w->players[0];
    const float away = hypotf(at[0] - p->view.position[0],
                              at[1] - p->view.position[1]);

    return _pc_smooth(FAR_TO, FAR_FROM, away) / fmaxf(1.0f, away / EAR);
}

void _pc_set_loop(PC_SOUND_MIX *m, int slot, int sample, float gain,
                  float pitch, float fade)
{
    PC_SOUND_SLOT *out = &m->loops[slot];
    PC_SOUND_LEVEL *level = &m->levels[slot];

    level->gain += (gain - level->gain) * _PC_STEP_S / POLE;
    if (out->sample >= 0 && out->sample != sample && fade > 0.0f &&
        level->fade > 0.0f) {
        level->fade = fmaxf(level->fade - _PC_STEP_S / fade, 0.0f);
    } else {
        out->sample = sample;
        level->fade = fade > 0.0f
                          ? fminf(level->fade + _PC_STEP_S / fade, 1.0f)
                          : 1.0f;
    }
    out->gain = level->gain * level->fade;
    out->pitch = pitch;
}

void _pc_place_loop(PC_SOUND_MIX *m, int slot, const PC_VEC2 at)
{
    m->loops[slot].placed = true;
    m->loops[slot].at[0] = at[0];
    m->loops[slot].at[1] = at[1];
}

void _pc_hush_loops(PC_SOUND_MIX *m)
{
    int i;

    for (i = 0; i < PC_SOUND_LOOPS; i++) {
        m->levels[i].gain = 0.0f;
        m->loops[i].gain = 0.0f;
    }
}

void pc_init_sound_mix(PC_SOUND_MIX *m)
{
    int i;

    memset(m, 0, sizeof(*m));
    m->random = 1;
    pc_init_engine_sound(&m->engine, 2);
    m->shore_pitch = 1.0f;
    m->seat_age = _PC_SEAT_DONE;
    for (i = 0; i < PC_SOUND_LOOPS; i++) {
        m->loops[i].sample = -1;
        m->loops[i].pitch = 1.0f;
    }
}

void pc_step_sound_mix(PC_SOUND_MIX *m, const PC_WORLD *w,
                       const PC_TRACKS *tracks, const PC_CONTROLS *input)
{
    const PC_PLAYER *p = &w->players[0];
    float quiet;
    int i;

    m->step++;
    for (i = 0; i < PC_CRASH_VOICES; i++) {
        m->crashes[i].left = fmaxf(m->crashes[i].left - _PC_STEP_S, 0.0f);
    }
    if (p->sunk) { /* a cut: nothing goes on */
        _pc_hush_loops(m);
        pc_init_engine_sound(&m->engine, m->engine.random);
        m->shot_count = 0;
        m->scrape_left = m->duck = 0.0f;
    }
    /* The player's before others' crashes. */
    _pc_step_falls(m, w, tracks);
    _pc_step_crashes(m, w);
    m->duck = fmaxf(m->duck - _PC_STEP_S / DUCK_SECONDS, 0.0f);
    quiet = _pc_gain(DUCK_DB * m->duck) *
            (1.0f - (float)p->sea_steps / PC_SINK_STEPS);
    _pc_step_seat_sound(m, w);
    _pc_step_pizza_sound(m, w);
    if (!p->sunk) {
        _pc_step_player_engine(m, w, quiet);
        _pc_step_tyre_sound(m, w, tracks, input, quiet);
        _pc_step_scrape(m, w);
        _pc_step_water_loop(m, w, tracks);
    }
    _pc_step_sea(m, w);
    _pc_step_traffic_engines(m, w);
    _pc_step_horn(m, w, input);
    _pc_step_traffic_horn(m, w);
    _pc_step_sirens(m, w);
}
