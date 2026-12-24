#include "pc/camera.h"

#include <math.h>

#include "pc/vehicle.h"

/* World units/s. */
#define STOPPED_SPEED 0.5f
#define MAX_REVERSING_SPEED 3.0f /* faster backwards is a spin */

/* Screen pixels the car may sit from the center, at any zoom. */
#define MAX_OFFSET_ON_SCREEN 120.0f

/* Each wheel notch multiplies the manual zoom by this. */
#define ZOOM_NOTCH 1.15f
#define MIN_ZOOM_FACTOR 0.6f
#define MAX_ZOOM_FACTOR 2.0f

/* A shown angle changes once the heading is this many steps away from it. */
#define ANGLE_HYSTERESIS 0.6f

#define DEG_TO_RAD (3.14159265358979323846 / 180.0)

/* Moves value toward target by at most step. */
static float approach(float value, float target, float step)
{
    return value + fmaxf(-step, fminf(target - value, step));
}

static float mix(float from, float to, float alpha)
{
    return from + (to - from) * alpha;
}

/*
 * The offset as it lies in the world: turned by what the view's step leaves
 * out, so the car keeps its place on screen while the view steps.
 */
static void place_offset(const PC_CAMERA *c, float *x, float *y)
{
    const float turn = (float)((c->heading - c->angle) * DEG_TO_RAD);
    const float cosine = cosf(turn);
    const float sine = sinf(turn);

    *x = c->offset[0] * cosine - c->offset[1] * sine;
    *y = c->offset[0] * sine + c->offset[1] * cosine;
}

void pc_mix_camera(const PC_CAMERA *from, const PC_CAMERA *to, float alpha,
                   PC_CAMERA *out)
{
    float from_x, from_y, to_x, to_y, x, y;
    int i;

    place_offset(from, &from_x, &from_y);
    place_offset(to, &to_x, &to_y);
    *out = *to;
    out->zoom = mix(from->zoom, to->zoom, alpha);
    out->heading = mix(from->heading, to->heading, alpha);
    for (i = 0; i < 2; i++) {
        out->offset[i] = mix(from->offset[i], to->offset[i], alpha);
    }
    place_offset(out, &x, &y);
    /* The car's part of the position moves smoothly; the offset follows. */
    out->position[0] =
        mix(from->position[0] - from_x, to->position[0] - to_x, alpha) + x;
    out->position[1] =
        mix(from->position[1] - from_y, to->position[1] - to_y, alpha) + y;
}

float pc_step_camera_angle(const PC_CAMERA *c, float angle)
{
    /* Up on screen is -90. */
    const float from_up = remainderf(angle + c->heading + 90.0f, 360.0f);
    /* Rounds up past ANGLE_HYSTERESIS of a step, as the view does. */
    const float steps = floorf(fabsf(from_up) / PC_CAMERA_ANGLE_STEP + 1.0f -
                               ANGLE_HYSTERESIS);

    return copysignf(steps * PC_CAMERA_ANGLE_STEP, from_up) - 90.0f - c->angle;
}

int pc_get_heading_frame(float angle)
{
    const int step = (int)lroundf(remainderf(angle, 360.0f) /
                                  PC_CAMERA_ANGLE_STEP);

    return (step + PC_HEADING_FRAMES) % PC_HEADING_FRAMES;
}

/*
 * Turns at a constant rate toward the direction (dx, dy), which should end up
 * pointing up on screen, taking the shortest way around.
 */
static void turn_toward(PC_CAMERA *c, float dx, float dy, float dt)
{
    const float target = -90.0f - (float)(atan2f(dy, dx) / DEG_TO_RAD);
    const float error = remainderf(target - c->heading, 360.0f);

    c->heading = approach(c->heading, c->heading + error, c->turn_rate * dt);
}

static void shorten(float *x, float *y, float limit)
{
    const float length = hypotf(*x, *y);

    if (length > limit) {
        *x *= limit / length;
        *y *= limit / length;
    }
}

void pc_init_camera(PC_CAMERA *c, const PC_VEHICLE *car)
{
    c->turn_rate = 180.0f;
    c->look_ahead = 0.35f;
    c->offset_speed = 180.0f;
    c->zoom_still = 1.6f;
    c->zoom_fast = 1.0f;
    c->fast_speed = 10.0f;
    c->zoom_speed = 2.0f;

    c->position[0] = car->collider.center[0];
    c->position[1] = car->collider.center[1];
    c->offset[0] = 0.0f;
    c->offset[1] = 0.0f;
    c->zoom = c->zoom_still;
    c->zoom_factor = 1.0f;
    c->heading = (float)(car->chassis.angle - 90.0); /* the car points up */
    c->angle = c->heading;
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
    const float ahead = c->look_ahead * car->ppu;
    const float speed = hypotf(vx, vy);
    const float fraction = fminf(speed / c->fast_speed, 1.0f);
    const float zoom =
        (c->zoom_still + (c->zoom_fast - c->zoom_still) * fraction) *
        c->zoom_factor;
    float target_x = vx * ahead, target_y = vy * ahead;
    float limit, x, y;

    c->zoom = approach(c->zoom, zoom, c->zoom_speed * dt);
    limit = MAX_OFFSET_ON_SCREEN / c->zoom;

    /*
     * Only the look ahead moves gradually: the car itself never lags. The
     * target is shortened first, or the offset would drift to a diagonal.
     */
    shorten(&target_x, &target_y, limit);
    c->offset[0] = approach(c->offset[0], target_x, c->offset_speed * dt);
    c->offset[1] = approach(c->offset[1], target_y, c->offset_speed * dt);
    shorten(&c->offset[0], &c->offset[1], limit); /* after zooming in */

    /* Stopped, there is no direction to follow. */
    if (speed >= STOPPED_SPEED) {
        if (car->velocity[0] < 0.0f && speed < MAX_REVERSING_SPEED) {
            turn_toward(c, cosine, sine, dt);
        } else {
            turn_toward(c, vx, vy, dt);
        }
    }
    if (fabsf(c->heading - c->angle) > ANGLE_HYSTERESIS * PC_CAMERA_ANGLE_STEP) {
        c->angle = PC_CAMERA_ANGLE_STEP *
                   roundf(c->heading / PC_CAMERA_ANGLE_STEP);
    }
    place_offset(c, &x, &y);
    c->position[0] = car->collider.center[0] + x;
    c->position[1] = car->collider.center[1] + y;
}
