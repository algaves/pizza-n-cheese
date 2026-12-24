#ifndef _PC_DRIVE_INTERNAL_H
#define _PC_DRIVE_INTERNAL_H

/* Shared by the files that make up the two-axle drive model. */

#include <stdbool.h>

#include "pc/ground.h"
#include "pc/handling.h"

#define _PC_GRAVITY 9.81f

typedef struct _PC_CAR_STATE {
    float forward; /* m/s */
    float right;   /* m/s */
    float yaw;     /* rad/s, positive to the right */
} _PC_CAR_STATE;

typedef struct _PC_PEDALS {
    float drive; /* N on the rear wheels, signed */
    float brake; /* N opposing motion, both axles */
    float rear_lock; /* N opposing motion, locked rear wheels */
    float rear_grip; /* fraction of cornering grip */
} _PC_PEDALS;

/* Sideways grip (N) the tires did not use in a step, per axle. */
typedef struct _PC_SPARE_GRIP {
    float front;
    float rear;
} _PC_SPARE_GRIP;

/* Moves value toward target by at most step. */
float _pc_approach(float value, float target, float step);
float _pc_cornering_force(float stiffness, float slip, float limit);
_PC_PEDALS _pc_read_pedals(const PC_HANDLING *h, float forward, float throttle,
                           bool handbrake);
_PC_SPARE_GRIP _pc_integrate(_PC_CAR_STATE *s, const PC_HANDLING *h,
                             const PC_GROUND *g, const _PC_PEDALS *p,
                             float wheel, float dt);
void _pc_low_speed_blend(_PC_CAR_STATE *s, const PC_HANDLING *h,
                         const PC_GROUND *g, _PC_SPARE_GRIP spare,
                         float wheel, float dt);

#endif
