/* Separating axis test, ported from pycarphysics (collisions/low.py). */
#ifndef PC_COLLISION_H
#define PC_COLLISION_H

#include <stdbool.h>

#include "pc/types.h"

/*
 * Returns true if two convex polygons overlap. mpv then receives the smallest
 * translation that moves a away from b.
 */
bool pc_collide_polygons(const PC_POLYGON *a, const PC_POLYGON *b,
                         PC_VEC2 mpv);

#endif
