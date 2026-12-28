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

bool _pc_is_near_player(const PC_WORLD *w, const PC_VEC2 at, float reach)
{
    const PC_PLAYER *p = &w->players[0];
    const PC_FLEET_VEHICLE *size = &pc_fleet[p->car_damage.kind];
    const float turn = p->car.collider.angle / _PC_DEGREES;
    const float x = at[0] - p->car.collider.center[0];
    const float y = at[1] - p->car.collider.center[1];
    const float c = cosf(turn), s = sinf(turn);

    return fabsf(x * c + y * s) < size->length / 2.0f + reach &&
           fabsf(y * c - x * s) < size->width / 2.0f + reach;
}

/* True if the nose, the middle or the tail of the player's is over the area. */
bool _pc_is_on_area(const PC_WORLD *w, const PC_SERVICE *s)
{
    const PC_PLAYER *p = &w->players[0];
    const PC_POLYGON *car = &p->car.collider;
    const float half = pc_fleet[p->car_damage.kind].length / 2.0f;
    const float turn = car->angle / _PC_DEGREES;
    int i;

    for (i = -1; i <= 1; i++) {
        const PC_VEC2 point = {
            car->center[0] + half * (float)i * cosf(turn),
            car->center[1] + half * (float)i * sinf(turn)};
        PC_VEC2 at;

        pc_get_service_offset(s, point, at);
        if (at[0] >= s->from && at[0] <= s->to &&
            fabsf(at[1]) <= s->half_width) {
            return true;
        }
    }
    return false;
}

void _pc_step_items(PC_WORLD *w)
{
    PC_PLAYER *p = &w->players[0];
    int i;

    if (p->sail_steps > 0 && --p->sail_steps == 0) {
        p->sails = false;
    }
    for (i = 0; i < w->item_count; i++) {
        PC_ITEM *item = &w->items[i];

        if (item->wait > 0) {
            item->wait--;
            continue;
        }
        /* Not from the water under a bridge, nor in the air. */
        if (fabsf(p->car_z) > LAND || !_pc_is_near_player(w, item->at, REACH)) {
            continue;
        }
        item->wait = BACK_STEPS;
        switch (item->kind) {
        case PC_ITEM_FUEL:
            p->fuel = fminf(p->fuel + FUEL, 1.0f);
            break;
        case PC_ITEM_WRENCH:
            _pc_repair_player(w, REPAIR);
            break;
        case PC_ITEM_HELM:
            if (!p->sails || p->sail_steps > 0) { /* the trial has no end */
                p->sails = true;
                p->sail_steps = PC_SAIL_STEPS;
            }
            break;
        default:
            break;
        }
    }
}
