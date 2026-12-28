/*
 * The tyres' voice, from the tracks' own slip and ground, so that a mark and a
 * screech start in the same step. docs/plans/audio.md, "Tyres".
 */
#include "sound_internal.h"

#define CHANGE_SECONDS 0.03f

/* The slip of the wheel that slips most of those from first; NULL if off. */
static const PC_WHEEL *find_slip(const PC_WHEELS *g, const PC_HANDLING *h,
                                 const PC_TYRE_MOTION *motion, int first,
                                 float *slip)
{
    const PC_WHEEL *most = NULL;
    int i;

    if (!g->wheel[first].placed) {
        return NULL;
    }
    for (i = first; i < 4; i++) {
        PC_TYRE_SLIP s;

        pc_get_tyre_slip(&s, h, motion, i < 2, i % 2 ? 1 : -1,
                         (PC_TYRE_GROUND)g->wheel[i].ground);
        if (most == NULL || s.slip > *slip) {
            most = &g->wheel[i];
            *slip = s.slip;
        }
    }
    return most;
}

/* The motion of a vehicle of the world, as tracks_vehicles.c tells it. */
static void get_motion(const PC_WORLD *w, const PC_WORLD_VEHICLE *v,
                       const PC_VEHICLE *vehicle, bool handbrake,
                       PC_TYRE_MOTION *out)
{
    PC_CRAFT c;

    _pc_make_craft(w, v, (float)vehicle->angular_velocity, &c);
    *out = (PC_TYRE_MOTION){c.f, c.r, c.yaw,
                            (float)vehicle->steering.direction * 3.14159265f /
                                180.0f,
                            v->throttle, handbrake};
}

static bool is_braking(const PC_TYRE_MOTION *m)
{
    return m->throttle * m->f < 0.0f && fabsf(m->f) > 0.5f;
}

static void step_player(PC_SOUND_MIX *m, const PC_WORLD *w,
                        const PC_TRACKS *t, const PC_CONTROLS *input,
                        float quiet)
{
    const PC_PLAYER *p = &w->players[0];
    const PC_HIT_REF car = {PC_HIT_CAR, 0};
    const PC_WHEELS *g = &t->wheels[0];
    const PC_WHEEL *wheel = NULL;
    PC_TYRE_VOICE voice = {PC_SOUND_TYRE_SQUEAL, 1, 0.0f, 1.0f, 0.0f, 1.0f};
    PC_TYRE_MOTION motion;
    PC_WORLD_VEHICLE v;
    PC_SOUND sample = PC_SOUND_TYRE_SQUEAL;
    float slip = 0.0f;

    /* Off its wheels the voices fade as they were pitched. */
    voice.slip_pitch = m->loops[PC_LOOP_SLIP].pitch;
    voice.roll_pitch = m->loops[PC_LOOP_ROLL].pitch;
    if (!(pc_is_afloat(w) && g->wet) && pc_get_world_vehicle(w, car, &v)) {
        get_motion(w, &v, &p->car,
                   input->handbrake && p->sea_steps < PC_SEA_CONTROL_STEPS,
                   &motion);
        wheel = find_slip(g, &p->handling, &motion, 0, &slip);
    }
    if (wheel != NULL) {
        pc_get_tyre_voice((PC_TYRE_GROUND)wheel->ground, slip,
                          hypotf(motion.f, motion.r), is_braking(&motion),
                          &voice);
        sample = _pc_pick_tyre(m, &m->tyres, &voice);
    } else if (m->loops[PC_LOOP_SLIP].sample >= 0) {
        sample = (PC_SOUND)m->loops[PC_LOOP_SLIP].sample;
    }
    _pc_set_loop(m, PC_LOOP_SLIP, sample, voice.slip_gain * quiet,
                 voice.slip_pitch, CHANGE_SECONDS);
    _pc_set_loop(m, PC_LOOP_ROLL, PC_SOUND_TYRE_ROLL, voice.roll_gain * quiet,
                 voice.roll_pitch, 0.0f);
}

/* One voice for the louder of the traffic's two that leave marks. */
static void step_traffic(PC_SOUND_MIX *m, const PC_WORLD *w,
                         const PC_TRACKS *t)
{
    PC_TYRE_VOICE loudest = {PC_SOUND_TYRE_SQUEAL, 1, 0.0f, 1.0f, 0.0f, 1.0f};
    PC_VEC2 at = {0.0f, 0.0f};
    PC_SOUND sample;
    float best = 0.0f;
    int slot;

    for (slot = 1; slot < PC_MAX_TRACKED; slot++) {
        const PC_WHEELS *g = &t->wheels[slot];
        const PC_HIT_REF ref = {PC_HIT_TRAFFIC, (int16_t)(g->vehicle - 1)};
        const PC_WHEEL *wheel;
        PC_TYRE_VOICE voice;
        PC_TYRE_MOTION motion;
        PC_WORLD_VEHICLE v;
        float slip = 0.0f, gain;

        if (g->vehicle == 0 || !pc_get_world_vehicle(w, ref, &v)) {
            continue;
        }
        get_motion(w, &v, &w->traffic.cars[ref.index].vehicle, false,
                   &motion);
        wheel = find_slip(g, &w->players[0].handling, &motion, 2, &slip);
        if (wheel == NULL ||
            slip <= pc_slip_rules[wheel->ground].from) {
            continue;
        }
        pc_get_tyre_voice((PC_TYRE_GROUND)wheel->ground, slip,
                          hypotf(motion.f, motion.r), is_braking(&motion),
                          &voice);
        gain = voice.slip_gain * _pc_get_distance_gain(w, v.shape->center);
        if (gain > best) {
            best = gain;
            loudest = voice;
            at[0] = v.shape->center[0];
            at[1] = v.shape->center[1];
        }
    }
    sample = best > 0.0f ? _pc_pick_tyre(m, &m->traffic_tyres, &loudest)
             : m->loops[PC_LOOP_TRAFFIC_TYRES].sample >= 0
                 ? (PC_SOUND)m->loops[PC_LOOP_TRAFFIC_TYRES].sample
                 : PC_SOUND_TYRE_SQUEAL;
    _pc_set_loop(m, PC_LOOP_TRAFFIC_TYRES, sample, best, loudest.slip_pitch,
                 CHANGE_SECONDS);
    if (best > 0.0f) {
        _pc_place_loop(m, PC_LOOP_TRAFFIC_TYRES, at);
    }
}

void _pc_step_tyre_sound(PC_SOUND_MIX *m, const PC_WORLD *w,
                         const PC_TRACKS *t, const PC_CONTROLS *input,
                         float quiet)
{
    step_player(m, w, t, input, quiet);
    step_traffic(m, w, t);
}
