/*
 * The sirens of the vehicles on duty, at most two voices, and the fire
 * engine's air horn on the second. docs/plans/audio.md, "Sirens".
 */
#include "people_internal.h"
#include "sound_internal.h"

#define FADE_IN 1.5f  /* s */
#define FADE_OUT 0.5f
#define NEAR 250.0f   /* px from where the camera looks: full volume */
#define FAR_FROM 1100.0f
#define FAR_TO 1700.0f /* and silent */
#define SOUND_SPEED 340.0f /* m/s */
#define CAUGHT 60     /* steps standing by the fugitive: then it is silent */

/* Steps of the air horn. */
#define BLAST 42  /* 0.35 s, twice, */
#define APART 30  /* 0.25 s between */
#define LONG 144  /* 1.2 s, if they did not help */
#define REST 480  /* 4 s after either */
#define SLOWED 60.0f /* px/s: something stands in its way */

/* The vehicle of voice k, or -1. */
static int find_vehicle(const PC_WORLD *w, int k)
{
    const PC_EMERGENCY *now = &w->events.now;
    const int n = now->kind == PC_EMERGENCY_CHASE ? 1 + k : k;

    if (now->kind == PC_EMERGENCY_NONE || n >= now->car_count) {
        return -1;
    }
    return now->cars[n];
}

static bool is_on(const PC_WORLD *w, int vehicle)
{
    const PC_TRAFFIC_CAR *car = &w->traffic.cars[vehicle];

    return (car->duty == PC_DUTY_RESPONDER || car->duty == PC_DUTY_PURSUER) &&
           car->state != PC_TRAFFIC_STUCK && car->sea_steps == 0 &&
           !(car->still > CAUGHT && _pc_is_halted(w, vehicle));
}

static float get_gain(const PC_WORLD *w, const PC_VEC2 at)
{
    const PC_PLAYER *p = &w->players[0];
    const float away = hypotf(at[0] - p->view.position[0],
                              at[1] - p->view.position[1]);

    return powf(NEAR / fmaxf(NEAR, away), 0.7f) *
           _pc_smooth(FAR_TO, FAR_FROM, away);
}

static void tune(PC_SIREN *s, const PC_WORLD *w, int vehicle, int k)
{
    s->vehicle = vehicle + 1;
    s->trim = 1.0f;
    s->gain = 1.0f;
    switch (w->events.now.kind) {
    case PC_EMERGENCY_AMBULANCE:
        s->sample = PC_SOUND_SIREN_AMBULANCE;
        break;
    case PC_EMERGENCY_FIRE:
        s->sample = PC_SOUND_SIREN_FIRE;
        s->gain = _pc_gain(2.0f);
        break;
    default: /* two do not beat as one */
        s->sample = PC_SOUND_SIREN_POLICE;
        s->trim = k == 0 ? 1.0f : 0.96f;
        s->gain = k == 0 ? 1.0f : _pc_gain(-3.0f);
        break;
    }
}

/* Higher as it comes, lower as it goes. */
static float get_approach(const PC_WORLD *w, const PC_WORLD_VEHICLE *v)
{
    const PC_PLAYER *p = &w->players[0];
    const float dx = p->view.position[0] - v->shape->center[0];
    const float dy = p->view.position[1] - v->shape->center[1];
    const float closing = (dx * v->velocity[0] + dy * v->velocity[1]) /
                          fmaxf(hypotf(dx, dy), 1.0f) / _PC_PPM;

    return _pc_clamp(1.0f + closing / SOUND_SPEED, 0.9f, 1.1f);
}

static void step_siren(PC_SOUND_MIX *m, const PC_WORLD *w, int k)
{
    const int vehicle = find_vehicle(w, k), slot = PC_LOOP_SIREN + k;
    const bool on = vehicle >= 0 && is_on(w, vehicle);
    PC_SIREN *s = &m->sirens[k];
    PC_HIT_REF ref = {PC_HIT_TRAFFIC, 0};
    PC_WORLD_VEHICLE v;

    if (on && s->fade <= 0.0f) {
        tune(s, w, vehicle, k);
    }
    s->fade = on && s->vehicle == vehicle + 1
                  ? fminf(s->fade + _PC_STEP_S / FADE_IN, 1.0f)
                  : fmaxf(s->fade - _PC_STEP_S / FADE_OUT, 0.0f);
    ref.index = (int16_t)(s->vehicle - 1);
    if (s->vehicle == 0 || !pc_get_world_vehicle(w, ref, &v)) {
        s->vehicle = 0;
        s->fade = 0.0f;
        m->loops[slot].gain = 0.0f;
        return;
    }
    _pc_set_loop(m, slot, s->sample,
                 s->gain * s->fade * get_gain(w, v.shape->center),
                 s->trim * get_approach(w, &v), 0.0f);
    _pc_place_loop(m, slot, v.shape->center);
}

/* Two blasts, a pause, and a long one if they did not help. */
static void step_horn(PC_SOUND_MIX *m, const PC_WORLD *w, int vehicle)
{
    PC_SOUND_SLOT *slot = &m->loops[PC_LOOP_SIREN + 1];
    const PC_TRAFFIC_CAR *car = &w->traffic.cars[vehicle];
    const bool asks =
        is_on(w, vehicle) &&
        (car->arrived != 0 || car->target_speed < SLOWED ||
         (car->held_count > 0 && car->route[0] < w->traffic.map.lane_count));
    bool sounding;

    m->blast_rest -= m->blast_rest > 0;
    if (m->blast == 0 && m->blast_rest == 0) {
        m->blast_length = !asks ? 0 : m->blast_again ? LONG : 2 * BLAST + APART;
        m->blast_again = asks && !m->blast_again;
        m->blast = asks;
    }
    sounding = m->blast > 0 && (m->blast_length == LONG || m->blast <= BLAST ||
                                m->blast > BLAST + APART);
    if (m->blast > 0 && ++m->blast > m->blast_length) {
        m->blast = 0;
        m->blast_rest = REST;
    }
    slot->starts += sounding && !slot->on;
    slot->on = sounding;
    slot->sample = PC_SOUND_HORN_FIRE;
    slot->pitch = 1.0f;
    /* Before its first blast the voice may still have a siren. */
    slot->gain = sounding || m->blast_rest > 0
                     ? _pc_gain(2.0f) *
                           get_gain(w, car->vehicle.collider.center)
                     : 0.0f;
    _pc_place_loop(m, PC_LOOP_SIREN + 1, car->vehicle.collider.center);
}

void _pc_step_sirens(PC_SOUND_MIX *m, const PC_WORLD *w)
{
    step_siren(m, w, 0);
    if (w->events.now.kind == PC_EMERGENCY_FIRE) {
        step_horn(m, w, w->events.now.cars[0]);
        return;
    }
    if (m->loops[PC_LOOP_SIREN + 1].on) { /* it is over in the middle of one */
        m->loops[PC_LOOP_SIREN + 1].on = false;
        return; /* the voice is told so before it plays anything else */
    }
    m->blast = m->blast_rest = 0;
    m->blast_again = false;
    step_siren(m, w, 1);
}
