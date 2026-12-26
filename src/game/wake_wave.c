/* A bow wave at an age: where its ends have drifted to, and how it fades. */
#include <string.h>

#include "tracks_internal.h"

#define DRIFT 0.45f /* 1/s, of a wave's points */

/* Where an end of a wave is now; its age in s. */
static float place_end(const PC_TRACKS *t, const PC_WAVE_POINT *p,
                       PC_VEC2 out)
{
    const float age = (float)(t->step - p->born) * _PC_STEP_S;
    const float k = (1.0f - expf(-DRIFT * age)) / DRIFT;

    out[0] = p->at[0] + p->velocity[0] * k;
    out[1] = p->at[1] + p->velocity[1] * k;
    return age;
}

bool pc_get_wave(const PC_TRACKS *t, int index, PC_QUAD *out)
{
    const PC_WAVE *wave = &t->waves[index];
    float dx, dy, length;
    int i;

    memset(out, 0, sizeof(*out));
    for (i = 0; i < 2; i++) {
        const float age = place_end(t, &wave->ends[i], out->at[i]);

        if (i == 1 && age >= wave->life) {
            return false;
        }
        out->width[i] = _pc_mix(wave->from, wave->to,
                                _pc_clamp(age / wave->life, 0.0f, 1.0f));
        out->strength[i] = wave->ends[i].strength *
                           _pc_smooth(1.0f, 0.35f, age / wave->life) *
                           _pc_smooth(0.0f, 0.08f, age);
        out->z[i] = wave->z;
    }
    dx = out->at[1][0] - out->at[0][0];
    dy = out->at[1][1] - out->at[0][1];
    length = hypotf(dx, dy);
    if (length <= 0.0f) {
        return false;
    }
    /* The crest of the picture, its top, outwards. */
    for (i = 0; i < 2; i++) {
        out->side[i][0] = (float)wave->side * dy / length;
        out->side[i][1] = -(float)wave->side * dx / length;
    }
    out->row = wave->row;
    out->column = wave->column;
    out->top = wave->top;
    return true;
}

void _pc_keep_waves_wet(PC_TRACKS *t, const PC_WORLD *w)
{
    int i;

    for (i = (int)(t->step % 8); i < PC_MAX_WAVES; i += 8) {
        PC_WAVE *wave = &t->waves[i];
        PC_VEC2 at;
        float age;

        if (wave->life <= 0.0f || wave->ashore) {
            continue;
        }
        age = place_end(t, &wave->ends[0], at);
        if (!_pc_is_wet(w, at[0], at[1], true)) {
            wave->life = fminf(wave->life, age + 0.25f);
            wave->ashore = true;
        }
    }
}
