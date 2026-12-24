#include "pc/handling.h"

void pc_init_handling(PC_HANDLING *h)
{
    h->pixels_per_meter = 9.0f; /* the 40 px car is about 4.4 m long */

    h->mass = 1200.0f;
    h->inertia = 1800.0f;
    h->front_axle = 1.2f;
    h->rear_axle = 1.4f;
    h->track = 1.5f;
    h->center_height = 0.5f;

    h->friction = 1.0f;
    h->front_grip = 0.88f;
    h->front_stiffness = 70000.0f;
    h->rear_stiffness = 80000.0f;

    h->engine_force = 5500.0f;
    h->engine_power = 75000.0f;
    h->brake_force = 11000.0f;
    h->max_reverse_speed = 8.0f;
    h->drag = 0.9f;
    h->rolling = 180.0f;
    h->handbrake_grip = 0.55f;

    h->max_wheel_angle = 35.0f;
    h->steer_falloff = 14.0f;
    h->steer_rate = 90.0f;
    h->steer_return = 180.0f;
}
