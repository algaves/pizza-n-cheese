/*
 * How the police follow the player: along the lanes with the siren's right of
 * way, and off them when he is near and leaves them, stops or turns back.
 */
#include <math.h>

#include "pc/collision.h"

#include "people_internal.h"

#define PLAN 120       /* steps from one plan of its way to the next */
#define CLOSE 260.0f   /* pixels: from here on it may leave its lane, */
#define KEEP 400.0f    /* and stays off it up to here; */
#define FAR_OFF 600.0f /* or both from here if he is off the roads: */
#define OFF_LANE 45.0f /* so many pixels from any track */
#define SLOW 40.0f     /* pixels/s of his */
#define FASTEST 120.0f /* pixels/s straight at him, */
#define TURNING 60.0f  /* less with him to its side */
#define SIGHT 150.0f   /* pixels ahead that it looks for walls */
#define LEAD 0.3f      /* s: it goes to where he will be */
#define STRETCH 100.0f /* pixels of the line looked over at a time */
#define SIDE_ROOM 3.0f /* pixels beside it */
#define LOW 4.0f       /* pixels under the land: no way for it */

void _pc_get_player_motion(const PC_WORLD *w, PC_VEC2 at, PC_VEC2 going)
{
    PC_BODY car;

    pc_get_player_place(w, at);
    going[0] = going[1] = 0.0f;
    if (!pc_is_on_foot(w)) {
        pc_load_vehicle_body(&car, &w->car, &w->handling);
        going[0] = car.velocity[0];
        going[1] = car.velocity[1];
    }
}

/* True if the land goes on all the way: only his car has a height. */
static bool is_land(const PC_WORLD *w, const PC_VEC2 from, const PC_VEC2 to)
{
    const int count =
        1 + (int)(hypotf(to[0] - from[0], to[1] - from[1]) / 20.0f);
    int i;

    for (i = 0; i <= count; i++) {
        const float t = (float)i / (float)count;

        if (pc_get_world_height(w, from[0] + (to[0] - from[0]) * t,
                                from[1] + (to[1] - from[1]) * t,
                                false) < -LOW) {
            return false;
        }
    }
    return true;
}

/* True if no wall is between it and him; it goes round posts and trees. */
static bool is_line_clear(const PC_WORLD *w, const PC_TRAFFIC_CAR *car,
                          const PC_VEC2 to)
{
    const float *from = car->vehicle.collider.center;
    const float dx = to[0] - from[0], dy = to[1] - from[1];
    const float length = fmaxf(hypotf(dx, dy), 1.0f);
    const float width = pc_fleet[car->kind].width + 2.0f * SIDE_ROOM;
    PC_VEC2 middle = {from[0] + dx / 2.0f, from[1] + dy / 2.0f};
    PC_HIT_REF refs[_PC_MAX_OBSTACLES];
    PC_POLYGON strip;
    float s;
    int i;

    pc_init_rectangle_polygon(&strip, length, width);
    pc_set_polygon_position(&strip, middle);
    pc_set_polygon_angle(&strip, atan2f(dy, dx) * _PC_DEGREES);
    for (s = STRETCH / 2.0f; s < length + STRETCH / 2.0f; s += STRETCH) {
        const PC_VEC2 at = {from[0] + dx * s / length,
                            from[1] + dy * s / length};
        const int count = _pc_find_obstacles(
            w, at, (STRETCH + width) / 2.0f, refs, _PC_MAX_OBSTACLES);

        for (i = 0; i < count; i++) {
            PC_BODY body;
            PC_VEC2 push;

            if (refs[i].type == PC_HIT_TREE || refs[i].type == PC_HIT_LAMP ||
                refs[i].type == PC_HIT_LIGHT) {
                continue;
            }
            _pc_get_obstacle(w, refs[i], &body);
            if (pc_collide_polygons(&strip, &body.shape, push)) {
                return false;
            }
        }
    }
    return true;
}

static bool may_home(const PC_WORLD *w, const PC_TRAFFIC_CAR *car)
{
    const PC_POLYGON *shape = &car->vehicle.collider;
    const float angle = shape->angle / _PC_DEGREES;
    const bool off = w->events.wanted.off_lane > OFF_LANE;
    PC_VEC2 at, going;
    float dx, dy;

    _pc_get_player_motion(w, at, going);
    dx = at[0] - shape->center[0];
    dy = at[1] - shape->center[1];
    if (hypotf(dx, dy) > (off ? FAR_OFF : car->homing ? KEEP : CLOSE)) {
        return false;
    }
    /* Going its way along the road, he is followed better from the lane. */
    return (off || hypotf(going[0], going[1]) < SLOW ||
            dx * cosf(angle) + dy * sinf(angle) < 0.0f) &&
           _pc_is_in_reach(w) && is_land(w, shape->center, at) &&
           is_line_clear(w, car, at);
}

void _pc_think_pursuit(PC_WORLD *w, int index)
{
    PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    bool homing;

    if (car->state == PC_TRAFFIC_STUCK) {
        car->homing = false;
        return;
    }
    homing = may_home(w, car);
    if (homing && car->state != PC_TRAFFIC_CHASING) {
        car->state = PC_TRAFFIC_CHASING;
        car->state_steps = car->reversing = 0;
        _pc_release_all(car);
    } else if (!homing && (car->homing || (car->state == PC_TRAFFIC_REJOINING &&
                                           car->reversing == 0))) {
        car->state = PC_TRAFFIC_CHASING; /* back, but faster than others */
        _pc_release_all(car);
        _pc_find_track(&w->traffic.map, car);
    }
    if (car->homing != homing ||
        (w->traffic.step + (uint32_t)index) % PLAN < _PC_THINK_STEPS) {
        _pc_plan_pursuit(w, index);
    }
    car->homing = homing;
}

void _pc_pursue(PC_WORLD *w, int index, float offset, PC_CONTROLS *controls)
{
    PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const PC_POLYGON *shape = &car->vehicle.collider;
    const float angle = shape->angle / _PC_DEGREES;
    PC_VEC2 at, going;
    float dx, dy, away;

    if (!car->homing) {
        _pc_rejoin(w, index, offset, controls);
        return;
    }
    if (_pc_is_cornered_by(w, index)) { /* it waits for him to give up */
        car->target_speed = 0.0f;
        car->still = car->reversing = 0;
        return;
    }
    _pc_get_player_motion(w, at, going);
    at[0] += LEAD * going[0];
    at[1] += LEAD * going[1];
    dx = at[0] - shape->center[0];
    dy = at[1] - shape->center[1];
    away = hypotf(dx, dy);
    _pc_drive_toward(w, index, at, fminf(away, SIGHT),
                     dx * cosf(angle) + dy * sinf(angle) > 0.7f * away
                         ? FASTEST
                         : TURNING,
                     controls);
}
