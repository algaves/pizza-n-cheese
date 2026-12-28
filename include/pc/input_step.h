/*
 * All that one player does to the world in a step: the only thing besides the
 * world itself that pc_step_world reads. pc/input.h is the devices'. No SDL.
 */
#ifndef PC_INPUT_STEP_H
#define PC_INPUT_STEP_H

#include <stdbool.h>

#include "pc/controls.h"

/*
 * The controls are held: every step of a frame gets the same. The rest is done
 * once: whoever fills it keeps it until a step has taken it, and then clears
 * it, so that a frame without a step loses none and one with several does it
 * once. Zeroed: nothing.
 */
typedef struct PC_INPUT {
    PC_CONTROLS controls;
    float notches; /* of the mouse wheel, in; controls.zoom is the held one */
    bool seat;     /* F: out of the van or in, on a boat or off it */
    bool repair;   /* R: every vehicle */
    bool sail;     /* B: the water power-up on or off, to try, without an end */
} PC_INPUT;

#endif
