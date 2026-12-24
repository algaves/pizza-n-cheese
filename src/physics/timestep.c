#include "pc/timestep.h"

#define MAX_FRAME_MS 250.0
/* Absorbs rounding, so that a 60 FPS frame is always exactly two steps. */
#define EPSILON_MS 1e-6

int pc_advance_timestep(PC_TIMESTEP *t, double frame_ms)
{
    int steps = 0;

    t->accumulator += frame_ms < MAX_FRAME_MS ? frame_ms : MAX_FRAME_MS;
    while (t->accumulator + EPSILON_MS >= PC_STEP_MS) {
        t->accumulator -= PC_STEP_MS;
        steps++;
    }

    return steps;
}

float pc_get_timestep_alpha(const PC_TIMESTEP *t)
{
    const double alpha = t->accumulator / PC_STEP_MS;

    return alpha > 0.0 ? (float)alpha : 0.0f;
}
