/* Vehicle model, ported from pycarphysics (entities/). */
#ifndef PC_VEHICLE_H
#define PC_VEHICLE_H

#include "pc/polygon.h"

typedef struct PC_CHASSIS {
    double length;
    PC_VEC2 position; /* world units; multiply by ppu for pixels */
    double mass;
    double angle; /* degrees */
} PC_CHASSIS;

typedef struct PC_MOTOR {
    double forward_acceleration_factor;
    double back_acceleration_factor;
    double max_acceleration;
    double max_velocity;
    double acceleration;
} PC_MOTOR;

typedef struct PC_BRAKES {
    double brake_deceleration;
    double brake_hand_deceleration;
    double free_deceleration;
} PC_BRAKES;

typedef struct PC_STEERING {
    double max_steering;
    double performance;
    double direction; /* degrees */
} PC_STEERING;

struct PC_VEHICLE {
    PC_CHASSIS chassis;
    PC_MOTOR motor;
    PC_BRAKES brakes;
    PC_STEERING steering;
    PC_POLYGON collider;
    PC_VEC2 velocity; /* [0] forward, [1] lateral */
    double angular_velocity;
    float ppu; /* pixels per world unit */
    float knock; /* s left in which a hit overrides low speed steering */
};

/* Fills motor, brakes and steering with the pycarphysics defaults. */
void pc_init_vehicle(PC_VEHICLE *v, double length, double mass,
                      const PC_POLYGON *collider);

/*
 * Advances one step. dt is in milliseconds; throttle and steering are only
 * tested for sign. out_position receives the pixel position from before this
 * step, as in pycarphysics. Call it with a constant dt (see pc/timestep.h).
 */
void pc_process_vehicle(PC_VEHICLE *v, double dt, int throttle,
                         bool handbrake, int steering,
                         PC_VEC2 out_position);

#endif
