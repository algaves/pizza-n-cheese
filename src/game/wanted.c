/* The police's chase of the player: when they come, and how it ends. */
#include <math.h>

#include "people_internal.h"

/* Steps of 1/120 s. */
#define LONE 1800     /* 15 s with no police near: he got away */
#define HELD 240      /* 2 s standing beside one: he is caught */
#define LONGEST 14400 /* 2 min since the last offence: they give up */
#define CALL_AGAIN 60 /* no lane would do: they try again */

#define NEAR 600.0f   /* pixels, between middles */
#define BESIDE 120.0f /* nose to tail they are 41 apart, or one more between */
#define STANDING 5.0f /* km/h */
#define FINE 30       /* of his money, or what he has */
#define LOW 4.0f      /* pixels under the land: a car cannot follow there */

bool _pc_is_in_reach(const PC_WORLD *w, const PC_PLAYER *p)
{
    PC_VEC2 at;

    pc_get_player_place(p, at);
    if (pc_is_aboard(p) ||
        pc_get_world_height(w, at[0], at[1], false) < -LOW) {
        return false;
    }
    return pc_is_on_foot(p) ||
           (p->sea_steps == 0 && !pc_is_player_low(w, p));
}

/* How far a police car that can still drive is, or INFINITY. */
static float get_away(const PC_WORLD *w, const PC_PLAYER *p, int index)
{
    const PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    PC_VEC2 at;

    if (car->duty != PC_DUTY_PURSUER || car->state == PC_TRAFFIC_STUCK) {
        return INFINITY;
    }
    pc_get_player_place(p, at);
    return hypotf(car->vehicle.collider.center[0] - at[0],
                  car->vehicle.collider.center[1] - at[1]);
}

bool _pc_is_cornered_by(const PC_WORLD *w, const PC_PLAYER *p, int index)
{
    return (pc_is_on_foot(p) || pc_get_player_speed(p) < STANDING) &&
           get_away(w, p, index) < BESIDE && _pc_is_in_reach(w, p);
}

bool _pc_is_wreck(const PC_WORLD *w, int index)
{
    return w->traffic_damage[index].engine >= 1.0f ||
           w->traffic.cars[index].sea_steps > 0;
}

static void end_chase(PC_WORLD *w, PC_PLAYER *p, PC_WANTED_END how)
{
    PC_WANTED *wanted = &p->wanted;

    wanted->on = false;
    wanted->offence_count = 0;
    wanted->end = (uint8_t)how;
    wanted->ended = w->traffic.step;
    wanted->fine = 0;
    if (how == PC_WANTED_CAUGHT) {
        wanted->fine = p->delivery.money < FINE ? p->delivery.money : FINE;
        p->delivery.money -= wanted->fine;
    }
}

void _pc_step_wanted(PC_WORLD *w, PC_PLAYER *p)
{
    PC_WANTED *wanted = &p->wanted;
    const PC_EMERGENCY *now = &w->events.now;
    const uint32_t step = w->traffic.step;
    int i, there = 0;
    bool near = false, cornered = false;

    if (!wanted->on) {
        return;
    }
    for (i = 0; now->kind == PC_EMERGENCY_PURSUIT && i < now->car_count; i++) {
        if (now->borrowed[i]) {
            /* Those of the last chase may still be about. */
            w->traffic.cars[now->cars[i]].duty = PC_DUTY_PURSUER;
            there += !_pc_is_wreck(w, now->cars[i]);
            near = near || get_away(w, p, now->cars[i]) < NEAR;
            cornered = cornered || _pc_is_cornered_by(w, p, now->cars[i]);
        }
    }
    if (there < wanted->police && step % CALL_AGAIN == 0 &&
        (now->kind == PC_EMERGENCY_NONE ||
         now->kind == PC_EMERGENCY_PURSUIT)) {
        _pc_call_police(w);
    }
    if (now->kind == PC_EMERGENCY_NONE || now->kind == PC_EMERGENCY_PURSUIT) {
        wanted->away = near && _pc_is_in_reach(w, p) ? 0 : wanted->away + 1;
    }
    wanted->beside = cornered ? wanted->beside + 1 : 0;
    if (wanted->beside >= HELD) {
        end_chase(w, p, PC_WANTED_CAUGHT);
    } else if (wanted->away >= LONE || step - wanted->last > LONGEST) {
        end_chase(w, p, PC_WANTED_ESCAPED);
    }
}
