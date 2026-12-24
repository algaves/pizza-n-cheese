/*
 * Retro camera: it stays on the car, looks ahead of it and zooms out with
 * speed, plus the zoom asked by the player. It turns so that the direction of
 * travel points up, at a constant rate and in fixed angle steps: a sliding car
 * therefore shows at an angle. While reversing it follows the car's heading,
 * and when stopped it holds still. No SDL.
 */
#ifndef PC_CAMERA_H
#define PC_CAMERA_H

#include "pc/types.h"

/* Degrees between the angles the view can show: 64 to the turn. */
#define PC_CAMERA_ANGLE_STEP 5.625f
#define PC_HEADING_FRAMES 64 /* one per step of a turn */

typedef struct PC_CAMERA {
    /* State */
    PC_VEC2 position; /* world pixel shown at the center of the screen */
    PC_VEC2 offset;   /* of position from the car: the look ahead */
    float angle;   /* rotation of the world on screen, degrees, in steps */
    float heading; /* the same before stepping */
    float zoom;
    float zoom_factor; /* the player's, times the speed's zoom */

    /* Tuning */
    float turn_rate;    /* degrees/s */
    float look_ahead;   /* seconds of travel to show ahead of the car */
    float offset_speed; /* world pixels/s the look ahead moves at */
    float zoom_still;
    float zoom_fast;
    float fast_speed; /* world units/s at which zoom_fast is reached */
    float zoom_speed; /* zoom units/s */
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

/*
 * The view between two steps of the camera, alpha from 0 to 1. The angle is
 * to's, as its steps are meant to be seen. out must not alias from or to.
 */
void pc_mix_camera(const PC_CAMERA *from, const PC_CAMERA *to, float alpha,
                   PC_CAMERA *out);

/*
 * The angle to draw the car at, given its own: in steps as seen on screen,
 * counted from the camera's heading so that it holds while the view steps.
 */
float pc_step_camera_angle(const PC_CAMERA *c, float angle);

/* The step of the turn nearest to angle, in degrees: 0 to 63. */
int pc_get_heading_frame(float angle);

#endif
