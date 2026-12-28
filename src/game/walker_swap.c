/*
 * Another delivery vehicle: the parked one and the player's change places,
 * each with its damage and its fuel.
 */
#include <math.h>

#include "pc/van.h"

#include "world_internal.h"

void _pc_swap_van(PC_WORLD *w, int i)
{
    PC_PLAYER *p = &w->players[0];
    const PC_DAMAGE left = p->car_damage;
    const PC_DAMAGE taken = w->parked_damage[i];
    const PC_FLEET_KIND kind = (PC_FLEET_KIND)taken.kind;
    const float fuel = w->parked_fuel[i];
    const float angle = w->parked[i].shape.angle / _PC_DEGREES;
    const PC_VEC2 way = {cosf(angle), sinf(angle)};
    const PC_VEC2 at = {w->parked[i].shape.center[0],
                        w->parked[i].shape.center[1]};
    const PC_VEC2 behind = {p->car.collider.center[0],
                            p->car.collider.center[1]};
    /* What he carries goes along, as far as it fits; the rest stays behind. */
    const int pizzas = p->delivery.pizzas + w->parked_pizzas[i];
    const int room = pc_get_van(kind)->pizzas;

    _pc_put_parked(w, i, (PC_FLEET_KIND)left.kind, behind,
                   p->car.collider.angle);
    w->parked_damage[i] = left;
    w->parked_fuel[i] = p->fuel;
    p->delivery.pizzas = pizzas < room ? pizzas : room;
    w->parked_pizzas[i] = pizzas - p->delivery.pizzas;

    p->car_damage = taken;
    p->fuel = fuel;
    _pc_stand_vehicle(&p->car, kind, at, way);
    _pc_get_player_handling(&p->handling, kind);
    p->car_z = pc_get_height(&w->heights, at[0], at[1]);
    p->car_vz = 0.0f;
    p->sea_steps = 0;
    p->swapped = true;
}
