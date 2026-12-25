/* The pedals and the wheel of a vehicle that follows its route. */
#include <math.h>

#include "pc/ground.h"

#include "world_internal.h"

#define THINK_STEPS 8     /* each vehicle looks around 15 times a second */
#define PEDAL 0.08f       /* throttle per pixel/s of difference */
#define BACK 2.0f         /* how much it steers against being off its track */
#define CREEP 3.0f        /* pixels/s: asked for less, it stops */
#define AIM 14.0f         /* pixels ahead of its middle where it steers to, */
#define AIM_TIME 0.2f     /* and s of travel more: shorter follows closer */

void _pc_get_traffic_handling(PC_HANDLING *h, PC_FLEET_KIND kind)
{
    pc_init_handling(h); /* not the player's, which is an arcade one */
    h->mass = pc_fleet[kind].mass;
    h->max_wheel_angle = 45.0f; /* the tightest turns need it */
}

/* The slowest of what the curves and what is ahead ask for. */
static float choose_speed(const PC_WORLD *w, int index)
{
    const PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    _PC_PIECE pieces[_PC_MAX_PIECES];
    const int count =
        _pc_get_path(&w->traffic.map, car, _PC_SIGHT, pieces);
    float speed = _pc_look_ahead(w, index, pieces, count);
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

static void follow_track(const PC_TRAFFIC_MAP *map, const PC_TRAFFIC_CAR *car,
                         const PC_HANDLING *h, float offset,
                         PC_CONTROLS *controls)
{
    const float speed = car->vehicle.velocity[0] * car->vehicle.ppu;
    const float aim = AIM + AIM_TIME * fmaxf(speed, 0.0f);
    _PC_PIECE pieces[_PC_MAX_PIECES];
    const int count = _pc_get_path(map, car, aim, pieces);
    const _PC_PIECE *last = &pieces[count - 1];
    PC_VEC2 point;

    /* To the other side of the track than where it is. */
    point[0] = last->at[0] + last->way[0] * (aim - last->start) +
               last->way[1] * offset * BACK;
    point[1] = last->at[1] + last->way[1] * (aim - last->start) -
               last->way[0] * offset * BACK;
    controls->steering = steer_to(car, h, point);
    controls->throttle =
        fminf(fmaxf((car->target_speed - speed) * PEDAL, -1.0f), 1.0f);
    if (car->target_speed < CREEP) {
        controls->throttle = -0.5f;
    }
    /* Standing, the brake pedal is the reverse: the handbrake holds it. */
    if (controls->throttle < 0.0f && speed < 6.0f) {
        controls->throttle = 0.0f;
        controls->handbrake = car->target_speed < CREEP;
    }
}

void _pc_drive_traffic(PC_WORLD *w, const PC_TERRAIN_MAP *ground, float dt)
{
    PC_TRAFFIC *t = &w->traffic;
    int i;

    t->step++;
    for (i = 0; i < t->count; i++) {
        PC_TRAFFIC_CAR *car = &t->cars[i];
        const PC_CONTROLS none = {0.0f, 0.0f, false, 0.0f};
        PC_HANDLING handling, left; /* as the damage leaves it */
        PC_GROUND under;
        float offset, turned;

        _pc_follow_route(&t->map, car, &offset, &turned);
        _pc_release_passed(&t->map, car);
        if ((t->step + (uint32_t)i) % THINK_STEPS == 0) {
            car->target_speed = fminf(_pc_yield(w, i), choose_speed(w, i));
        }
        car->still = fabsf(car->vehicle.velocity[0]) * car->vehicle.ppu < CREEP
                         ? car->still + 1
                         : 0;
        _pc_get_traffic_handling(&handling, car->kind);
        pc_apply_damage(&left, &handling, &w->traffic_damage[i]);
        car->controls = none;
        follow_track(&t->map, car, &left, offset, &car->controls);
        pc_sample_ground(&under, &car->vehicle, &left, ground);
        pc_drive_vehicle_on(&car->vehicle, &left, &under, &car->controls, dt);
    }
}
