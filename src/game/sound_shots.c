/* The one-shots: their variants, the three crash voices and the others'. */
#include "sound_internal.h"

PC_SOUND _pc_pick_variant(PC_SOUND_MIX *m, PC_SOUND first, int variants)
{
    const int last = m->last[first] - 1;
    const int from = last < 0 ? variants : variants - 1;
    int pick = (int)(_pc_get_sound_random(&m->random) * (float)from);

    if (pick >= from) {
        pick = from - 1;
    }
    if (last >= 0 && pick >= last) {
        pick++;
    }
    m->last[first] = pick + 1;
    return (PC_SOUND)(first + pick);
}

void _pc_queue_shot(PC_SOUND_MIX *m, PC_SOUND sample, int voice, float db,
                    float pitch)
{
    if (m->shot_count < PC_SOUND_QUEUE) {
        m->shots[m->shot_count++] = (PC_SOUND_SHOT){
            sample, voice, _pc_gain(db), pitch, false, {0.0f, 0.0f}};
    }
}

bool _pc_play_shot(PC_SOUND_MIX *m, PC_SOUND sample, float gain, float pitch,
                   const float *at, bool player)
{
    PC_SOUND_SHOT *shot;
    int worst = 0, i;

    for (i = 1; i < PC_CRASH_VOICES; i++) {
        const PC_CRASH_VOICE *a = &m->crashes[i], *b = &m->crashes[worst];

        if (b->left > 0.0f &&
            (a->left <= 0.0f || (b->player && !a->player) ||
             (a->player == b->player && a->gain < b->gain))) {
            worst = i;
        }
    }
    if (m->shot_count >= PC_SOUND_QUEUE || gain <= 0.0f ||
        (m->crashes[worst].left > 0.0f &&
         (player == m->crashes[worst].player
              ? gain <= m->crashes[worst].gain
              : !player))) {
        return false;
    }
    m->crashes[worst] = (PC_CRASH_VOICE){
        pc_get_sound_length(sample) / pitch, gain, player};
    shot = &m->shots[m->shot_count++];
    *shot = (PC_SOUND_SHOT){sample, worst,       gain,
                            pitch,  at != NULL, {0.0f, 0.0f}};
    if (at != NULL) {
        shot->at[0] = at[0];
        shot->at[1] = at[1];
    }
    return true;
}
