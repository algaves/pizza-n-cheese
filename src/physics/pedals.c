#include "drive_internal.h"

#include <math.h>

#include <cglm/util.h>

_PC_PEDALS _pc_read_pedals(const PC_HANDLING *h, float forward, float throttle,
                           bool handbrake)
{
    _PC_PEDALS p = {0.0f, 0.0f, 0.0f, 1.0f};
    const float amount = fabsf(throttle);

    if (handbrake) {
        p.rear_grip = h->handbrake_grip;
        if (throttle <= 0.0f) {
            p.rear_lock = h->friction * h->mass * _PC_GRAVITY * 0.4f;
            /* The pedal still works; the locked wheels only add to it. */
            if (throttle < 0.0f && forward > 0.5f) {
                p.brake = h->brake_force * amount;
            }
            return p;
        }
    }

    if ((throttle > 0.0f && forward < -0.5f) ||
        (throttle < 0.0f && forward > 0.5f)) {
        p.brake = h->brake_force * amount;
    } else if (throttle > 0.0f) {
        p.drive = glm_min(h->engine_force,
                          h->engine_power / glm_max(forward, 1.0f)) *
                  amount;
    } else if (throttle < 0.0f && forward > -h->max_reverse_speed) {
        p.drive = -h->engine_force * 0.5f * amount;
    }

    return p;
}
