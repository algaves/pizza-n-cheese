/* Demo scene, ported from pycarphysics (examples/demo_0.py). No Allegro. */
#ifndef PC_WORLD_H
#define PC_WORLD_H

#include "pc/camera.h"
#include "pc/handling.h"
#include "pc/vehicle.h"

typedef struct PC_WORLD_INPUT {
    int throttle; /* -1, 0, 1 */
    int steering; /* -1, 0, 1 */
    bool handbrake;
} PC_WORLD_INPUT;

typedef struct PC_WORLD {
    PC_VEHICLE car;
    PC_HANDLING handling;
    PC_POLYGON obstacle; /* pushed by the car */
    PC_POLYGON wall;     /* spins; the car slides off it */
    PC_POLYGON sensor;   /* follows the car and detects what is ahead */
    bool sensor_hit;
    PC_VEC2 sprite_position;
    PC_CAMERA view;
} PC_WORLD;

void pc_init_world(PC_WORLD *w);

/* Advances one fixed step of PC_STEP_MS. */
void pc_step_world(PC_WORLD *w, const PC_WORLD_INPUT *input);

#endif
