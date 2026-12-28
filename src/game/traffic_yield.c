/* The right of way: who may pass a junction, and who waits at its line. */
#include <math.h>

#include "people_internal.h"
#include "world_internal.h"

#define KEPT 11.0f      /* pixels from the nose to the stop line, as others */
#define LEAST_KEPT 1.0f /* swing wide past it, but less on a short lane */
#define FIRM 45.0f      /* pixels/s^2: at amber it stops if it can so */
#define ASK_EARLY 40.0f /* pixels before it would have to brake */
#define TAIL_LEFT 5.0f  /* pixels of its tail still on a turn it has left */
#define CHANGE_MIND 240 /* steps standing at a green light */
#define PATIENCE 3600   /* steps standing, then its exit is kept free */
#define PATIENCE_DUTY 480 /* the same of who holds it up, for one on a call
                             that stands on its turn: each may block the other */
#define GIVE_UP 360     /* steps standing before the line with the right */

void _pc_release_all(PC_TRAFFIC_CAR *car)
{
    car->held_count = 0;
    car->arrived = 0;
}

void _pc_release_passed(const PC_TRAFFIC_MAP *map, PC_TRAFFIC_CAR *car)
{
    const float half = pc_fleet[car->kind].length / 2.0f;
    int i;

    if (car->held_count == 0 || car->held[0] == car->route[0] ||
        car->held[0] == car->route[1]) { /* under it, or the next */
        return;
    }
    if (car->route[0] == map->tracks[car->held[0]].next &&
        car->along < half - TAIL_LEFT) {
        return;
    }
    car->held_count--;
    for (i = 0; i < car->held_count; i++) {
        car->held[i] = car->held[i + 1];
    }
}

static bool do_conflict(const PC_TRAFFIC_MAP *map, int a, int b)
{
    const PC_TRACK *p = &map->tracks[a], *q = &map->tracks[b];

    return p->junction == q->junction && p->conflicts >> q->turn & 1;
}

/*
 * True if the exit is to be left to another, that has waited long for it: a
 * short lane that others fill at its every red is full at its every green.
 */
static bool is_exit_kept(const PC_WORLD *w, int other,
                         const _PC_REQUEST *wanted, int exit)
{
    return wanted->exit == exit &&
           w->traffic.cars[other].still > PATIENCE &&
           !_pc_is_way_obstructed(w, other, wanted);
}

/*
 * True if nobody who conflicts is passing, nor has waited longer and only
 * waits for that.
 */
static bool is_its_turn(const PC_WORLD *w, int index, const _PC_REQUEST *r)
{
    const PC_TRAFFIC *t = &w->traffic;
    const uint32_t arrived = t->cars[index].arrived;
    const int patience = t->cars[index].duty == PC_DUTY_RESPONDER
                             ? PATIENCE_DUTY
                             : PATIENCE;
    _PC_REQUEST wanted;
    int i, k;

    for (i = 0; i < t->count; i++) {
        const PC_TRAFFIC_CAR *other = &t->cars[i];

        if (i == index) {
            continue;
        }
        for (k = 0; k < other->held_count; k++) {
            /* One on its turn without it waits for no holder that is stuck. */
            if (do_conflict(&t->map, r->turn, other->held[k]) &&
                !(r->lane < 0 && other->stood > patience)) {
                return false;
            }
        }
        /* One already on the turn is in the way: it goes first. */
        if (r->lane >= 0 && !_pc_is_rushing(w, index) && other->arrived != 0 &&
            (other->arrived < arrived ||
             (other->arrived == arrived && i < index)) &&
            _pc_get_request(&t->map, other, &wanted) &&
            do_conflict(&t->map, r->turn, wanted.turn) &&
            (_pc_is_way_open(w, i, &wanted) ||
             is_exit_kept(w, i, &wanted, r->exit))) {
            return false;
        }
    }
    return true;
}

/* True if another that has to stop at the same line is nearer to it. */
static bool is_behind(const PC_WORLD *w, int index, const _PC_REQUEST *r)
{
    const PC_TRAFFIC *t = &w->traffic;
    /* It passes the others, where there is room. */
    const bool rushing = r->lane >= 0 && _pc_is_rushing(w, index) &&
                         _pc_get_pass(&t->map, r->lane, -1) != 0.0f;
    _PC_REQUEST other;
    int i;

    for (i = 0; i < t->count; i++) {
        /* One off its lane waits for no line, though it may lie beside it. */
        if (i != index && t->cars[i].state == PC_TRAFFIC_DRIVING &&
            !(rushing && t->cars[i].duty == PC_DUTY_NONE) &&
            _pc_get_request(&t->map, &t->cars[i], &other) &&
            other.lane == r->lane && other.left < r->left) {
            return true;
        }
    }
    return false;
}

/*
 * Before the line with the right to pass, it gives that back if the light has
 * changed and it can still stop, or if something has kept it standing there.
 */
static void reconsider(PC_WORLD *w, int index, float speed)
{
    const PC_TRAFFIC *t = &w->traffic;
    PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const float left = t->map.tracks[car->route[0]].length - car->along -
                       pc_fleet[car->kind].length / 2.0f;
    int i;

    if (car->route[0] >= t->map.lane_count ||
        left <= speed * speed / (2.0f * FIRM) ||
        (car->still <= GIVE_UP &&
         _pc_has_leave(w, index, car->route[0], car->route[1]))) {
        return;
    }
    for (i = 0; i < car->held_count; i++) {
        if (car->held[i] == car->route[1]) {
            car->held_count = i;
            /* It keeps its place, or who faces it takes every green. */
            car->arrived = car->still > GIVE_UP ? 0 : car->waited_from;
        }
    }
}

float _pc_yield(PC_WORLD *w, int index)
{
    PC_TRAFFIC *t = &w->traffic;
    PC_TRAFFIC_CAR *car = &t->cars[index];
    const float speed =
        fmaxf(car->vehicle.velocity[0] * car->vehicle.ppu, 0.0f);
    const float braking = _pc_get_braking(w, index);
    float kept = LEAST_KEPT;
    _PC_REQUEST r;

    reconsider(w, index, speed);
    if (!_pc_get_request(&t->map, car, &r)) {
        return _PC_NO_HIT;
    }
    if (r.left > speed * speed / (2.0f * braking) + ASK_EARLY ||
        is_behind(w, index, &r)) {
        car->arrived = 0;
    } else {
        car->arrived = car->arrived == 0 ? t->step : car->arrived;
        if (car->held_count < PC_MAX_HELD && _pc_is_way_open(w, index, &r) &&
            is_its_turn(w, index, &r)) {
            car->held[car->held_count++] = (uint16_t)r.turn;
            car->waited_from = car->arrived;
            car->arrived = 0;
            car->still = 0;
            if (!_pc_get_request(&t->map, car, &r)) {
                return _PC_NO_HIT;
            }
        } else if (car->still > CHANGE_MIND &&
                   (car->duty == PC_DUTY_NONE ||
                    (car->duty == PC_DUTY_RESPONDER &&
                     !_pc_is_rushing(w, index))) &&
                   r.lane == car->route[0] &&
                   _pc_get_lane_lamp(t, r.lane) == PC_LAMP_GREEN) {
            /* The way it wanted is full: another may not be. */
            _pc_start_route(&t->map, car, r.lane, car->along);
            _pc_leave_way(w, index);
        }
    }
    if (r.lane >= 0) {
        kept = fminf(KEPT, t->map.tracks[r.lane].length -
                               _pc_get_least_lane(car->kind));
    }
    return _pc_get_firm_speed(braking, 0.0f,
                              r.left - fmaxf(kept, LEAST_KEPT));
}
