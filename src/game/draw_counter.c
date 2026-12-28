/*
 * The instrument's counter (DESIGN.md, "Instrument"): m:ss left of the order
 * that the guide points to, red in its last ten seconds; the shutter closes it
 * while there is none.
 */
#include "instrument_internal.h"

#define ATLAS 68.0f /* px of digits.png: cells of 6, then the colon's 2 */
#define RED 10      /* seconds */

static void put_cell(const _PC_DIAL *d, PC_HUD picture, float x, float from,
                     float width)
{
    _pc_put_part(d, picture, x, 64.0f, width, 10.0f, from / ATLAS, 0.0f,
                 (from + width) / ATLAS, 1.0f);
}

void _pc_draw_time_left(const _PC_DIAL *d, const PC_WORLD *w)
{
    const PC_PLAYER *p = &w->players[0];
    const int order = pc_get_delivery_order(&p->delivery);
    PC_HUD digits;
    int left;

    if (p->delivery.state != PC_JOB_DELIVERING || order < 0) {
        _pc_put_dial(d, PC_HUD_SHUTTER, 21.5f, 64.0f);
        return;
    }
    left = (p->delivery.orders[order].left + 119) / 120; /* steps to s */
    left = left > 599 ? 599 : left;
    digits = left <= RED ? PC_HUD_DIGITS_RED : PC_HUD_DIGITS;
    put_cell(d, digits, 14.5f, 6.0f * (float)(left / 60), 6.0f);
    put_cell(d, digits, 18.5f, 66.0f, 2.0f);
    put_cell(d, digits, 22.5f, 6.0f * (float)(left % 60 / 10), 6.0f);
    put_cell(d, digits, 28.5f, 6.0f * (float)(left % 10), 6.0f);
}
