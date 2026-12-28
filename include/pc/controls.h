/*
 * Device independent driving controls: what the keyboard, a gamepad or a test
 * ask of the car. No SDL.
 */
#ifndef PC_CONTROLS_H
#define PC_CONTROLS_H

#include <stdbool.h>

typedef struct PC_CONTROLS {
    float throttle; /* -1 (brake, reverse) to 1 (accelerate) */
    float steering; /* -1 (left) to 1 (right) */
    bool handbrake;
    float zoom; /* -1 (out) to 1 (in) */
    bool horn;  /* held */
    /* On foot alone: the way to go on the screen, -1 to 1 right and up, */
    float walk_x, walk_y;
    bool sprint; /* held: he runs */
} PC_CONTROLS;

/*
 * 0 for |value| <= dead_zone (in [0, 1)), else
 * sign(value) * (|value| - dead_zone) / (1 - dead_zone), clamped to [-1, 1].
 */
float pc_apply_dead_zone(float value, float dead_zone);

/*
 * value * (1 - expo) + expo * value^3: softens small inputs, keeping 0 and
 * +-1.
 */
float pc_apply_response_curve(float value, float expo);

/*
 * Joins two devices: for each axis the value with the larger magnitude wins,
 * the longer way to walk wins, and any handbrake, horn or sprint counts. out
 * may alias a or b.
 */
void pc_combine_controls(PC_CONTROLS *out, const PC_CONTROLS *a,
                         const PC_CONTROLS *b);

/* Raw gamepad readings, already normalized by the device layer. */
typedef struct PC_GAMEPAD_STATE {
    float steer;       /* -1 to 1 */
    float accelerator; /* 0 to 1 */
    float brake;       /* 0 to 1 */
    bool handbrake;
    float zoom; /* -1 (out) to 1 (in) */
    bool horn;
    float walk_x, walk_y; /* the left stick, right and up */
    bool sprint;
} PC_GAMEPAD_STATE;

/*
 * Applies dead zones (0.15 on the stick, 0.05 on the triggers) and a 0.35
 * steering curve, dead zone first; zoom has the stick's dead zone. throttle is accelerator minus brake.
 * The way to walk has the stick's dead zone, around its middle.
 */
void pc_map_gamepad(PC_CONTROLS *out, const PC_GAMEPAD_STATE *pad);

#endif
