/*
 * Collision responses, ported from pycarphysics (collisions/response.py).
 * move is the vector returned by pc_collide_polygons.
 */
#ifndef PC_RESPONSE_H
#define PC_RESPONSE_H

#include "pc/types.h"

void pc_slide_vehicle(PC_VEHICLE *v, PC_VEC2 move);
void pc_bounce_vehicle(PC_VEHICLE *v, PC_VEC2 move);
void pc_push_vehicle(PC_VEHICLE *v, PC_POLYGON *other, PC_VEC2 move);

/*
 * Physical contacts for cars moved by pc_drive_vehicle: only the speed into the
 * obstacle changes, so the car slides along it.
 */

/* Immovable obstacle. restitution in [0, 1] is how much of the hit bounces. */
void pc_collide_vehicle_wall(PC_VEHICLE *v, PC_VEC2 move, float restitution);

/* Movable obstacle: it gives way and the car loses part of its speed. */
void pc_shove_vehicle(PC_VEHICLE *v, PC_POLYGON *other, PC_VEC2 move);

#endif
