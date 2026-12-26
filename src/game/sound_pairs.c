/*
 * Against repeats, per pair of things: the first hit sounds, then the pair is
 * silent for 0.3 s, but for one of over twice the severity, and opens again
 * after 0.15 s without hits.
 */
#include "sound_internal.h"

#define SHUT_STEPS 36
#define OPEN_STEPS 18

static bool same(PC_HIT_REF a, PC_HIT_REF b)
{
    return a.type == b.type && a.index == b.index;
}

PC_SOUND_PAIR *_pc_find_pair(PC_SOUND_MIX *m, const PC_HIT *h)
{
    int i;

    for (i = 0; i < PC_SOUND_PAIRS; i++) {
        PC_SOUND_PAIR *p = &m->pairs[i];

        if (p->used && ((same(p->a, h->a) && same(p->b, h->b)) ||
                        (same(p->a, h->b) && same(p->b, h->a)))) {
            return p;
        }
    }
    return NULL;
}

bool _pc_may_pair_sound(PC_SOUND_PAIR *p, float s)
{
    if (p == NULL || (p->age >= SHUT_STEPS && p->quiet >= OPEN_STEPS)) {
        return true;
    }
    return !p->louder && s > 2.0f * p->severity;
}

void _pc_remember_pair(PC_SOUND_MIX *m, PC_SOUND_PAIR *p, const PC_HIT *h,
                     float s)
{
    const bool louder = p != NULL &&
                        !(p->age >= SHUT_STEPS && p->quiet >= OPEN_STEPS);
    int i;

    if (p == NULL) { /* a free one, or the one that sounded longest ago */
        p = &m->pairs[0];
        for (i = 0; i < PC_SOUND_PAIRS; i++) {
            if (!m->pairs[i].used) {
                p = &m->pairs[i];
                break;
            }
            if (m->pairs[i].age > p->age) {
                p = &m->pairs[i];
            }
        }
    }
    *p = (PC_SOUND_PAIR){h->a, h->b, s, 0, 0, true, louder};
}
