/* Out of the van and back in: what PC_INPUT.seat does without a boat. */
#include <math.h>
#include <string.h>

#include "boat_internal.h"
#include "walker_internal.h"
#include "world_internal.h"

#define SLOW 3.0f   /* km/h: the van must all but stand */
#define REACH 24.0f /* px from its sides, to get in */
#define LEVEL 9.0f  /* px of height: the van is on the ground there */

static bool is_standing(const PC_WORLD *w)
{
    const PC_PLAYER *p = &w->players[0];
    const float *car = p->car.collider.center;
    const PC_TERRAIN_MAP map = pc_get_world_map(w);

    return pc_get_player_speed(w) < SLOW && !pc_is_aboard(w) &&
           !_pc_is_airborne(w) &&
           pc_get_terrain_at(&map, car[0], car[1]) != PC_TERRAIN_SEA &&
           fabsf(p->car_z - pc_get_height(&w->heights, car[0], car[1])) <=
               LEVEL;
}

/* Has a door that can be drawn moving, so that it takes its time. */
static bool is_animated(const PC_WORLD *w, int kind)
{
    return (w->players[0].walker.doors & (1u << kind)) != 0;
}

/* The one chosen at the start. */
static PC_PERSON_KIND courier(const PC_WORLD *w)
{
    return w->players[0].walker.man ? PC_PERSON_COURIER_MAN
                                    : PC_PERSON_COURIER_WOMAN;
}

static void stand_up(PC_WORLD *w, const PC_VEC2 at)
{
    PC_PLAYER *player = &w->players[0];
    PC_PERSON *p = &player->walker.person;

    memset(p, 0, sizeof(*p));
    p->kind = courier(w);
    p->alive = true;
    p->state = PC_PERSON_WALKING;
    p->move = PC_MOVE_STAND;
    p->random = 1;
    p->place[0] = p->before[0] = at[0];
    p->place[1] = p->before[1] = at[1];
    player->walker.start_steps = 0;
    player->walker.speed = 0.0f;
}

bool pc_get_out(PC_WORLD *w)
{
    PC_PLAYER *player = &w->players[0];
    PC_WALKER *walker = &player->walker;
    PC_PERSON *p = &walker->person;
    const float *car = player->car.collider.center;
    _PC_MOVERS movers;
    PC_VEC2 stand, at;
    int side;

    if (pc_is_on_foot(w) || !is_standing(w)) {
        return false;
    }
    p->kind = courier(w); /* whose radius the room is for */
    _pc_find_movers(w, &movers);
    for (side = 0; side < 2; side++) {
        _pc_get_door_point((PC_FLEET_KIND)player->car_damage.kind, side,
                           _PC_DOOR_STAND, stand);
        _pc_place_beside(car, player->car.collider.angle, stand, at);
        if (!_pc_can_walk(w, &movers, car, at)) {
            continue;
        }
        stand_up(w, at);
        _pc_turn_person(
            p, player->car.collider.angle + (side == 0 ? -90.0f : 90.0f),
            360.0f);
        walker->seat = PC_SEAT_ON_FOOT;
        walker->z = pc_get_height(&w->heights, at[0], at[1]);
        return true;
    }
    return false;
}

/* The same through the door, if the kind has one to show. */
static void get_out(PC_WORLD *w)
{
    PC_PLAYER *p = &w->players[0];
    const PC_FLEET_KIND kind = (PC_FLEET_KIND)p->car_damage.kind;
    _PC_MOVERS movers;
    PC_VEC2 stand, at;
    int side;

    if (!is_animated(w, kind)) {
        pc_get_out(w);
        return;
    }
    if (!is_standing(w)) {
        return;
    }
    p->walker.person.kind = courier(w);
    p->walker.carrying = p->delivery.pizzas > 0; /* the room depends on it */
    _pc_find_movers(w, &movers);
    side = _pc_choose_door(w, &movers, &p->car.collider, kind, 0);
    if (side < 0) {
        return;
    }
    _pc_get_door_point(kind, side, _PC_DOOR_SEAT, stand);
    _pc_place_beside(p->car.collider.center, p->car.collider.angle, stand, at);
    stand_up(w, at);
    _pc_begin_getting_out(w, side);
}

/* A parked one is on the land, all but still. */
static bool is_parked_van(const PC_WORLD *w, int i)
{
    const PC_BODY *body = &w->parked[i];
    const float *at = body->shape.center;

    return _pc_is_van((PC_FLEET_KIND)w->parked_damage[i].kind) &&
           hypotf(body->velocity[0], body->velocity[1]) <
               SLOW / 3.6f * w->players[0].handling.pixels_per_meter &&
           fabsf(pc_get_height(&w->heights, at[0], at[1])) <= LEVEL;
}

/*
 * Into the nearest delivery vehicle in reach: his own, or a parked one, which
 * then becomes his. His own is left parked, so it must be on the land too.
 */
static void get_in(PC_WORLD *w)
{
    PC_PLAYER *player = &w->players[0];
    PC_PERSON *p = &player->walker.person;
    const bool standing = is_standing(w);
    const bool leaves = standing && fabsf(player->car_z) <= LEVEL;
    float nearest = REACH;
    int i, found = -2; /* -1 is his own */

    if (p->state != PC_PERSON_WALKING) {
        return;
    }
    if (standing && fabsf(player->walker.z - player->car_z) <= LEVEL &&
        _pc_get_shape_distance(&player->car.collider, p->place) <= nearest) {
        nearest = _pc_get_shape_distance(&player->car.collider, p->place);
        found = -1;
    }
    for (i = 0;
         leaves && fabsf(player->walker.z) <= LEVEL && i < w->parked_count;
         i++) {
        const float away =
            _pc_get_shape_distance(&w->parked[i].shape, p->place);

        if (away <= nearest && is_parked_van(w, i)) {
            nearest = away;
            found = i;
        }
    }
    if (found == -2) {
        return;
    }
    player->walker.carrying = player->delivery.pizzas > 0;
    if (is_animated(w, found < 0 ? (int)player->car_damage.kind
                                 : (int)w->parked_damage[found].kind)) {
        const PC_POLYGON *van =
            found < 0 ? &player->car.collider : &w->parked[found].shape;
        const PC_FLEET_KIND kind = (PC_FLEET_KIND)(
            found < 0 ? player->car_damage.kind : w->parked_damage[found].kind);
        const float a = van->angle / _PC_DEGREES;
        /* The nearer door: the left of who sits in it is y < 0. */
        const int near = cosf(a) * (p->place[1] - van->center[1]) -
                                     sinf(a) * (p->place[0] - van->center[0]) >
                                 0.0f;
        _PC_MOVERS movers;
        int side;

        _pc_find_movers(w, &movers);
        side = _pc_choose_door(w, &movers, van, kind, near);
        if (side < 0) {
            return;
        }
        if (found >= 0) {
            _pc_swap_van(w, found);
        }
        _pc_begin_getting_in(w, side);
        return;
    }
    if (found >= 0) {
        _pc_swap_van(w, found);
    }
    p->alive = false;
    player->walker.seat = PC_SEAT_DRIVING;
    player->walker.speed = 0.0f;
    player->walker.start_steps = PC_START_STEPS;
}

void _pc_use_seat(PC_WORLD *w, bool asked)
{
    PC_PLAYER *p = &w->players[0];
    p->swapped = false;
    if (!asked) {
        return;
    }
    if (p->walker.seat == PC_SEAT_ON_FOOT) {
        get_in(w);
    } else if (p->walker.seat == PC_SEAT_DRIVING && !_pc_use_boat(w)) {
        get_out(w);
    }
}
