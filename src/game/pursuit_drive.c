/*
 * How the police follow the player: along the lanes with the siren's right of
 * way, and off them when he is near and leaves them, stops or turns back.
 */
#include <math.h>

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
#define TURN 20.0f     /* degrees at a time to go round something, */
#define TURNS 8        /* so many times, to each side by turns */
#define FREE 50.0f     /* pixels/s: slower, something is in the way */
#define LEAD 0.3f      /* s: it goes to where he will be */

static bool may_home(const PC_WORLD *w, const PC_TRAFFIC_CAR *car)
{
    const PC_PLAYER *p = &w->players[0];
    const PC_POLYGON *shape = &car->vehicle.collider;
    const float angle = shape->angle / _PC_DEGREES;
    const bool off = p->wanted.off_lane > OFF_LANE;
    PC_VEC2 at, going;
    float dx, dy;

    _pc_get_player_motion(p, at, going);
    dx = at[0] - shape->center[0];
    dy = at[1] - shape->center[1];
    if (hypotf(dx, dy) > (off ? FAR_OFF : car->homing ? KEEP : CLOSE)) {
        return false;
    }
    /* Going its way along the road, he is followed better from the lane. */
    return (off || hypotf(going[0], going[1]) < SLOW ||
            dx * cosf(angle) + dy * sinf(angle) < 0.0f) &&
           _pc_is_in_reach(w, p) && _pc_is_line_open(w, car, at);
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

/*
 * Turns to, a place so far away, to the side where the way there is free: the
 * direction nearest to the straight one that lets it go fast.
 */
static void go_round(const PC_WORLD *w, int index, float away, PC_VEC2 to)
{
    const float *from = w->traffic.cars[index].vehicle.collider.center;
    const float angle = atan2f(to[1] - from[1], to[0] - from[0]);
    int i;

    for (i = 0; i <= TURNS; i++) {
        const float turn = (float)((i + 1) / 2) * TURN / _PC_DEGREES;
        const float side = angle + (i % 2 == 0 ? turn : -turn);
        const _PC_PIECE piece = {{from[0], from[1]},
                                 {cosf(side), sinf(side)},
                                 0.0f,
                                 fminf(away, SIGHT),
                                 0.0f};

        if (_pc_look_along(w, index, &piece) >= FREE) {
            to[0] = from[0] + piece.way[0] * away;
            to[1] = from[1] + piece.way[1] * away;
            return;
        }
    }
}

void _pc_pursue(PC_WORLD *w, int index, float offset, PC_CONTROLS *controls)
{
    const PC_PLAYER *p = &w->players[0];
    PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const PC_POLYGON *shape = &car->vehicle.collider;
    const float angle = shape->angle / _PC_DEGREES;
    PC_VEC2 at, going;
    float dx, dy, away;

    if (!car->homing) {
        _pc_rejoin(w, index, offset, controls);
        return;
    }
    if (_pc_is_cornered_by(w, p, index)) { /* it waits for him to give up */
        car->target_speed = 0.0f;
        car->still = car->reversing = 0;
        return;
    }
    _pc_get_player_motion(p, at, going);
    at[0] += LEAD * going[0];
    at[1] += LEAD * going[1];
    away = hypotf(at[0] - shape->center[0], at[1] - shape->center[1]);
    if (away > SIGHT) { /* nearer, he is what is in the way */
        go_round(w, index, away, at);
    }
    dx = at[0] - shape->center[0];
    dy = at[1] - shape->center[1];
    _pc_drive_toward(w, index, at, fminf(away, SIGHT),
                     dx * cosf(angle) + dy * sinf(angle) > 0.7f * away
                         ? FASTEST
                         : TURNING,
                     controls);
}
