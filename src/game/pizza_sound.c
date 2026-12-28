/*
 * The pizzas, from what the delivery tells of each step.
 * docs/plans/audio.md, "Deliveries".
 */
#include "sound_internal.h"

#define LOSS_STEPS 30 /* 0.25 s after the crash */
#define SEA_STEPS 120 /* 1 s into the sea, when nobody drives out any more */

static void play(PC_SOUND_MIX *m, PC_SOUND sample, float db)
{
    _pc_queue_shot(m, sample, PC_VOICE_PIZZA, db, 1.0f);
}

void _pc_step_pizza_sound(PC_SOUND_MIX *m, const PC_WORLD *w)
{
    const PC_PLAYER *p = &w->players[0];
    const PC_DELIVERY *d = &p->delivery;

    /* A cut: the tow has no sound, and the sea's has played. */
    if (p->sunk) {
        m->lost_wait = 0;
        return;
    }
    if (p->sea_steps == SEA_STEPS && d->pizzas > 0 && !pc_is_on_foot(p)) {
        play(m, PC_SOUND_PIZZA_LOST_SEA, -12.0f);
    }
    if (m->lost_wait > 0) { /* once, however many follow */
        if (--m->lost_wait == 0) {
            play(m, _pc_pick_variant(m, PC_SOUND_PIZZA_LOST, 2), -5.0f);
        }
    } else if (d->lost) {
        m->lost_wait = LOSS_STEPS;
    }
    if (d->rang) { /* it has arrived: at a door, or on the beach */
        _pc_queue_shot(m,
                       d->on_beach ? PC_SOUND_HAND_BELL : PC_SOUND_DOORBELL,
                       PC_VOICE_BELL, -6.0f, 1.0f);
    }
    if (d->tossed) {
        _pc_queue_shot(m, PC_SOUND_PIZZA_TOSS, PC_VOICE_BELL, -8.0f, 1.0f);
    }
    if (d->loaded) {
        play(m, PC_SOUND_PIZZA_LOAD, -6.0f);
    } else if (d->dropped) {
        play(m, _pc_pick_variant(m, PC_SOUND_PIZZA_DELIVER, 2), -6.0f);
    } else if (d->late && !d->lost) {
        play(m, PC_SOUND_PIZZA_LATE, -10.0f);
    }
}
