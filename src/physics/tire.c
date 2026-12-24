#include "drive_internal.h"

#include <math.h>

/* Sideways tire force: grows with slip and saturates at the friction limit. */
float _pc_cornering_force(float stiffness, float slip, float limit)
{
    if (limit <= 0.0f) {
        return 0.0f;
    }

    return -limit * tanhf(stiffness * slip / limit);
}
