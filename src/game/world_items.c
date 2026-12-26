/* The items: the player takes those he drives over. */
#include <math.h>
#include <string.h>

#include "world_internal.h"

#define BACK_STEPS 7200 /* one minute, until a taken one is there again */
#define REACH 10.0f     /* pixels from the van's sides to an item's middle */
#define LAND 9.0f       /* and no farther above or below the land: a metre */
#define FUEL 0.5f
#define REPAIR 0.5f

void _pc_add_items(PC_WORLD *w, const PC_LEVEL *level)
{
    memcpy(w->items, level->items, sizeof(w->items));
    w->item_count = level->item_count;
}

static bool is_over(const PC_WORLD *w, const PC_VEC2 at)
{
    const PC_FLEET_VEHICLE *size = &pc_fleet[w->car_damage.kind];
    const float turn = w->car.collider.angle / _PC_DEGREES;
    const float x = at[0] - w->car.collider.center[0];
    const float y = at[1] - w->car.collider.center[1];
    const float c = cosf(turn), s = sinf(turn);

    return fabsf(x * c + y * s) < size->length / 2.0f + REACH &&
           fabsf(y * c - x * s) < size->width / 2.0f + REACH;
}

void _pc_step_items(PC_WORLD *w)
{
    int i;

    if (w->sail_steps > 0 && --w->sail_steps == 0) {
        w->sails = false;
    }
    for (i = 0; i < w->item_count; i++) {
        PC_ITEM *item = &w->items[i];

        if (item->wait > 0) {
            item->wait--;
            continue;
        }
        /* Not from the water under a bridge, nor in the air. */
        if (fabsf(w->car_z) > LAND || !is_over(w, item->at)) {
            continue;
        }
        item->wait = BACK_STEPS;
        switch (item->kind) {
        case PC_ITEM_FUEL:
            w->fuel = fminf(w->fuel + FUEL, 1.0f);
            break;
        case PC_ITEM_WRENCH:
            _pc_repair_player(w, REPAIR);
            break;
        case PC_ITEM_HELM:
            if (!w->sails || w->sail_steps > 0) { /* the trial has no end */
                w->sails = true;
                w->sail_steps = PC_SAIL_STEPS;
            }
            break;
        default:
            break;
        }
    }
}
