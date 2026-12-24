/*
 * Fixed timestep. The vehicle model changes behavior with the step length, so
 * it always advances by PC_STEP_MS, whatever the frame rate is.
 */
#ifndef PC_TIMESTEP_H
#define PC_TIMESTEP_H

#define PC_STEP_MS (1000.0 / 120.0)

typedef struct PC_TIMESTEP {
    double accumulator; /* milliseconds not yet simulated */
} PC_TIMESTEP;

/*
 * Adds a frame's duration and returns how many steps to simulate now. Long
 * stalls are capped so the simulation does not try to catch up forever.
 */
int pc_advance_timestep(PC_TIMESTEP *t, double frame_ms);

/* Fraction of a step left over, in [0, 1], to interpolate when drawing. */
float pc_get_timestep_alpha(const PC_TIMESTEP *t);

#endif
