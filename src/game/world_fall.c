/*
 * The player's car on the heights: it falls off a wall, slides down sand and
 * ramps, and cannot climb a wall from below.
 */
#include <math.h>

#include "pc/body.h"
#include "pc/timestep.h"
#include "pc/vehicle_body.h"

#include "world_internal.h"

#define GRAVITY 88.0f /* pixels/s2: 9 pixels are a metre */
#define STEP_UP 2.0f  /* more than this above the car is a wall */

/* True while the car is off the ground: nothing then pushes its tyres. */
bool _pc_is_airborne(const PC_WORLD *w)
{
    return w->heights.drop > 0.0f &&
           w->car_z > pc_get_height(&w->heights, w->car.collider.center[0],
                                    w->car.collider.center[1]) + STEP_UP;
}

/* A part of the car over ground it cannot climb onto. */
static bool hits_wall(const PC_WORLD *w)
{
    const PC_POLYGON *p = &w->car.collider;
    int i;

    for (i = 0; i < p->count; i++) {
        if (pc_get_height(&w->heights, p->x[i], p->y[i]) >
            w->car_z + STEP_UP + 2.0f) {
            return true;
        }
    }
    return false;
}

/* Back where it was, turned as it was, bouncing off softly. */
static void put_back(PC_WORLD *w, const PC_VEHICLE *before)
{
    PC_VEHICLE *car = &w->car;

    car->chassis = before->chassis;
    car->collider = before->collider;
    car->velocity[0] = -0.2f * before->velocity[0];
    car->velocity[1] = -0.2f * before->velocity[1];
    car->angular_velocity = 0.0;
}

void _pc_step_fall(PC_WORLD *w, const PC_HANDLING *handling, float dt,
                   const PC_VEHICLE *before)
{
    const float *at = w->car.collider.center;
    const float ground = pc_get_height(&w->heights, at[0], at[1]);
    const bool airborne = w->car_z > ground + STEP_UP;
    PC_BODY loaded, body;
    float along;

    if (w->heights.drop <= 0.0f) {
        return;
    }
    pc_load_vehicle_body(&loaded, &w->car, handling);
    body = loaded;
    if (airborne) { /* carried on by its own speed alone */
        pc_translate_polygon(&body.shape,
                             (PC_VEC2){body.velocity[0] * dt,
                                       body.velocity[1] * dt});
    } else {
        PC_VEC2 downhill;

        pc_get_slope(&w->heights, at[0], at[1], downhill);
        body.velocity[0] += downhill[0] * GRAVITY * dt;
        body.velocity[1] += downhill[1] * GRAVITY * dt;
    }
    pc_store_vehicle_body(&body, &loaded, &w->car, handling);

    /* Below the land it may not drive into a wall. */
    if (w->car_z < -STEP_UP && hits_wall(w) &&
        pc_find_ramp(&w->heights, at[0], at[1], &along) == NULL) {
        put_back(w, before);
    }

    if (airborne) {
        w->car_vz -= GRAVITY * dt;
        w->car_z += w->car_vz * dt;
    }
    if (!airborne || w->car_z <= ground) {
        w->car_z = fmaxf(pc_get_height(&w->heights, at[0], at[1]), ground);
        if (!airborne) {
            w->car_z = pc_get_height(&w->heights, at[0], at[1]);
        }
        w->car_vz = 0.0f;
    }
}
