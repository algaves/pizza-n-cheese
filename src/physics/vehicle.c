#include "pc/vehicle.h"

#include <math.h>
#include <string.h>

#include <cglm/vec2.h>

static const double DEG_TO_RAD = 3.14159265358979323846 / 180.0;

static double clamp(double value, double limit)
{
    return fmax(-limit, fmin(value, limit));
}

void pc_init_vehicle(PC_VEHICLE *v, double length, double mass,
                      const PC_POLYGON *collider)
{
    memset(v, 0, sizeof *v);

    v->chassis.length = length;
    v->chassis.mass = mass;

    v->motor.forward_acceleration_factor = 1.0 / 100000000.0;
    v->motor.back_acceleration_factor = 2.0 / 1000000000.0;
    v->motor.max_acceleration = 1.0 / 5.0;
    v->motor.max_velocity = 1.0 / 100.0;

    v->brakes.brake_deceleration = 1.0 / 100000.0;
    v->brakes.brake_hand_deceleration = 1.0 / 50000.0;
    v->brakes.free_deceleration = 1.0 / 200000.0;

    v->steering.max_steering = 120.0;
    v->steering.performance = 80.0;

    v->collider = *collider;
    v->ppu = 32.0f;
}

static void update_acceleration(PC_VEHICLE *v, double dt, int throttle,
                                bool handbrake)
{
    PC_MOTOR *motor = &v->motor;
    const PC_BRAKES *brakes = &v->brakes;
    const double speed = v->velocity[0];

    if (throttle > 0) {
        if (speed < 0) {
            motor->acceleration = brakes->brake_deceleration;
        } else {
            motor->acceleration += motor->forward_acceleration_factor * dt;
        }
    } else if (throttle < 0) {
        if (speed > 0) {
            motor->acceleration = -brakes->brake_deceleration;
        } else {
            motor->acceleration -= motor->back_acceleration_factor * dt;
        }
    }

    if (handbrake) {
        if (throttle != 0) {
            motor->acceleration = -copysign(brakes->free_deceleration, speed);
        } else if (fabs(speed) > dt * brakes->brake_deceleration) {
            motor->acceleration =
                -copysign(brakes->brake_hand_deceleration, speed);
        } else if (dt != 0) {
            motor->acceleration = -speed / dt;
        }
    } else if (throttle == 0) {
        if (fabs(speed) > dt * brakes->free_deceleration) {
            motor->acceleration = -copysign(brakes->free_deceleration, speed);
        } else if (dt != 0) {
            motor->acceleration = -speed / dt;
        }
    }

    motor->acceleration = clamp(motor->acceleration, motor->max_acceleration);
}

void pc_process_vehicle(PC_VEHICLE *v, double dt, int throttle,
                         bool handbrake, int steering,
                         PC_VEC2 out_position)
{
    PC_MOTOR *motor = &v->motor;
    PC_STEERING *wheel = &v->steering;
    const double mass = v->chassis.mass;
    double push;
    vec2 step;

    update_acceleration(v, dt, throttle, handbrake);

    if (steering > 0) {
        wheel->direction -= wheel->performance * dt;
    } else if (steering < 0) {
        wheel->direction += wheel->performance * dt;
    } else {
        wheel->direction = 0;
    }
    wheel->direction = clamp(wheel->direction, wheel->max_steering);

    push = motor->acceleration * mass;
    v->velocity[0] = (float)clamp(v->velocity[0] + push, motor->max_velocity);

    v->angular_velocity *= 0.1 * dt;
    v->velocity[1] = (float)(v->velocity[1] * (2.0 / mass));

    if (wheel->direction != 0 && fabs(motor->acceleration * dt) != 0) {
        const double turning_radius = (v->chassis.length * 15) /
                                      sin(wheel->direction * DEG_TO_RAD);

        v->angular_velocity = (v->velocity[0] / turning_radius) * dt;
        v->velocity[1] =
            (float)(v->velocity[1] + copysign(push, v->angular_velocity));
    }

    if (fabs(wheel->direction) > wheel->max_steering * 0.75) {
        if (handbrake && fabs(motor->acceleration) > 0) {
            v->angular_velocity += copysign(0.0025, v->angular_velocity) +
                                   motor->acceleration;
        }
    }

    if (fabs(push) > motor->max_acceleration * 0.05) {
        v->velocity[1] =
            (float)(v->velocity[1] + v->angular_velocity +
                    copysign(push, v->angular_velocity));
    }

    glm_vec2_scale(v->chassis.position, v->ppu, out_position);

    glm_vec2_rotate(v->velocity, (float)(-v->chassis.angle * DEG_TO_RAD),
                    step);
    glm_vec2_muladds(step, (float)dt, v->chassis.position);
    v->chassis.angle += v->angular_velocity / DEG_TO_RAD * dt;

    pc_set_polygon_angle(&v->collider, (float)-v->chassis.angle);
    pc_set_polygon_position(&v->collider, out_position);
}
