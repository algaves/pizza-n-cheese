/*
 * Lets a car driven by pc_drive_vehicle take part in collisions. PC_VEHICLE
 * stays the owner of the car's state; the body is a view of it for one step.
 */
#ifndef PC_VEHICLE_BODY_H
#define PC_VEHICLE_BODY_H

#include "pc/types.h"

/*
 * A dynamic body with the collider as shape, mass h->mass (not chassis.mass),
 * inverse_inertia = 1 / (h->inertia * pixels_per_meter^2), the velocity turned
 * from (forward, right) * ppu into world pixels/s, and angular_velocity copied
 * as is.
 */
void pc_load_vehicle_body(PC_BODY *body, const PC_VEHICLE *v,
                          const PC_HANDLING *h);

/*
 * Applies to the car the change from "loaded" (as pc_load_vehicle_body left
 * it) to "solved". Does nothing if the body did not change. If the velocity
 * changed by a real hit (over 0.25 m/s or rad/s) it sets v->knock = 0.5, and any change while
 * knock is running renews it.
 */
void pc_store_vehicle_body(const PC_BODY *solved, const PC_BODY *loaded,
                           PC_VEHICLE *v, const PC_HANDLING *h);

#endif
