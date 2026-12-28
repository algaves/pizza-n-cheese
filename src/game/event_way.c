/* Right of way: what the others do when a vehicle on duty comes. */
#include <math.h>

#include "people_internal.h"

#define PATIENCE 480        /* steps standing: then nobody waits for it, so that
                               what blocks it can move */
#define PINNED 900          /* or in one place, though it backs away and tries
                               again: who would let it by waits for it too */
#define REACH 450.0f        /* pixels before a junction that is kept for it: who
                               is on it needs some 2 s to leave */
#define YIELD 300.0f        /* pixels along the road, ahead of it */
#define CLEAR 75.0f         /* pixels from a lane's start: off the junction */
#define SAME_PLACE 20.0f    /* pixels along, between two lanes' points */
#define LEAST_PASS 19.0f    /* pixels between two middles, side by side */
#define MOST_PASS 27.0f     /* more: there is a median between them */
#define WHOLE_GREEN 480     /* steps that it lasts */
#define LATEST 150          /* steps of amber left, to be over the line by red */
#define HEARD 400.0f        /* pixels to a crossing that nobody starts over */

bool _pc_is_rushing(const PC_WORLD *w, int index)
{
    const PC_TRAFFIC_CAR *car = &w->traffic.cars[index];

    return car->duty != PC_DUTY_NONE && car->state == PC_TRAFFIC_DRIVING &&
           car->stood < PATIENCE &&
           !(car->duty == PC_DUTY_RESPONDER &&
             w->events.now.pinned > PINNED) &&
           !_pc_is_halted(w, index);
}

/* The next of the event's that rushes, from number n; or -1. */
static int find_rushing(const PC_WORLD *w, int n)
{
    const PC_EMERGENCY *now = &w->events.now;

    for (; now->kind != PC_EMERGENCY_NONE && n < now->car_count; n++) {
        if (_pc_is_rushing(w, now->cars[n])) {
            return n;
        }
    }
    return -1;
}

/* How far b's line is right of the middle of a's, or 0 if it is not beside. */
static float get_beside(const PC_TRAFFIC_MAP *map, int a, int b)
{
    const PC_TRACK *t = &map->tracks[b];
    float nearest = SAME_PLACE, right = 0.0f;
    PC_VEC2 at, way;
    int i;

    pc_get_track_point(map, a, map->tracks[a].length / 2.0f, at, way);
    for (i = 0; i < t->count; i++) {
        const PC_TRACK_POINT *p = &map->points[t->first + i];
        const float dx = p->x - at[0], dy = p->y - at[1];
        const float along = fabsf(dx * way[0] + dy * way[1]);

        if (along < nearest) {
            nearest = along;
            right = dy * way[0] - dx * way[1];
        }
    }
    return right;
}

/* True if b goes the other way between the same two junctions. */
static bool is_oncoming(const PC_TRACK *a, const PC_TRACK *b)
{
    return a->road == b->road && a->back != b->back && a->from == b->junction &&
           a->junction == b->from;
}

float _pc_get_pass(const PC_TRAFFIC_MAP *map, int lane, int side)
{
    const PC_TRACK *t = &map->tracks[lane];
    int i;

    for (i = 0; i < map->lane_count; i++) {
        const PC_TRACK *o = &map->tracks[i];

        if (i != lane && o->road == t->road &&
            (is_oncoming(t, o) ||
             (o->from == t->from && o->junction == t->junction))) {
            const float half = get_beside(map, lane, i) / 2.0f;

            if (half * (float)side >= LEAST_PASS &&
                half * (float)side <= MOST_PASS) {
                return half;
            }
        }
    }
    return 0.0f;
}

bool _pc_is_turn_preempted(const PC_WORLD *w, int turn)
{
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    const PC_TRACK *asked = &map->tracks[turn];
    int n, i;

    for (n = find_rushing(w, 0); n >= 0; n = find_rushing(w, n + 1)) {
        const PC_TRAFFIC_CAR *car = &w->traffic.cars[w->events.now.cars[n]];
        float start = -car->along;

        for (i = 0; i < PC_MAX_ROUTE && start < REACH; i++) {
            const PC_TRACK *t = &map->tracks[car->route[i]];

            /* Who is before it in its own lane may go, out of its way. */
            if (t->turn >= 0 && t->junction == asked->junction &&
                t->from != asked->from) {
                return true;
            }
            start += t->length;
        }
    }
    return false;
}

/* True if it cannot pass who waits in the lane: they go, also at a red. */
static bool is_flushed(const PC_WORLD *w, int lane)
{
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    int n, i;

    for (n = find_rushing(w, 0); n >= 0; n = find_rushing(w, n + 1)) {
        const PC_TRAFFIC_CAR *car = &w->traffic.cars[w->events.now.cars[n]];
        float start = -car->along;

        for (i = 0; i < PC_MAX_ROUTE && start < YIELD; i++) {
            if (car->route[i] == lane) {
                return _pc_get_pass(map, lane, -1) == 0.0f;
            }
            start += map->tracks[car->route[i]].length;
        }
    }
    return false;
}

/*
 * True if it has stood at its line for all of a green that others, who cross
 * its turn, have taken: then it passes behind them, at the start of the amber.
 */
static bool may_go_late(const PC_WORLD *w, int index, int lane)
{
    const PC_TRAFFIC *t = &w->traffic;
    const PC_TRAFFIC_CAR *car = &t->cars[index];
    const PC_TRACK *track = &t->map.tracks[lane];
    /* Once it has the turn it does not ask for it any more. */
    const uint32_t since =
        car->arrived != 0 ? car->arrived : car->waited_from;

    return t->step - since > WHOLE_GREEN &&
           _pc_get_lane_lamp(t, lane) == PC_LAMP_AMBER &&
           pc_get_lamp(t->map.junctions[track->junction].controller,
                       track->phase, t->step + LATEST) == PC_LAMP_AMBER;
}

bool _pc_has_leave(const PC_WORLD *w, int index, int lane, int turn)
{
    if (w->events.now.kind != PC_EMERGENCY_NONE) {
        if (_pc_is_rushing(w, index) || is_flushed(w, lane)) {
            return true;
        }
        if (_pc_is_turn_preempted(w, turn)) {
            return false;
        }
    }
    return _pc_get_lane_lamp(&w->traffic, lane) == PC_LAMP_GREEN ||
           may_go_late(w, index, lane);
}

bool _pc_must_make_way(const PC_WORLD *w, int index)
{
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    const PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const int own = car->route[0];
    int n, i;

    /* Never where it blocks a junction. */
    if (w->events.now.kind == PC_EMERGENCY_NONE || own >= map->lane_count ||
        car->held_count > 0 || car->along < CLEAR) {
        return false;
    }
    for (n = find_rushing(w, 0); n >= 0; n = find_rushing(w, n + 1)) {
        const PC_TRAFFIC_CAR *other = &w->traffic.cars[w->events.now.cars[n]];
        float start = -other->along;

        for (i = 0; i < PC_MAX_ROUTE && start < YIELD; i++) {
            const int lane = other->route[i];
            const PC_TRACK *t = &map->tracks[lane];
            float at = -1.0f;

            if (lane == own) {
                at = start + car->along;
            } else if (lane < map->lane_count &&
                       is_oncoming(t, &map->tracks[own]) &&
                       fabsf(get_beside(map, lane, own)) <= 2.0f * MOST_PASS) {
                at = start +
                     t->length * (1.0f - car->along / map->tracks[own].length);
            }
            if (at > 0.0f && at < YIELD && _pc_get_pass(map, lane, -1) != 0.0f) {
                return true;
            }
            start += t->length;
        }
    }
    return false;
}

bool _pc_is_siren_coming(const PC_WORLD *w, int crossing)
{
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    const PC_CROSSING *c = &w->people.map.crossings[crossing];
    int n, i;

    for (n = find_rushing(w, 0); n >= 0; n = find_rushing(w, n + 1)) {
        const PC_TRAFFIC_CAR *car = &w->traffic.cars[w->events.now.cars[n]];
        float start = -car->along;

        for (i = 0; i < PC_MAX_ROUTE && start < HEARD; i++) {
            const PC_TRACK *t = &map->tracks[car->route[i]];

            if (t->turn >= 0 && t->junction == c->junction &&
                (c->turns >> t->turn & 1)) {
                return true;
            }
            start += t->length;
        }
    }
    return false;
}
