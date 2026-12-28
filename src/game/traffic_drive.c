/* The pedals and the wheel of a vehicle that follows its route. */
#include <math.h>

#include "pc/ground.h"

#include "people_internal.h"
#include "world_internal.h"

#define PEDAL 0.08f       /* throttle per pixel/s of difference */
#define BACK 2.0f         /* how much it steers against being off its track */
/*
 * On duty it goes much faster and from line to line. There BACK makes it
 * swing past the line and off the road: from STEADY pixels/s on it steers to
 * the line alone.
 */
#define STEADY 90.0f
#define UNSTEADY 45.0f    /* pixels/s: slower, as the others */
#define FARTHER 0.3f      /* and looks so many pixels ahead more, per pixel/s */
#define LOCKED 0.9f       /* of the steering: in a curve it has no more left, */
#define EASE 8.0f         /* and slows by so many pixels/s at a time */
#define CREEP 3.0f        /* pixels/s: asked for less, it stops */
#define HOLD 6.0f         /* pixels/s: slower, the handbrake holds it */
#define AIM 14.0f         /* pixels ahead of its middle where it steers to, */
#define IMPATIENT 60      /* steps standing, after the player */
#define PULL_OVER 7.0f    /* pixels to the curb, for a siren */
#define CURB_CLEAR 26.0f /* pixels beside its way: with people there it does not */
#define AIM_TIME 0.2f     /* and s of travel more: shorter follows closer */

void _pc_get_traffic_handling(PC_HANDLING *h, PC_FLEET_KIND kind)
{
    float k;

    pc_init_handling(h); /* not the player's, which is an arcade one */
    /* A heavier one drives the same, and only hits harder. */
    k = pc_fleet[kind].mass / h->mass;
    h->mass = pc_fleet[kind].mass;
    h->inertia *= k;
    h->front_stiffness *= k;
    h->rear_stiffness *= k;
    h->engine_force *= k;
    h->engine_power *= k;
    h->brake_force *= k;
    h->drag *= k;
    h->rolling *= k;
    h->max_wheel_angle = 45.0f; /* the tightest turns need it */
}

/* The slowest of what the curves and what is ahead ask for. */
static float choose_speed(PC_WORLD *w, int index)
{
    const PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    _PC_PIECE pieces[_PC_MAX_PIECES];
    const int count =
        _pc_get_path(&w->traffic.map, car, _PC_SIGHT, pieces);
    float speed = _pc_look_past(w, index, pieces, count);
    int i;

    for (i = 0; i < count; i++) {
        speed = fminf(speed,
                      _pc_get_braking_speed(pieces[i].speed, pieces[i].start));
    }
    return speed;
}

/* Steers the rear axle onto the point, as a cart is pulled. */
static float steer_to(const PC_TRAFFIC_CAR *car, const PC_HANDLING *h,
                      const PC_VEC2 point)
{
    const PC_POLYGON *shape = &car->vehicle.collider;
    const float angle = shape->angle / _PC_DEGREES;
    const float ppm = h->pixels_per_meter;
    const float speed = car->vehicle.velocity[0] * car->vehicle.ppu / ppm;
    const float rear = h->rear_axle * ppm;
    const float dx = point[0] - shape->center[0] + rear * cosf(angle);
    const float dy = point[1] - shape->center[1] + rear * sinf(angle);
    const float side = cosf(angle) * dy - sinf(angle) * dx;
    const float wheel = atanf((h->front_axle + h->rear_axle) * ppm * 2.0f *
                              side / (dx * dx + dy * dy)) *
                        _PC_DEGREES;
    const float limit =
        h->max_wheel_angle / (1.0f + fabsf(speed) / h->steer_falloff);

    return fminf(fmaxf(wheel / limit, -1.0f), 1.0f);
}

/* BACK, or less for one on duty that is fast. */
static float get_back(const PC_TRAFFIC_CAR *car, float speed)
{
    if (car->duty == PC_DUTY_NONE || speed <= UNSTEADY) {
        return BACK;
    }
    return BACK * fmaxf((STEADY - speed) / (STEADY - UNSTEADY), 0.0f);
}

static void follow_track(const PC_TRAFFIC_MAP *map, const PC_TRAFFIC_CAR *car,
                         const PC_HANDLING *h, float offset,
                         PC_CONTROLS *controls)
{
    const float speed = car->vehicle.velocity[0] * car->vehicle.ppu;
    const bool fast = car->duty != PC_DUTY_NONE && speed > UNSTEADY;
    const float aim = AIM + AIM_TIME * fmaxf(speed, 0.0f) +
                      (fast ? FARTHER * (speed - UNSTEADY) : 0.0f);
    const float back = offset * get_back(car, speed);
    _PC_PIECE pieces[_PC_MAX_PIECES];
    const int count = _pc_get_path(map, car, aim, pieces);
    const _PC_PIECE *last = &pieces[count - 1];
    /* Fast, its line there and not here: or it is always behind it. */
    const float aside = fast ? _pc_get_aside(car, aim / speed) : car->aside;
    PC_VEC2 point;

    /* To the other side of the track than where it is. */
    point[0] = last->at[0] + last->way[0] * (aim - last->start) +
               last->way[1] * back;
    point[1] = last->at[1] + last->way[1] * (aim - last->start) -
               last->way[0] * back;
    if (aside != 0.0f) { /* its line is beside the track */
        point[0] -= last->way[1] * aside;
        point[1] += last->way[0] * aside;
    }
    controls->steering = steer_to(car, h, point);
}

/* The pedals for the target speed, which is negative in reverse. */
static void press_pedals(const PC_TRAFFIC_CAR *car, PC_CONTROLS *controls)
{
    const float speed = car->vehicle.velocity[0] * car->vehicle.ppu;
    const float target = car->target_speed;

    if (fabsf(target) < CREEP) {
        controls->throttle = speed > HOLD ? -0.5f : 0.0f;
        controls->handbrake = speed <= HOLD;
        return;
    }
    controls->throttle = fminf(fmaxf((target - speed) * PEDAL, -1.0f), 1.0f);
    /* Almost standing, the brake pedal is the reverse. */
    if (target > 0.0f && speed < HOLD) {
        controls->throttle = fmaxf(controls->throttle, 0.0f);
    } else if (target < 0.0f && speed < 0.0f) {
        controls->throttle = fminf(controls->throttle, 0.0f);
    }
}

/* The curb's side of its lane, but not at who stands on that curb. */
static float get_curb_line(const PC_WORLD *w, const PC_TRAFFIC_CAR *car)
{
    const PC_POLYGON *shape = &car->vehicle.collider;
    const float angle = shape->angle / _PC_DEGREES;
    const float speed = fmaxf(car->vehicle.velocity[0] * car->vehicle.ppu, 0.0f);
    const float stop = pc_fleet[car->kind].length / 2.0f +
                       speed * speed / (2.0f * _PC_DUTY_BRAKING);
    float ahead;

    for (ahead = 0.0f; ahead < stop + CURB_CLEAR; ahead += CURB_CLEAR) {
        const PC_VEC2 at = {shape->center[0] + cosf(angle) * ahead,
                            shape->center[1] + sinf(angle) * ahead};

        if (_pc_has_person_near(w, at, CURB_CLEAR)) {
            return 0.0f;
        }
    }
    return PULL_OVER;
}

/* Looks around: how fast to go, and on which line. */
static void think(PC_WORLD *w, int index)
{
    PC_TRAFFIC_CAR *car = &w->traffic.cars[index];

    if (_pc_is_halted(w, index)) { /* for good: others may pass */
        car->arrived = 0;
        if (car->stood > 0) { /* still rolling, it may be on its turn */
            _pc_release_all(car);
        }
    } else if (car->duty != PC_DUTY_NONE) {
        float yielding = _pc_yield(w, index);

        /* On its turn, or tired of waiting, it takes what is free. */
        if (_pc_is_hunting(w, index) &&
            (car->route[0] >= w->traffic.map.lane_count ||
             car->stood > IMPATIENT)) {
            yielding = _PC_NO_HIT;
        }
        yielding = fminf(yielding, _pc_get_arrival_speed(w, index));
        car->target_speed =
            fminf(yielding, _pc_may_go_round(w, index)
                                ? choose_speed(w, index)
                                : _pc_choose_duty_speed(w, index));
    } else if (_pc_must_make_way(w, index)) {
        car->target_speed = 0.0f;
        car->aim = get_curb_line(w, car);
        car->arrived = 0; /* it asks for its turn again later */
    } else {
        const float yielding = _pc_yield(w, index);

        car->target_speed = fminf(yielding, choose_speed(w, index));
    }
}

/* What its state asks of the driver. */
static void drive_car(PC_WORLD *w, int index, const PC_HANDLING *h,
                      float offset)
{
    PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    PC_CONTROLS *controls = &car->controls;

    if (w->events.wanted.on && car->duty == PC_DUTY_PURSUER &&
        (w->traffic.step + (uint32_t)index) % _PC_THINK_STEPS == 0) {
        _pc_think_pursuit(w, index);
    }
    if (car->state == PC_TRAFFIC_DRIVING) {
        if ((w->traffic.step + (uint32_t)index) % _PC_THINK_STEPS == 0) {
            think(w, index);
        }
        car->aside = _pc_get_aside(car, 1.0f / 120.0f);
        follow_track(&w->traffic.map, car, h, offset - car->aside, controls);
        if (car->duty != PC_DUTY_NONE && fabsf(controls->steering) > LOCKED) {
            const float speed = car->vehicle.velocity[0] * car->vehicle.ppu;

            car->target_speed =
                fminf(car->target_speed, fmaxf(speed - EASE, UNSTEADY));
        }
    } else if (car->state == PC_TRAFFIC_REJOINING) {
        _pc_rejoin(w, index, offset, controls);
    } else if (car->state == PC_TRAFFIC_CHASING) {
        _pc_pursue(w, index, offset, controls);
    } else {
        car->target_speed = 0.0f;
    }
    if (_pc_is_halted(w, index)) {
        car->target_speed = 0.0f;
    }
    press_pedals(car, controls);
}

void _pc_drive_traffic(PC_WORLD *w, const PC_TERRAIN_MAP *ground, float dt)
{
    PC_TRAFFIC *t = &w->traffic;
    int i;

    t->step++;
    _pc_step_events(w);
    _pc_relocate_traffic(w);
    for (i = 0; i < t->count; i++) {
        PC_TRAFFIC_CAR *car = &t->cars[i];
        const PC_CONTROLS none = {.throttle = 0.0f};
        PC_HANDLING handling, left; /* as the damage leaves it */
        PC_GROUND under;
        float offset, turned;

        _pc_follow_route(&t->map, car, &offset, &turned);
        if (car->duty != PC_DUTY_NONE) {
            _pc_keep_way(w, i);
        }
        _pc_release_passed(&t->map, car);
        _pc_update_state(w, i, offset - car->aside, turned);
        if (fabsf(car->vehicle.velocity[0]) * car->vehicle.ppu < CREEP) {
            car->still++;
            car->stood++;
        } else {
            car->still = car->stood = 0;
        }
        _pc_get_traffic_handling(&handling, car->kind);
        if (_pc_is_hunting(w, i)) {
            _pc_tune_pursuit(&handling);
        }
        pc_apply_damage(&left, &handling, &w->traffic_damage[i]);
        car->controls = none;
        drive_car(w, i, &left, offset);
        pc_sample_ground(&under, &car->vehicle, &left, ground);
        pc_drive_vehicle_on(&car->vehicle, &left, &under, &car->controls, dt);
    }
}
