/* What the car's two axles are standing on, and driving over it. */
#ifndef PC_GROUND_H
#define PC_GROUND_H

#include "pc/controls.h"
#include "pc/types.h"

/* Index 0 is the front axle, 1 the rear one. */
typedef struct PC_GROUND {
    float grip[2];
    float stiffness[2];
    float rolling[2]; /* extra, times the axle's weight */
    float drag;       /* extra, N per (m/s)^2, both axles */
} PC_GROUND;

/* Asphalt: no change to the car. */
void pc_init_ground(PC_GROUND *ground);

/*
 * Averages the terrain under the two wheels of each axle. With c the collider
 * center, a its angle, f = (cos a, sin a) and r = (-sin a, cos a), the wheels
 * are at c + f * axle * pixels_per_meter +- r * track / 2 * pixels_per_meter,
 * the axle offset being front_axle or -rear_axle.
 */
void pc_sample_ground(PC_GROUND *ground, const PC_VEHICLE *v,
                      const PC_HANDLING *h, const PC_TERRAIN_MAP *map);

/*
 * pc_drive_vehicle on a given ground, with analog controls. ground may be NULL
 * (asphalt).
 *
 * The wheel target is steering * limit, approached at steer_rate. |throttle|
 * scales engine and brake force; its sign is used as before. Per axle: the
 * friction limit is scaled by grip[i], the cornering stiffness by
 * stiffness[i], and resistance grows by rolling[i] times the axle's load.
 * drag adds to h->drag. Extra rolling is capped at 60% of the rear axle's
 * traction, so the car can always start; weight transfer scales with the mean
 * grip; steering exactly 0 returns at steer_return. While v->knock > 0 the low speed blend is skipped and
 * knock counts down by dt.
 *
 * With ground NULL and controls of exactly -1, 0 or 1 it matches the previous
 * pc_drive_vehicle (tests/drive_trace.h), which becomes a wrapper of this.
 */
void pc_drive_vehicle_on(PC_VEHICLE *v, const PC_HANDLING *h,
                         const PC_GROUND *ground, const PC_CONTROLS *controls,
                         float dt);

#endif
