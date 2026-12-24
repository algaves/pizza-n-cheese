/*
 * Camera that trails the car, looks ahead of it and zooms out with speed. It
 * turns so that the direction of travel points up: a sliding car therefore
 * shows at an angle. While reversing it follows the car's heading, and when
 * stopped it holds still. No Allegro.
 */
#ifndef PC_CAMERA_H
#define PC_CAMERA_H

#include "pc/types.h"

typedef struct PC_CAMERA {
    /* State */
    PC_VEC2 position; /* world pixel shown at the center of the screen */
    float angle; /* rotation of the world on screen, degrees */
    float spin;  /* degrees/s */
    float zoom;

    /* Tuning */
    float turn_stiffness; /* 1/s: lower rotates later and softer */
    float max_spin;       /* degrees/s */
    float follow_rate; /* 1/s: higher sticks closer to the target */
    float zoom_rate;   /* 1/s */
    float look_ahead;  /* seconds of travel to show ahead of the car */
    float zoom_still;
    float zoom_fast;
    float fast_speed;  /* world units/s at which zoom_fast is reached */
} PC_CAMERA;

/* Sets the default tuning and snaps to the car. */
void pc_init_camera(PC_CAMERA *c, const PC_VEHICLE *car);

/* Moves the camera toward the car's current state over dt seconds. */
void pc_update_camera(PC_CAMERA *c, const PC_VEHICLE *car, float dt);

#endif
