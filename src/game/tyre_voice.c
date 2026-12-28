/* What each ground sounds like under a tyre, and which of its samples. */
#include "sound_internal.h"

#define SHUFFLE_STEPS 60 /* 0.5 s off a ground before another of its three */

/* What a ground's slip loop does; the pitch goes from low to high with hot. */
static const struct {
    PC_SOUND slip;
    int variants;
    float slip_db, low, high;
    float roll_db; /* of the same loop; 0: none */
} grounds[PC_TYRE_GROUNDS] = {
    [PC_TYRE_HARD] = {PC_SOUND_TYRE_SQUEAL, 1, -8.0f, 0.0f, 0.0f, 0.0f},
    [PC_TYRE_PLANKS] = {PC_SOUND_TYRE_SQUEAL, 1, -12.0f, 0.0f, 0.0f, 0.0f},
    [PC_TYRE_GRAVEL] = {PC_SOUND_TYRE_GRAVEL, 3, -8.0f, 0.9f, 1.15f, -18.0f},
    [PC_TYRE_EARTH] = {PC_SOUND_TYRE_DIRT, 3, -11.0f, 0.9f, 1.1f, -22.0f},
    [PC_TYRE_SAND] = {PC_SOUND_TYRE_DIRT, 3, -13.0f, 0.7f, 0.85f, -24.0f},
    [PC_TYRE_GRASS] = {PC_SOUND_TYRE_SOFT, 1, -11.0f, 0.9f, 1.1f, -24.0f},
    [PC_TYRE_CROP] = {PC_SOUND_TYRE_SOFT, 1, -11.0f, 0.9f, 1.1f, -24.0f},
    [PC_TYRE_MUD] = {PC_SOUND_TYRE_SOFT, 1, -9.0f, 0.65f, 0.85f, -20.0f},
    [PC_TYRE_ICE] = {PC_SOUND_TYRE_ROLL, 1, -14.0f, 1.4f, 1.6f, 0.0f},
    [PC_TYRE_WATER] = {PC_SOUND_TYRE_SPLASH, 1, 0.0f, 0.8f, 1.2f, -10.0f},
};

void pc_get_tyre_voice(PC_TYRE_GROUND ground, float slip, float speed,
                       bool braking, PC_TYRE_VOICE *out)
{
    const PC_SLIP_RULE *rule = &pc_slip_rules[ground];
    const float hot = _pc_smooth(rule->from, rule->to, slip);
    const float pace = _pc_smooth(1.5f, 10.0f, speed);
    const bool hard = ground == PC_TYRE_HARD || ground == PC_TYRE_PLANKS;
    float gain = 0.0f;

    out->slip = grounds[ground].slip;
    out->variants = grounds[ground].variants;
    if (slip > rule->from && ground != PC_TYRE_WATER) {
        gain = _pc_gain(grounds[ground].slip_db) *
               _pc_mix(rule->least, 1.0f, hot);
    }
    if (hard) {
        gain *= _pc_smooth(1.5f, 10.0f, speed + slip);
        out->slip_pitch = _pc_clamp(0.85f + 0.035f * slip, 0.85f, 1.3f) *
                          (braking ? 0.92f : 1.0f);
    } else {
        out->slip_pitch =
            _pc_mix(grounds[ground].low, grounds[ground].high,
                    ground == PC_TYRE_WATER ? pace : hot);
    }
    if (grounds[ground].roll_db < 0.0f) {
        gain = fmaxf(gain, _pc_gain(grounds[ground].roll_db) * pace);
    }
    out->slip_gain = gain;
    out->roll_gain = hard || ground == PC_TYRE_ICE
                         ? _pc_gain(-16.0f) * _pc_smooth(1.5f, 25.0f, speed)
                         : 0.0f;
    out->roll_pitch = _pc_clamp(0.6f + speed / 37.0f, 0.6f, 1.5f);
}

/*
 * The sample to play: of three, the second the first time, then any but the
 * last, chosen when the wheels come onto the ground.
 */
PC_SOUND _pc_pick_tyre(PC_SOUND_MIX *m, PC_TYRE_VARIANTS *v,
                     const PC_TYRE_VOICE *voice)
{
    const int on = voice->variants < 3 ? -1
                   : voice->slip == PC_SOUND_TYRE_GRAVEL ? 0 : 1;
    int i;

    for (i = 0; i < 2; i++) {
        if (i != on) {
            v->away[i] += v->away[i] < SHUFFLE_STEPS;
        }
    }
    if (on < 0) {
        return voice->slip;
    }
    if (v->chosen[on] == 0) {
        v->chosen[on] = 2;
    } else if (v->away[on] >= SHUFFLE_STEPS) {
        const int step = _pc_get_sound_random(&m->random) < 0.5f ? 1 : 2;

        v->chosen[on] = (v->chosen[on] - 1 + step) % 3 + 1;
    }
    v->away[on] = 0;
    return (PC_SOUND)(voice->slip + v->chosen[on] - 1);
}
