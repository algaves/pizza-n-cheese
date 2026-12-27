/* Out of the van and back in: what PC_WORLD.asked does without a boat. */
#include <math.h>
#include <string.h>

#include "boat_internal.h"
#include "walker_internal.h"
#include "world_internal.h"

#define SLOW 3.0f   /* km/h: the van must all but stand */
#define REACH 24.0f /* px from its sides, to get in */
#define LEVEL 9.0f  /* px of height: the van is on the ground there */

/*
 * Beside each delivery vehicle's driver's door, px to its nose and to its
 * right: DESIGN.md, "Getting in and out".
 */
static void get_door_side(PC_FLEET_KIND kind, PC_VEC2 out)
{
    static const float stand[PC_FLEET_KINDS][2] = {
        [PC_FLEET_DELIVERY_A] = {-2.0f, -13.5f},
        [PC_FLEET_DELIVERY_B] = {-8.0f, -12.0f},
        [PC_FLEET_DELIVERY_C] = {4.5f, -12.5f},
        [PC_FLEET_DELIVERY_D] = {-7.0f, -12.5f}};

    out[0] = stand[kind][0];
    out[1] = stand[kind][1];
}

static bool is_standing(const PC_WORLD *w)
{
    const float *car = w->car.collider.center;
    const PC_TERRAIN_MAP map = pc_get_world_map(w);

    return pc_get_player_speed(w) < SLOW && !pc_is_aboard(w) &&
           !_pc_is_airborne(w) &&
           pc_get_terrain_at(&map, car[0], car[1]) != PC_TERRAIN_SEA &&
           fabsf(w->car_z - pc_get_height(&w->heights, car[0], car[1])) <=
               LEVEL;
}

bool pc_get_out(PC_WORLD *w)
{
    PC_WALKER *walker = &w->walker;
    PC_PERSON *p = &walker->person;
    const float *car = w->car.collider.center;
    const float angle = w->car.collider.angle / _PC_DEGREES;
    const float c = cosf(angle), s = sinf(angle);
    _PC_MOVERS movers;
    PC_VEC2 stand;
    int side;

    if (pc_is_on_foot(w) || !is_standing(w)) {
        return false;
    }
    memset(p, 0, sizeof(*p));
    p->kind = PC_PERSON_COURIER_WOMAN;
    _pc_find_movers(w, &movers);
    get_door_side((PC_FLEET_KIND)w->car_damage.kind, stand);
    for (side = 0; side < 2; side++, stand[1] = -stand[1]) {
        const PC_VEC2 at = {car[0] + c * stand[0] - s * stand[1],
                            car[1] + s * stand[0] + c * stand[1]};

        if (!_pc_can_walk(w, &movers, car, at)) {
            continue;
        }
        p->alive = true;
        p->state = PC_PERSON_WALKING;
        p->move = PC_MOVE_STAND;
        p->random = 1;
        p->place[0] = p->before[0] = at[0];
        p->place[1] = p->before[1] = at[1];
        _pc_turn_person(p, w->car.collider.angle + (side == 0 ? -90.0f : 90.0f),
                        360.0f);
        walker->seat = PC_SEAT_ON_FOOT;
        walker->start_steps = walker->held_steps = 0;
        walker->speed = 0.0f;
        walker->z = pc_get_height(&w->heights, at[0], at[1]);
        return true;
    }
    return false;
}

/* A parked one is on the land, all but still. */
static bool is_parked_van(const PC_WORLD *w, int i)
{
    const PC_BODY *body = &w->parked[i];
    const float *at = body->shape.center;

    return _pc_is_van((PC_FLEET_KIND)w->parked_damage[i].kind) &&
           hypotf(body->velocity[0], body->velocity[1]) <
               SLOW / 3.6f * w->handling.pixels_per_meter &&
           fabsf(pc_get_height(&w->heights, at[0], at[1])) <= LEVEL;
}

/*
 * Into the nearest delivery vehicle in reach: his own, or a parked one, which
 * then becomes his. His own is left parked, so it must be on the land too.
 */
static void get_in(PC_WORLD *w)
{
    PC_PERSON *p = &w->walker.person;
    const bool standing = is_standing(w);
    const bool leaves = standing && fabsf(w->car_z) <= LEVEL;
    float nearest = REACH;
    int i, found = -2; /* -1 is his own */

    if (p->state != PC_PERSON_WALKING) {
        return;
    }
    if (standing && fabsf(w->walker.z - w->car_z) <= LEVEL &&
        _pc_get_shape_distance(&w->car.collider, p->place) <= nearest) {
        nearest = _pc_get_shape_distance(&w->car.collider, p->place);
        found = -1;
    }
    for (i = 0; leaves && fabsf(w->walker.z) <= LEVEL && i < w->parked_count;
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
    if (found >= 0) {
        _pc_swap_van(w, found);
    }
    p->alive = false;
    w->walker.seat = PC_SEAT_DRIVING;
    w->walker.speed = 0.0f;
    w->walker.start_steps = PC_START_STEPS;
}

void _pc_use_request(PC_WORLD *w)
{
    w->swapped = false;
    if (!w->asked) {
        return;
    }
    w->asked = false;
    if (pc_is_on_foot(w)) {
        get_in(w);
    } else if (!_pc_use_boat(w)) {
        pc_get_out(w);
    }
}
