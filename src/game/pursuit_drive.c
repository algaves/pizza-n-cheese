/*
 * How the police follow the player: along the lanes with the siren's right of
 * way, and off them when he is near and leaves them, stops or turns back, or
 * to ram his van. pursuit_ram.c drives them there.
 */
#include <math.h>

#include "people_internal.h"

#define PLAN 120        /* steps from one plan of its way to the next */
#define CLOSE 260.0f    /* pixels: from here on it may leave its lane, */
#define KEEP 400.0f     /* and stays off it up to here; */
#define FAR_OFF 600.0f  /* or both from here if he is off the roads: */
#define OFF_LANE 45.0f  /* so many pixels from any track */
#define SLOW 40.0f      /* pixels/s of his */
#define RAM_FROM 160.0f /* pixels: it leaves its lane for his van anyway, */
#define RAM_KEEP 260.0f /* up to here */

/* Times what the traffic has: it keeps up with every delivery vehicle. */
#define POWER 2.4f
#define FORCE 1.45f
#define GRIP 1.35f
#define BRAKES 1.3f

void _pc_tune_pursuit(PC_HANDLING *h)
{
    h->engine_power *= POWER;
    h->engine_force *= FORCE;
    h->friction *= GRIP;
    h->brake_force *= BRAKES;
}

static bool may_home(const PC_WORLD *w, const PC_TRAFFIC_CAR *car)
{
    const PC_POLYGON *shape = &car->vehicle.collider;
    const float angle = shape->angle / _PC_DEGREES;
    const bool off = w->events.wanted.off_lane > OFF_LANE;
    PC_VEC2 at, going;
    bool ram;
    float dx, dy;

    _pc_get_player_motion(w, at, going);
    dx = at[0] - shape->center[0];
    dy = at[1] - shape->center[1];
    ram = _pc_is_hunting(w, (int)(car - w->traffic.cars)) &&
          hypotf(dx, dy) < (car->homing ? RAM_KEEP : RAM_FROM);
    if (hypotf(dx, dy) > (off ? FAR_OFF : car->homing ? KEEP : CLOSE)) {
        return false;
    }
    /* Going its way along the road, he is followed better from the lane. */
    return (ram || off || hypotf(going[0], going[1]) < SLOW ||
            dx * cosf(angle) + dy * sinf(angle) < 0.0f) &&
           _pc_is_in_reach(w) && _pc_is_line_open(w, car, at);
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
    } else if (!homing &&
               (car->homing ||
                (car->state == PC_TRAFFIC_KNOCKED &&
                 _pc_is_hunting(w, index)) ||
                (car->state == PC_TRAFFIC_REJOINING &&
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
