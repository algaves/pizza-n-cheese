/*
 * The signs left of the instrument (DESIGN.md, "Power-up signs"), the one that
 * began first nearest to it: sailing, with a lit bulb for each twelfth of the
 * time left, and cooking, whose bulbs fill. Each blinks as it ends.
 */
#include "instrument_internal.h"

#define SIGN_X -120.0f /* the first's middle: left of the instrument, */
#define SIGN_Y 50.0f   /* and on the screen's lower edge */
#define SIGN_GAP 68.0f
#define BULBS 12
#define ENDING 1200 /* steps: sailing blinks in the last ten seconds, */
#define BLINK 60    /* twice in one */

static void draw_sign(const _PC_DIAL *d, int slot, PC_HUD picture, int bulbs)
{
    const float x = SIGN_X - SIGN_GAP * (float)slot;
    int i;

    _pc_put_dial(d, picture, x, SIGN_Y);
    for (i = 0; i < bulbs && i < BULBS; i++) {
        const float a = 23.5f * (i - 5.5f) * _PC_DEG_TO_RAD;

        _pc_put_dial(d, PC_HUD_SIGN_BULB, x + 25.2f * sinf(a),
                     SIGN_Y - 8.0f - 25.2f * cosf(a));
    }
}

static bool is_cooking(const PC_DELIVERY *job)
{
    return job->state != PC_JOB_NONE &&
           job->oven_age < job->oven_steps + PC_OVEN_READY_STEPS;
}

int _pc_count_signs(const PC_WORLD *w)
{
    const PC_PLAYER *p = &w->players[0];

    return (p->sail_steps > 0) + is_cooking(&p->delivery);
}

void _pc_draw_signs(const _PC_DIAL *d, const PC_WORLD *w)
{
    const PC_PLAYER *p = &w->players[0];
    const PC_DELIVERY *job = &p->delivery;
    const bool sails = p->sail_steps > 0;
    const bool cooks = is_cooking(job);
    /* Which began first, by how long each has been there. */
    const bool cook_first =
        cooks && (!sails || job->oven_age > PC_SAIL_STEPS - p->sail_steps);

    if (sails) {
        const int left = p->sail_steps;
        const bool lit = left > ENDING || left / (BLINK / 2) % 2 == 0;

        draw_sign(d, cook_first ? 1 : 0,
                  lit ? PC_HUD_SIGN_SAIL : PC_HUD_SIGN_SAIL_OFF,
                  lit ? (int)ceilf((float)BULBS * left / PC_SAIL_STEPS) : 0);
    }
    if (cooks) {
        const int over = job->oven_age - job->oven_steps;
        const bool lit = over < 0 || over / (BLINK / 2) % 2 == 0;
        const int bulbs = over < 0 ? BULBS * job->oven_age / job->oven_steps
                                   : BULBS;

        draw_sign(d, sails && !cook_first ? 1 : 0,
                  lit ? PC_HUD_SIGN_COOK : PC_HUD_SIGN_COOK_OFF,
                  lit ? bulbs : 0);
    }
}
