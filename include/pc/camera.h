/*
 * Smooth camera fixed on the car: it stays horizontally centred, slides up or
 * down to look ahead with speed, and zooms out with speed, plus the zoom asked
 * by the player. It turns so that the direction of travel points up, easing in
 * and out of each turn: a sliding car therefore shows at an angle. While
 * reversing it follows the car's heading, and when stopped it holds still.
 * No SDL.
 */
#ifndef PC_CAMERA_H
#define PC_CAMERA_H

#include "pc/types.h"

/* Headings the car has a picture for. */
#define PC_HEADING_FRAMES 64

typedef struct PC_CAMERA {
    /* State */
    PC_VEC2 position; /* world pixel shown at the center of the screen */
    float ahead; /* world pixels position is from the car, up on screen */
    float angle; /* rotation of the world on screen, degrees */
    float spin;  /* degrees/s */
    float zoom;
    float zoom_factor; /* the player's, times the speed's zoom */
    float nearness;    /* times that: more for who is on foot */

    /* Tuning */
    float turn_stiffness; /* 1/s: lower rotates later and softer */
    float max_spin;       /* degrees/s */
    float look_ahead;     /* seconds of travel to show ahead of the car */
    float ahead_rate;     /* 1/s */
    float zoom_still;
    float zoom_fast;
    float fast_speed; /* world units/s at which zoom_fast is reached */
    float zoom_rate;  /* 1/s */
} PC_CAMERA;

/* Sets the default tuning and snaps to the car. */
void pc_init_camera(PC_CAMERA *c, const PC_VEHICLE *car);

/*
 * Zooms in by notches of the mouse wheel (out if negative; may be a fraction),
 * within limits.
 */
void pc_zoom_camera(PC_CAMERA *c, float notches);

/* Moves the camera toward the car's current state over dt seconds. */
void pc_update_camera(PC_CAMERA *c, const PC_VEHICLE *car, float dt);

/* The view between two steps of the camera, alpha from 0 to 1. */
void pc_mix_camera(const PC_CAMERA *from, const PC_CAMERA *to, float alpha,
                   PC_CAMERA *out);

/* The step of the turn nearest to angle, in degrees: 0 to 63. */
int pc_get_heading_frame(float angle);

#endif
