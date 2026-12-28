#include "pc/camera.h"

#include <math.h>

#include "pc/vehicle.h"

/* World units/s. */
#define STOPPED_SPEED 0.5f
#define MAX_REVERSING_SPEED 3.0f /* faster backwards is a spin */

/* Screen pixels the car may sit from the center, at any zoom. */
#define MAX_AHEAD_ON_SCREEN 120.0f

/* Each wheel notch multiplies the manual zoom by this. */
#define ZOOM_NOTCH 1.15f
#define MIN_ZOOM_FACTOR 0.6f
#define MAX_ZOOM_FACTOR 2.0f

#define DEG_TO_RAD (3.14159265358979323846 / 180.0)

/* Fraction of the remaining distance to cover, independent of the step size. */
static float blend(float rate, float dt)
{
    return 1.0f - expf(-rate * dt);
}

static float mix(float from, float to, float alpha)
{
    return from + (to - from) * alpha;
}

void pc_mix_camera(const PC_CAMERA *from, const PC_CAMERA *to, float alpha,
                   PC_CAMERA *out)
{
    *out = *to;
    out->position[0] = mix(from->position[0], to->position[0], alpha);
    out->position[1] = mix(from->position[1], to->position[1], alpha);
    out->angle = mix(from->angle, to->angle, alpha); /* never wrapped */
    out->zoom = mix(from->zoom, to->zoom, alpha);
}

int pc_get_heading_frame(float angle)
{
    const int step = (int)lroundf(remainderf(angle, 360.0f) /
                                  (360.0f / PC_HEADING_FRAMES));

    return (step + PC_HEADING_FRAMES) % PC_HEADING_FRAMES;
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
    c->turn_stiffness = 5.0f;
    c->max_spin = 150.0f;
    c->look_ahead = 0.35f;
    c->ahead_rate = 3.0f;
    c->zoom_still = 1.6f;
    c->zoom_fast = 1.0f;
    c->fast_speed = 10.0f;
    c->zoom_rate = 4.0f;

    c->position[0] = car->collider.center[0];
    c->position[1] = car->collider.center[1];
    c->ahead = 0.0f;
    c->zoom = c->zoom_still;
    c->zoom_factor = 1.0f;
    c->nearness = 1.0f;
    c->angle = (float)(car->chassis.angle - 90.0); /* the car points up */
    c->spin = 0.0f;
}

void pc_zoom_camera(PC_CAMERA *c, float notches)
{
    c->zoom_factor =
        fmaxf(MIN_ZOOM_FACTOR,
              fminf(c->zoom_factor * powf(ZOOM_NOTCH, notches),
                    MAX_ZOOM_FACTOR));
}

void pc_update_camera(PC_CAMERA *c, const PC_VEHICLE *car, float dt)
{
    /* Velocity is (forward, right) in the car's frame; turn it to the world. */
    const float heading = (float)(-car->chassis.angle * DEG_TO_RAD);
    const float cosine = cosf(heading);
    const float sine = sinf(heading);
    const float vx = car->velocity[0] * cosine - car->velocity[1] * sine;
    const float vy = car->velocity[0] * sine + car->velocity[1] * cosine;
    const float speed = hypotf(vx, vy);
    const float fraction = fminf(speed / c->fast_speed, 1.0f);
    const float zoom =
        (c->zoom_still + (c->zoom_fast - c->zoom_still) * fraction) *
        c->zoom_factor * c->nearness;
    float up_x, up_y, limit, ahead;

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

    /*
     * Only the look ahead moves gradually, and only along the screen's up:
     * the car never lags nor swings sideways.
     */
    up_x = -sinf((float)(c->angle * DEG_TO_RAD));
    up_y = -cosf((float)(c->angle * DEG_TO_RAD));
    limit = MAX_AHEAD_ON_SCREEN / c->zoom;
    ahead = (vx * up_x + vy * up_y) * c->look_ahead * car->ppu;
    ahead = fmaxf(-limit, fminf(ahead, limit));
    c->ahead += (ahead - c->ahead) * blend(c->ahead_rate, dt);
    c->ahead = fmaxf(-limit, fminf(c->ahead, limit)); /* after zooming in */
    c->position[0] = car->collider.center[0] + up_x * c->ahead;
    c->position[1] = car->collider.center[1] + up_y * c->ahead;
}
