/* Whether a junction can be passed without stopping on it. */
#include <math.h>

#include "boat_internal.h"
#include "people_internal.h"
#include "world_internal.h"

#define GAP 10.0f      /* pixels between two that wait */
#define TAKEN 52.0f    /* pixels of a lane that each vehicle takes, at least */
#define BETWEEN 8.0f   /* and what a long one takes besides its length */
#define OVER 3.0f      /* pixels longer than its lane: its tail may stick out */
#define SIDE_ROOM 2.0f

static bool is_held(const PC_TRAFFIC_CAR *car, int turn)
{
    int i;

    for (i = 0; i < car->held_count; i++) {
        if (car->held[i] == turn) {
            return true;
        }
    }
    return false;
}

float _pc_get_least_lane(PC_FLEET_KIND kind)
{
    return fmaxf(PC_LEAST_LANE, pc_fleet[kind].length - OVER);
}

bool _pc_get_request(const PC_TRAFFIC_MAP *map, const PC_TRAFFIC_CAR *car,
                     _PC_REQUEST *out)
{
    /* Tracks alternate: a lane, a turn, a lane. */
    int i = car->route[0] < map->lane_count ? 1 : 0, k;
    float start = -car->along;

    while (i < PC_MAX_ROUTE && is_held(car, car->route[i])) {
        i += 2;
    }
    if (i + 1 >= PC_MAX_ROUTE) {
        return false;
    }
    for (k = 0; k < i; k++) {
        start += map->tracks[car->route[k]].length;
    }
    out->lane = i > 0 ? car->route[i - 1] : -1;
    out->turn = car->route[i];
    out->exit = car->route[i + 1];
    out->left = start - pc_fleet[car->kind].length / 2.0f;
    out->reach = start + map->tracks[out->turn].length;

    return true;
}

/* True if it has left its track, far enough not to be in the way there. */
static bool is_beside(const PC_TRAFFIC_MAP *map, const PC_TRAFFIC_CAR *car)
{
    const float *center = car->vehicle.collider.center;
    PC_VEC2 at, way;

    if (car->state == PC_TRAFFIC_DRIVING) {
        return false;
    }
    pc_get_track_point(map, car->route[0], car->along, at, way);
    return hypotf(center[0] - at[0], center[1] - at[1]) >
           pc_fleet[car->kind].length / 2.0f + GAP;
}

/* Pixels free at the start of the exit, once those on their way are in. */
static float get_exit_room(const PC_TRAFFIC *t, int index, int exit)
{
    float room = t->map.tracks[exit].length;
    float coming = 0.0f;
    int i, k;

    for (i = 0; i < t->count; i++) {
        const PC_TRAFFIC_CAR *car = &t->cars[i];
        float tail = car->along - pc_fleet[car->kind].length / 2.0f - GAP;

        if (i == index || is_beside(&t->map, car)) {
            continue;
        }
        if (car->route[0] == exit) {
            /* One that drives off makes room while this one comes. */
            if (is_held(car, car->route[1])) {
                tail += fmaxf(car->vehicle.velocity[0] * car->vehicle.ppu,
                              0.0f);
            }
            room = fminf(room, tail);
            continue;
        }
        for (k = 0; k < car->held_count; k++) {
            if (t->map.tracks[car->held[k]].next == exit) {
                coming += fmaxf(TAKEN, pc_fleet[car->kind].length + BETWEEN);
            }
        }
    }
    return room - coming;
}

/*
 * True if it fits in the exit. A lane too short for it will do when empty: it
 * keeps its turn until its tail is in.
 */
static bool has_exit_room(const PC_TRAFFIC *t, int index, int exit)
{
    return get_exit_room(t, index, exit) >=
           fminf(_pc_get_least_lane(t->cars[index].kind) - 1.0f,
                 t->map.tracks[exit].length);
}

/* True if people are on a crossing of the turn, whoever waits. */
static bool is_walked(const PC_WORLD *w, const PC_TRACK *turn)
{
    const PC_WALK_MAP *map = &w->people.map;
    int i;

    if (w->people.wanted == 0) {
        return false;
    }
    for (i = map->junction_first[turn->junction];
         i < map->junction_first[turn->junction + 1]; i++) {
        if ((map->crossings[i].turns >> turn->turn & 1) &&
            w->people.use[i].on > 0) {
            return true;
        }
    }
    return false;
}

bool _pc_is_way_obstructed(const PC_WORLD *w, int index, const _PC_REQUEST *r)
{
    const PC_TRAFFIC *t = &w->traffic;
    const PC_TRAFFIC_CAR *car = &t->cars[index];
    const PC_FLEET_VEHICLE *size = &pc_fleet[car->kind];
    const float half = size->width / 2.0f + SIDE_ROOM;
    const float from = size->length / 2.0f;
    _PC_PIECE pieces[_PC_MAX_PIECES];
    const _PC_PIECE *hit = NULL;
    const int count = _pc_get_path(
        &t->map, car, r->reach + _pc_get_least_lane(car->kind) - 1.0f, pieces);
    int i;

    /* One on duty does not wait at its line for the player: it dodges him. */
    /* Nor one that is going round him. */
    if (car->duty == PC_DUTY_NONE && fabsf(car->aim) < 12.0f &&
        !_pc_is_player_below(w, car->vehicle.collider.center)) {
        _pc_sweep_path(pieces, count, from, half, &w->players[0].car.collider,
                       &hit);
    }
    for (i = 0; i < PC_WORLD_BODY_COUNT && hit == NULL; i++) {
        _pc_sweep_path(pieces, count, from, half, &w->bodies[i].shape, &hit);
    }
    for (i = 0; i < w->parked_count && hit == NULL; i++) {
        _pc_sweep_path(pieces, count, from, half, &w->parked[i].shape, &hit);
    }
    for (i = 0; i < t->count && hit == NULL; i++) {
        const PC_TRAFFIC_CAR *other = &t->cars[i];

        /*
         * The turns of those who drive are told by what they hold; the rest
         * may lie anywhere, whatever track they were on.
         */
        if (i != index &&
            (other->state != PC_TRAFFIC_DRIVING ||
             (other->held_count == 0 &&
              other->route[0] >= t->map.lane_count))) {
            _pc_sweep_path(pieces, count, from, half,
                           &other->vehicle.collider, &hit);
        }
    }
    return hit != NULL;
}

bool _pc_is_way_open(const PC_WORLD *w, int index, const _PC_REQUEST *r)
{
    const PC_TRAFFIC *t = &w->traffic;
    const bool rushing = _pc_is_rushing(w, index);

    if (r->lane >= 0 && !_pc_has_leave(w, index, r->lane, r->turn)) {
        return false;
    }
    if (rushing) { /* it may pass who stands in the exit */
        return !is_walked(w, &t->map.tracks[r->turn]) &&
               (_pc_get_pass(&t->map, r->exit, -1) != 0.0f ||
                has_exit_room(t, index, r->exit)) &&
               !_pc_is_way_obstructed(w, index, r);
    }
    /*
     * It waits for people before its line, those on the exit's crossing too:
     * already on the turn it would be in everybody's way.
     */
    if (r->lane >= 0 && !_pc_is_turn_clear(w, t->map.tracks[r->turn].junction,
                                           t->map.tracks[r->turn].turn)) {
        return false;
    }
    return has_exit_room(t, index, r->exit) &&
           !_pc_is_way_obstructed(w, index, r);
}

PC_LAMP _pc_get_lane_lamp(const PC_TRAFFIC *t, int lane)
{
    const PC_TRACK *track = &t->map.tracks[lane];

    return track->phase < 0
               ? PC_LAMP_GREEN
               : pc_get_lamp(t->map.junctions[track->junction].controller,
                             track->phase, t->step);
}
