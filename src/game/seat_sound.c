/*
 * The player gets out and in: the doors, and the engine's stop and start.
 * docs/plans/audio.md, "Deliveries". With a door that moves, it is heard as it
 * moves, and the engine starts as it begins to close.
 */
#include "sound_internal.h"

/* Steps after getting out: the stop is not cut. */
#define OUT_OPEN 60
#define OUT_CLOSE 132
/* And after getting in, short: the first burn comes as the van answers. */
#define IN_CLOSE 24
#define IN_START 48
#define STOP_STEPS 7 /* 60 ms: the loops down */

enum { UNKNOWN, IN, ON_FOOT };

/* Of the van: a to d. */
static int get_van(const PC_WORLD *w)
{
    switch ((int)w->players[0].car_damage.kind) {
    case PC_FLEET_DELIVERY_B:
        return 1;
    case PC_FLEET_DELIVERY_C:
        return 2;
    case PC_FLEET_DELIVERY_D:
        return 3;
    default:
        return 0;
    }
}

static void slam(PC_SOUND_MIX *m, PC_SOUND door, float db)
{
    _pc_queue_shot(m, door, PC_VOICE_DOOR, db,
                   _pc_mix(0.96f, 1.04f, _pc_get_sound_random(&m->random)));
}

void _pc_step_seat_sound(PC_SOUND_MIX *m, const PC_WORLD *w)
{
    const PC_PLAYER *p = &w->players[0];
    const bool closing = p->walker.seat == PC_SEAT_GETTING_IN &&
                         p->walker.start_steps > 0;
    const int seat = pc_is_on_foot(p) && !closing ? ON_FOOT : IN;
    const bool moves = (p->walker.doors & (1u << p->car_damage.kind)) != 0;
    const int door = pc_is_on_foot(p) ? p->walker.door : 0;
    const int was = m->door;
    const int van = get_van(w);
    const bool changed = m->seat != UNKNOWN && m->seat != seat &&
                         (seat == ON_FOOT || p->walker.start_steps > 0);

    m->seat = seat;
    m->door = door;
    if (p->sunk) { /* a cut: nothing is left of it */
        m->seat_age = _PC_SEAT_DONE;
        return;
    }
    if (moves && !p->sunk && (was == 0) != (door == 0)) {
        slam(m, door > 0 ? PC_SOUND_DOOR_OPEN : PC_SOUND_DOOR_CLOSE,
             door > 0 ? -5.0f : -6.0f);
    }
    if (changed) {
        m->seat_age = moves && seat == IN ? IN_START : 0;
        m->driven = false;
    } else if (m->seat_age < _PC_SEAT_DONE) {
        m->seat_age++;
    }
    if (seat == ON_FOOT) {
        if (m->seat_age == 0) {
            _pc_queue_shot(m, (PC_SOUND)(PC_SOUND_ENGINE_STOP + van),
                           PC_VOICE_ENGINE, van == 3 ? -13.0f : -12.0f, 1.0f);
        } else if (!moves && m->seat_age == OUT_OPEN) {
            slam(m, PC_SOUND_DOOR_OPEN, -5.0f);
        } else if (!moves && m->seat_age == OUT_CLOSE) {
            slam(m, PC_SOUND_DOOR_CLOSE, -6.0f);
        }
        return;
    }
    m->driven = m->driven || p->throttle != 0.0f;
    if (!moves && m->seat_age == 0) {
        slam(m, PC_SOUND_DOOR_OPEN, -5.0f);
    } else if (!moves && m->seat_age == IN_CLOSE) {
        slam(m, PC_SOUND_DOOR_CLOSE, -6.0f);
    } else if (m->seat_age == IN_START) {
        _pc_queue_shot(m, (PC_SOUND)(PC_SOUND_ENGINE_START + van),
                       PC_VOICE_ENGINE, van == 3 ? -10.0f : -9.0f, 1.0f);
    }
}

float _pc_get_start_gain(const PC_SOUND_MIX *m, const PC_WORLD *w,
                         PC_ENGINE_SOUND *e)
{
    /* Of each van's file: the first burn, the revs' peak and their fall. */
    static const float burns[4] = {0.56f, 0.72f, 0.62f, 0.44f};
    static const float tops[4] = {1650.0f, 1450.0f, 1700.0f, 1800.0f};
    static const float falls[4] = {0.22f, 0.26f, 0.22f, 0.24f};
    const int van = get_van(w);
    const float burn = burns[van];
    const float t = (float)(m->seat_age - IN_START) * _PC_STEP_S;

    if (m->seat_age >= _PC_SEAT_DONE || t >= burn + 0.74f) {
        return 1.0f;
    }
    if (!m->driven) { /* else the model takes over, for good */
        e->rpm = e->target =
            t < burn ? 0.0f /* the tachometer rests until it fires */
                     : 850.0f + (tops[van] - 850.0f) *
                                    expf(-fmaxf(t - burn - 0.16f, 0.0f) /
                                         falls[van]);
    }
    return sqrtf(_pc_smooth(burn + 0.30f, burn + 0.74f, t));
}

float _pc_get_stop_gain(const PC_SOUND_MIX *m, float gain)
{
    const int left = STOP_STEPS - m->seat_age;

    return left > 0 ? gain * (float)(left - 1) / (float)left : 0.0f;
}
