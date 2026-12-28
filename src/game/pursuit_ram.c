/* How the police go straight at the player: they ram him and cut him off. */
#include <math.h>

#include "people_internal.h"

#define SLOW 40.0f     /* pixels/s of his: slower, it goes for where he is */
#define FASTEST 120.0f /* pixels/s straight at him, */
#define FASTER 70.0f   /* or so much faster than he; */
#define TURNING 60.0f  /* less with him to its side */
#define LEAD 0.3f      /* s: it goes to where he will be, or farther ahead: */
#define MOST_LEAD 1.0f /* beside him, that is before his nose */
#define TOUCHING 41.0f /* pixels between their middles, nose to tail */
/*
 * Pixels/s slower than he for a moment once it has hit him, to hit again: glued
 * to him it would crush him against the next wall.
 */
#define RECOIL 40.0f
#define BEFORE 35.0f   /* pixels: so far before him it blocks him, */
#define BLOCKING 40.0f /* pixels/s slower than he, */
#define CREEPING 10.0f /* but no less than this */
#define SIGHT 150.0f   /* pixels ahead that it looks for walls */
#define TURN 20.0f     /* degrees at a time to go round something, */
#define TURNS 8        /* so many times, to each side by turns */
#define FREE 50.0f     /* pixels/s: slower, something is in the way */
#define LAST_ROUND 80.0f /* pixels from his van: up to here it goes round */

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

/* True if it goes his way, in front of him. */
static bool is_before(const PC_POLYGON *shape, const PC_VEC2 at,
                      const PC_VEC2 going, float his)
{
    const float angle = shape->angle / _PC_DEGREES;

    return (shape->center[0] - at[0]) * going[0] +
                   (shape->center[1] - at[1]) * going[1] >
               BEFORE * his &&
           cosf(angle) * going[0] + sinf(angle) * going[1] > 0.7f * his;
}

/* Onto his line, slower than he. */
static void block(PC_WORLD *w, int index, const PC_VEC2 at,
                  const PC_VEC2 going, float his, PC_CONTROLS *controls)
{
    const float *from = w->traffic.cars[index].vehicle.collider.center;
    const float ahead = ((from[0] - at[0]) * going[0] +
                         (from[1] - at[1]) * going[1]) / his + SIGHT / 2.0f;
    const PC_VEC2 to = {at[0] + going[0] / his * ahead,
                        at[1] + going[1] / his * ahead};

    _pc_drive_toward(w, index, to, SIGHT, fmaxf(his - BLOCKING, CREEPING),
                     controls);
}

/* No faster than this, whatever side it meets him with: he is to survive it. */
static float get_ram_speed(const PC_WORLD *w, const PC_TRAFFIC_CAR *car,
                           const PC_VEC2 at, const PC_VEC2 going)
{
    const float *from = car->vehicle.collider.center;
    const float dx = at[0] - from[0], dy = at[1] - from[1];
    const float away = fmaxf(hypotf(dx, dy), 1.0f);
    const float leaving = (dx * going[0] + dy * going[1]) / away;
    const float ram = car->vehicle.knock > 0.0f ? -RECOIL : _pc_get_ram(w);

    return _pc_get_firm_speed(_pc_get_braking(w, (int)(car - w->traffic.cars)),
                              fmaxf(leaving + ram, CREEPING), away - TOUCHING);
}

float _pc_get_arrival_speed(const PC_WORLD *w, int index)
{
    PC_VEC2 at, going;

    _pc_get_player_motion(w, at, going);
    if (!_pc_is_hunting(w, index) || hypotf(going[0], going[1]) > SLOW) {
        return _PC_NO_HIT;
    }
    return get_ram_speed(w, &w->traffic.cars[index], at, going);
}

void _pc_pursue(PC_WORLD *w, int index, float offset, PC_CONTROLS *controls)
{
    PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const PC_POLYGON *shape = &car->vehicle.collider;
    const float angle = shape->angle / _PC_DEGREES;
    const float own = car->vehicle.velocity[0] * car->vehicle.ppu;
    PC_VEC2 at, going;
    float dx, dy, away, his, lead, most;

    if (!car->homing) {
        _pc_rejoin(w, index, offset, controls);
        return;
    }
    if (_pc_is_cornered_by(w, index)) { /* it waits for him to give up */
        car->target_speed = own > CREEPING ? CREEPING / 2.0f : 0.0f;
        car->still = car->reversing = 0;
        return;
    }
    _pc_get_player_motion(w, at, going);
    his = hypotf(going[0], going[1]);
    most = _pc_is_hunting(w, index) ? get_ram_speed(w, car, at, going)
                                    : _PC_NO_HIT;
    if (_pc_is_hunting(w, index) && his > SLOW &&
        is_before(shape, at, going, his)) {
        block(w, index, at, going, his, controls);
        return;
    }
    away = hypotf(at[0] - shape->center[0], at[1] - shape->center[1]);
    lead = fminf(LEAD + away / (FASTEST + his), MOST_LEAD);
    at[0] += lead * going[0];
    at[1] += lead * going[1];
    away = hypotf(at[0] - shape->center[0], at[1] - shape->center[1]);
    /* Nearer, he is what is in the way. */
    if (away > (_pc_is_hunting(w, index) ? LAST_ROUND : SIGHT)) {
        go_round(w, index, away, at);
    }
    dx = at[0] - shape->center[0];
    dy = at[1] - shape->center[1];
    most = fminf(most, dx * cosf(angle) + dy * sinf(angle) > 0.7f * away
                           ? fmaxf(FASTEST, his + FASTER)
                           : TURNING);
    /* As far as it needs to stop: off the road there are walls behind him. */
    _pc_drive_toward(w, index, at,
                     fmaxf(fminf(away, SIGHT),
                           own * own / (2.0f * _PC_DUTY_BRAKING)),
                     most, controls);
}
