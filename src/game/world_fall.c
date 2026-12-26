/*
 * The player's car on the heights: it falls off a sea wall, runs down the
 * ramp, and cannot climb a wall from below.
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

void _pc_step_fall(PC_WORLD *w, const PC_HANDLING *handling, float dt,
                   const PC_VEC2 before)
{
    const float *at = w->car.collider.center;
    const float ground = pc_get_height(&w->heights, at[0], at[1]);
    const bool airborne = w->car_z > ground + STEP_UP;
    PC_BODY loaded, body;

    if (w->heights.drop <= 0.0f) {
        return;
    }
    pc_load_vehicle_body(&loaded, &w->car, handling);
    body = loaded;
    if (airborne) { /* carried on by its own speed alone */
        pc_translate_polygon(&body.shape,
                             (PC_VEC2){body.velocity[0] * dt,
                                       body.velocity[1] * dt});
    } else if (pc_get_ramp_place(&w->heights, at[0], at[1]) >= 0.0f) {
        const float pull =
            GRAVITY * w->heights.drop / w->heights.ramp.length * dt;

        body.velocity[0] += w->heights.ramp.axis[0] * pull;
        body.velocity[1] += w->heights.ramp.axis[1] * pull;
    }
    pc_store_vehicle_body(&body, &loaded, &w->car, handling);

    /* Below the land it may not drive into the wall: back where it was. */
    if (w->car_z < -STEP_UP && hits_wall(w) &&
        pc_get_ramp_place(&w->heights, w->car.collider.center[0],
                          w->car.collider.center[1]) < 0.0f) {
        PC_VEC2 back = {before[0] - w->car.collider.center[0],
                              before[1] - w->car.collider.center[1]};

        pc_load_vehicle_body(&loaded, &w->car, handling);
        body = loaded;
        pc_translate_polygon(&body.shape, back);
        body.velocity[0] *= -0.2f;
        body.velocity[1] *= -0.2f;
        pc_store_vehicle_body(&body, &loaded, &w->car, handling);
    }

    if (airborne) {
        w->car_vz -= GRAVITY * dt;
        w->car_z += w->car_vz * dt;
    }
    if (!airborne || w->car_z <= ground) {
        w->car_z = pc_get_height(&w->heights, w->car.collider.center[0],
                                 w->car.collider.center[1]);
        if (w->car_z < ground) {
            w->car_z = ground;
        }
        w->car_vz = 0.0f;
    }
}

/* Prototype: one slipway on the main island's north west coast. */
void _pc_place_ramp(PC_WORLD *w)
{
    PC_RAMP *r = &w->heights.ramp;
    float along;
    int i;

    r->top[0] = -1789.0f;
    r->top[1] = -2182.0f;
    r->axis[0] = -0.79f;
    r->axis[1] = -0.613f;
    r->length = 120.0f;
    r->half_width = 45.0f;
    if (w->heights.drop <= 0.0f) {
        return;
    }
    /* It grips as a road, not as the water under it. */
    for (along = 0.0f; along < r->length; along += PC_TILE_SIZE / 2.0f) {
        for (i = -9; i <= 9; i++) {
            const float across = i * PC_TILE_SIZE / 2.0f;
            const float x = r->top[0] + r->axis[0] * along - r->axis[1] * across;
            const float y = r->top[1] + r->axis[1] * along + r->axis[0] * across;
            const int column = (int)(x / PC_TILE_SIZE + PC_MAP_SIDE / 2);
            const int row = (int)(y / PC_TILE_SIZE + PC_MAP_SIDE / 2);

            if (column >= 0 && row >= 0 && column < PC_MAP_SIDE &&
                row < PC_MAP_SIDE) {
                w->tiles[row * PC_MAP_SIDE + column] = PC_TERRAIN_ASPHALT;
            }
        }
    }
}
