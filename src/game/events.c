/* When an emergency event starts, which vehicles it borrows, when it ends. */
#include <math.h>
#include <string.h>

#include "people_internal.h"

/* Steps of 1/120 s. */
#define LEAST_PAUSE 7200   /* a minute from one to the next, */
#define PAUSE_MORE 10800   /* and up to so many more */
#define FIRST 3600         /* the first one comes sooner */
#define AGAIN 600          /* no way fitted: it tries again */
#define STANDING 2400      /* then one out of sight gives up */
#define LONGEST 14400      /* the same, however it goes */
#define SHOWN 2400         /* that the police stay with who they caught */

#define HIDDEN 900.0f /* pixels from the camera: nobody sees it change */
#define GONE 1800.0f  /* its siren is not heard any more */
#define SLACK 2.0f    /* s that it may miss the player by, more each try */

void _pc_init_events(PC_WORLD *w, bool on)
{
    PC_EVENTS *e = &w->events;

    memset(e, 0, sizeof(*e));
    e->on = on;
    e->random = 46;
    e->next_step = FIRST + _pc_get_random(&e->random) % FIRST;
}

static float get_away(const PC_WORLD *w, int car)
{
    const PC_PLAYER *p = &w->players[0];
    const float *at = w->traffic.cars[car].vehicle.collider.center;

    return hypotf(at[0] - p->view.position[0], at[1] - p->view.position[1]);
}

int _pc_find_spare(const PC_WORLD *w)
{
    float farthest = HIDDEN;
    int i, found = -1;

    for (i = 0; i < w->traffic.count; i++) {
        const PC_TRAFFIC_CAR *car = &w->traffic.cars[i];

        if (car->duty == PC_DUTY_NONE && car->sea_steps == 0 &&
            get_away(w, i) > farthest) {
            farthest = get_away(w, i);
            found = i;
        }
    }
    return found;
}

/* Vehicle number n of the event takes its place on the way. */
static void enlist(PC_WORLD *w, int n, int slot, float along)
{
    static const PC_FLEET_KIND fugitives[] = {
        PC_FLEET_HATCHBACK, PC_FLEET_FAMILIAR, PC_FLEET_WAGON, PC_FLEET_SUV};
    PC_EVENTS *e = &w->events;
    PC_EMERGENCY *now = &e->now;
    PC_TRAFFIC_CAR *car = &w->traffic.cars[slot];
    PC_FLEET_KIND kind;
    int paint = 0;

    now->cars[n] = slot;
    now->kinds[n] = (int)car->kind;
    now->paints[n] = car->paint;
    now->borrowed[n] = true;
    car->duty = PC_DUTY_RESPONDER;
    kind = now->kind == PC_EMERGENCY_AMBULANCE ? PC_FLEET_AMBULANCE
                                               : PC_FLEET_FIRE_ENGINE;
    if (now->kind == PC_EMERGENCY_CHASE && n == 0) {
        kind = fugitives[_pc_get_random(&e->random) % 4];
        paint = (int)(_pc_get_random(&e->random) % PC_PAINTS);
        car->duty = PC_DUTY_FUGITIVE;
    } else if (now->kind == PC_EMERGENCY_CHASE) {
        kind = PC_FLEET_POLICE;
        car->duty = PC_DUTY_PURSUER;
    }
    _pc_place_traffic(w, slot, kind, paint, now->way[0],
                      along - (float)n * _PC_EVENT_APART);
    _pc_keep_way(w, slot);
}

static bool start_event(PC_WORLD *w)
{
    PC_EVENTS *e = &w->events;
    PC_EMERGENCY *now = &e->now;
    const int kind = 1 + (int)(_pc_get_random(&e->random) % 3);
    const int count = kind == PC_EMERGENCY_CHASE
                          ? 2 + (int)(_pc_get_random(&e->random) % 2)
                          : 1;
    _PC_EVENT_WAY way;
    int slots[PC_EVENT_CARS], i, k;

    if (!_pc_find_event_way(w, count, SLACK + (float)e->tries, &way)) {
        return false;
    }
    for (i = 0; i < count; i++) {
        slots[i] = _pc_find_spare(w);
        if (slots[i] < 0) {
            break;
        }
        w->traffic.cars[slots[i]].duty = PC_DUTY_RESPONDER; /* taken */
    }
    if (i < count) {
        for (k = 0; k < i; k++) {
            w->traffic.cars[slots[k]].duty = PC_DUTY_NONE;
        }
        return false;
    }
    memset(now, 0, sizeof(*now));
    now->kind = (uint8_t)kind;
    now->car_count = count;
    now->began = w->traffic.step;
    now->meet = way.meet;
    now->due = way.due;
    now->way_count = way.count;
    memcpy(now->way, way.tracks, (size_t)way.count * sizeof(now->way[0]));
    for (i = 0; i < count; i++) {
        enlist(w, i, slots[i], way.along);
    }
    return true;
}

/* It is over, seen or not: they drive on as anyone does, or whoever
 * stays to watch keeps their lane shut. Their looks are taken back later. */
static void let_go(PC_WORLD *w)
{
    const PC_EMERGENCY *now = &w->events.now;
    int i;

    for (i = 0; i < now->car_count; i++) {
        PC_TRAFFIC_CAR *car = &w->traffic.cars[now->cars[i]];

        if (car->duty != PC_DUTY_NONE) {
            car->duty = PC_DUTY_NONE;
            car->aim = 0.0f;
            car->stood = 0; /* or it would back away from the kerb at once */
            car->still = 0;
        }
    }
}

static bool may_leave(const PC_WORLD *w, int slot)
{
    const PC_PLAYER *p = &w->players[0];
    const PC_EMERGENCY *now = &w->events.now;
    const PC_TRAFFIC_CAR *car = &w->traffic.cars[slot];
    const uint32_t step = w->traffic.step;
    const float away = get_away(w, slot);

    if (now->kind == PC_EMERGENCY_PURSUIT) {
        return p->wanted.on
                   ? away > HIDDEN && _pc_is_wreck(w, slot)
                   : away > HIDDEN || car->sea_steps >= PC_SINK_STEPS;
    }
    if (car->sea_steps >= PC_SINK_STEPS || away > GONE) { /* not to be seen */
        return true;
    }
    if (away <= HIDDEN) {
        return false;
    }
    if (p->wanted.on) { /* the police is needed elsewhere */
        return true;
    }
    if (now->caught) {
        return step - now->caught_at > SHOWN;
    }
    return car->stood > STANDING || car->state == PC_TRAFFIC_STUCK ||
           step - now->began > LONGEST;
}

void _pc_step_events(PC_WORLD *w)
{
    PC_PLAYER *p = &w->players[0];
    PC_EVENTS *e = &w->events;
    PC_EMERGENCY *now = &e->now;
    const PC_WANTED *wanted = &p->wanted;
    const uint32_t step = w->traffic.step;
    int i, left = 0;

    if (!e->on || w->traffic.count == 0) {
        return;
    }
    _pc_step_wanted(w, p);
    if (now->kind == PC_EMERGENCY_NONE) {
        if (step >= e->next_step && !wanted->on) {
            const bool started = start_event(w);

            e->tries = started ? 0 : e->tries + 1;
            e->next_step = step + AGAIN; /* set again when it ends */
        }
        return;
    }
    if (now->kind == PC_EMERGENCY_CHASE) {
        _pc_step_chase(w);
    }
    /* The player's own chase ends any other event, and lasts while it is on. */
    if (now->kind == PC_EMERGENCY_PURSUIT
            ? !wanted->on
            : wanted->on || (now->caught && step - now->caught_at > SHOWN)) {
        let_go(w);
    }
    for (i = 0; i < now->car_count; i++) {
        PC_TRAFFIC_CAR *car = &w->traffic.cars[now->cars[i]];

        if (now->borrowed[i] && may_leave(w, now->cars[i])) {
            now->borrowed[i] = false;
            car->duty = PC_DUTY_NONE;
            car->aim = 0.0f;
            _pc_change_vehicle(w, now->cars[i], (PC_FLEET_KIND)now->kinds[i],
                               now->paints[i]);
        }
        left += now->borrowed[i];
    }
    if (left == 0 && !(now->kind == PC_EMERGENCY_PURSUIT && wanted->on)) {
        now->kind = PC_EMERGENCY_NONE;
        e->next_step =
            step + LEAST_PAUSE + _pc_get_random(&e->random) % PAUSE_MORE;
    }
}
