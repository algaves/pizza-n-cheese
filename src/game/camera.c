#include "pc/camera.h"

#include <math.h>

#include "pc/vehicle.h"

/* World units/s. */
#define STOPPED_SPEED 0.5f
#define MAX_REVERSING_SPEED 3.0f /* faster backwards is a spin */

#define DEG_TO_RAD (3.14159265358979323846 / 180.0)

/* Fraction of the remaining distance to cover, independent of the step size. */
static float blend(float rate, float dt)
{
    return 1.0f - expf(-rate * dt);
}

/*
 * Critically damped turn toward the direction (dx, dy), which should end up
 * pointing up on screen, taking the shortest way around.
 */
static void turn_toward(PC_CAMERA *c, float dx, float dy, float dt)
{
    const float target = -90.0f - (float)(atan2f(dy, dx) / DEG_TO_RAD);
    const float error = remainderf(target - c->angle, 360.0f);
    const float w = c->turn_stiffness;

    c->spin += (w * w * error - 2.0f * w * c->spin) * dt;
    c->spin = fmaxf(-c->max_spin, fminf(c->spin, c->max_spin));
    c->angle += c->spin * dt;
}

void pc_init_camera(PC_CAMERA *c, const PC_VEHICLE *car)
{
    c->follow_rate = 8.0f;
    c->zoom_rate = 2.0f;
    c->look_ahead = 0.35f;
    c->zoom_still = 1.6f;
    c->zoom_fast = 1.0f;
    c->fast_speed = 10.0f;
    c->turn_stiffness = 3.0f;
    c->max_spin = 120.0f;

    c->position[0] = car->collider.center[0];
    c->position[1] = car->collider.center[1];
    c->zoom = c->zoom_still;
    c->angle = (float)(car->chassis.angle - 90.0); /* the car points up */
    c->spin = 0.0f;
}

void pc_update_camera(PC_CAMERA *c, const PC_VEHICLE *car, float dt)
{
    /* Velocity is (forward, right) in the car's frame; turn it to the world. */
    const float heading = (float)(-car->chassis.angle * DEG_TO_RAD);
    const float cosine = cosf(heading);
    const float sine = sinf(heading);
    const float vx = car->velocity[0] * cosine - car->velocity[1] * sine;
    const float vy = car->velocity[0] * sine + car->velocity[1] * cosine;
    const float ahead = c->look_ahead * car->ppu;
    const float speed = hypotf(vx, vy);
    const float fraction = fminf(speed / c->fast_speed, 1.0f);
    const float zoom =
        c->zoom_still + (c->zoom_fast - c->zoom_still) * fraction;
    const float follow = blend(c->follow_rate, dt);

    c->position[0] +=
        (car->collider.center[0] + vx * ahead - c->position[0]) * follow;
    c->position[1] +=
        (car->collider.center[1] + vy * ahead - c->position[1]) * follow;
    c->zoom += (zoom - c->zoom) * blend(c->zoom_rate, dt);

    if (speed < STOPPED_SPEED) {
        /* No direction to follow: let any remaining turn die out. */
        c->spin *= 1.0f - blend(c->turn_stiffness, dt);
        c->angle += c->spin * dt;
    } else if (car->velocity[0] < 0.0f && speed < MAX_REVERSING_SPEED) {
        turn_toward(c, cosine, sine, dt);
    } else {
        turn_toward(c, vx, vy, dt);
    }
}
