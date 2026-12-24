/*
 * Realistic car handling: a two-axle tire model in SI units with weight
 * transfer, a friction limit shared between driving and cornering, engine
 * power, air drag and speed sensitive steering. It is an alternative to
 * pc_process_vehicle, which keeps the original pycarphysics feel; use one or
 * the other on a given vehicle.
 */
#ifndef PC_HANDLING_H
#define PC_HANDLING_H

#include <stdbool.h>

#include "pc/types.h"

struct PC_HANDLING {
    float pixels_per_meter; /* scale of the car on screen */

    float mass;           /* kg */
    float inertia;        /* kg m^2, resistance to turning */
    float front_axle;     /* m from the center of mass */
    float rear_axle;      /* m from the center of mass */
    float track;          /* m between the two wheels of an axle */
    float center_height;  /* m, drives weight transfer */

    float friction;       /* tire friction coefficient */
    float front_grip;     /* front friction relative to the rear */
    float front_stiffness; /* N per radian of slip */
    float rear_stiffness;

    float engine_force;   /* N at low speed, rear wheels */
    float engine_power;   /* W, limits force at high speed */
    float brake_force;    /* N, both axles */
    float max_reverse_speed; /* m/s */
    float drag;           /* N per (m/s)^2 */
    float rolling;        /* N */
    float handbrake_grip; /* fraction of rear cornering grip left */

    float max_wheel_angle; /* degrees, at rest */
    float steer_falloff;   /* m/s at which the wheel angle is halved */
    float steer_rate;      /* degrees/s while a key is held */
    float steer_return;    /* degrees/s back to center */
};

void pc_init_handling(PC_HANDLING *h);

/*
 * Advances dt seconds (use a fixed step, at most 1/60). throttle and steering
 * are only tested for sign; positive steering turns right. Braking is the
 * throttle against the direction of travel. The handbrake locks the rear
 * wheels; with forward throttle it only loosens them, to drift.
 *
 * State: v->steering.direction is the wheel angle in degrees and
 * v->angular_velocity the yaw rate in rad/s (both positive to the right);
 * v->velocity is (forward, right) in world units per second.
 */
void pc_drive_vehicle(PC_VEHICLE *v, const PC_HANDLING *h, int throttle,
               bool handbrake, int steering, float dt);

#endif
