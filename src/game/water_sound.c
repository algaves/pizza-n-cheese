/*
 * Landings and splashes, from what the world and the tracks tell.
 * docs/plans/audio.md, "Falls and landings".
 */
#include "sound_internal.h"

#define LANDS 1.0f        /* m/s of change that is a landing */
#define GENTLE_STEPS 30   /* on the ground: it came down gently */
#define HEAVY_FALL 5.0f   /* m/s */
#define SHAKES 6.0f       /* m/s on hard ground */
#define HEAVY_PLUNGE 14.0f
#define APART_STEPS 60    /* 0.5 s between two sounds of water */

static PC_TERRAIN_TYPE get_under(const PC_WORLD *w)
{
    const PC_PLAYER *p = &w->players[0];

    return pc_get_world_terrain(w, p->car.collider.center[0],
                                p->car.collider.center[1],
                                pc_is_player_low(w, p));
}

static bool is_water(PC_TERRAIN_TYPE t)
{
    return t == PC_TERRAIN_SEA || t == PC_TERRAIN_WATER;
}

/* One sound of water every 0.5 s, the first. at NULL: the player's. */
static void splash(PC_SOUND_MIX *m, bool heavy, float db, const PC_WORLD *w,
                   const float *at)
{
    float gain = _pc_gain(db);

    if (m->water_wait > 0) {
        return;
    }
    if (at != NULL) {
        gain *= _pc_get_distance_gain(w, at);
        if (gain <= 0.0f) {
            return;
        }
    }
    _pc_play_shot(m,
                  heavy ? _pc_pick_variant(m, PC_SOUND_WATER_HEAVY, 3)
                        : _pc_pick_variant(m, PC_SOUND_WATER_LIGHT, 2),
                  gain, 1.0f, at, at == NULL);
    m->water_wait = APART_STEPS;
}

static void land(PC_SOUND_MIX *m, const PC_WORLD *w, float jump)
{
    const PC_TERRAIN_TYPE under = get_under(w);
    const float hard = _pc_smooth(1.0f, 9.0f, jump);

    if (is_water(under)) {
        splash(m, jump >= HEAVY_FALL, _pc_mix(-8.0f, -2.0f, hard), w, NULL);
        m->soaked = true;
        if (jump >= HEAVY_FALL) {
            m->duck = 1.0f;
        }
        return;
    }
    _pc_play_shot(m,
                  _pc_pick_variant(m,
                                   under == PC_TERRAIN_SAND
                                       ? PC_SOUND_FALL_SAND
                                       : PC_SOUND_FALL_GROUND,
                                   2),
                  _pc_gain(_pc_mix(-16.0f, -4.0f, hard)), 1.0f, NULL, true);
    if (under != PC_TERRAIN_SAND && jump > SHAKES) {
        _pc_play_shot(m, _pc_pick_variant(m, PC_SOUND_CRASH_LIGHT, 3),
                      _pc_gain(-14.0f), 1.0f, NULL, true);
    }
}

static void step_fall(PC_SOUND_MIX *m, const PC_WORLD *w)
{
    const PC_PLAYER *p = &w->players[0];
    const bool airborne = _pc_is_airborne(w, p);
    const float jump = (p->car_vz - m->car_vz) / _PC_PPM;

    if (airborne) {
        m->aloft = true;
        m->low = 0;
    }
    if (m->aloft && jump > LANDS) {
        land(m, w, jump);
        m->aloft = airborne;
    } else if (m->aloft && !airborne && ++m->low > GENTLE_STEPS) {
        m->aloft = false;
    }
    m->car_vz = p->car_vz;
}

/* Into the water without a fall, as the tracks throw their splashes. */
static void step_plunge(PC_SOUND_MIX *m, const PC_WORLD *w,
                        const PC_TRACKS *t)
{
    const PC_PLAYER *p = &w->players[0];
    const bool wet = t->wheels[0].wet;
    const float speed = pc_get_player_speed(p) / 3.6f;
    const bool shore =
        (pc_is_afloat(p) ? wet != m->wet
                  : wet && !m->wet && get_under(w) == PC_TERRAIN_WATER) &&
        speed > 1.0f;
    const bool deep = t->sinking[0].count > 0 && m->sinking == 0;

    m->wet = wet;
    m->sinking = t->sinking[0].count;
    if (!is_water(get_under(w)) && !m->aloft) {
        m->soaked = false;
    }
    /* Through the shallows to the deep is one entry, not two. */
    if ((shore || deep) && !m->aloft &&
        (pc_is_afloat(p) || !m->soaked)) {
        const bool heavy = speed >= HEAVY_PLUNGE;

        splash(m, heavy,
               _pc_mix(-14.0f, -5.0f, _pc_smooth(1.0f, 12.0f, speed)) -
                   (heavy ? 3.0f : 0.0f),
               w, NULL);
        m->soaked = true;
    }
}

void _pc_step_falls(PC_SOUND_MIX *m, const PC_WORLD *w, const PC_TRACKS *t)
{
    int i;

    m->water_wait -= m->water_wait > 0;
    if (w->players[0].sunk) {
        m->aloft = m->soaked = m->wet = false;
        m->car_vz = 0.0f;
        m->sinking = 0;
    } else {
        step_fall(m, w);
        step_plunge(m, w, t);
    }
    for (i = 0; i < w->traffic.count; i++) {
        const bool in = t->sinking[1 + i].count > 0;

        if (in && !m->plunged[i]) {
            splash(m, false, -8.0f, w,
                   w->traffic.cars[i].vehicle.collider.center);
        }
        m->plunged[i] = in;
    }
}
