/*
 * Buildings seen with volume, as in top-down games of the 1990s: the roof is
 * the footprint scaled away from a vanishing point, and the walls between the
 * two show on the sides that face it. All in world pixels. No SDL.
 */
#ifndef PC_BUILDING_VIEW_H
#define PC_BUILDING_VIEW_H

#include <stdbool.h>

#include "pc/level.h"

#define PC_FLOOR_HEIGHT 27.0f  /* 3 m */
#define PC_EYE_HEIGHT 540.0f   /* of the viewer: lower leans the walls more */

typedef enum PC_WALL_SIDE {
    PC_WALL_NORTH,
    PC_WALL_EAST,
    PC_WALL_SOUTH,
    PC_WALL_WEST,
    PC_WALL_SIDES
} PC_WALL_SIDE;

/* How far from the vanishing point a point at this height is drawn. */
float pc_get_height_scale(float height);

/* point moved away from center by scale, on the ground plane. */
void pc_project_point(PC_VEC2 out, const PC_VEC2 point, const PC_VEC2 center,
                      float scale);

/* True if the wall faces center, seen from the unturned building. */
bool pc_is_wall_visible(const PC_BUILDING *b, PC_WALL_SIDE side,
                        const PC_VEC2 center);

/* An unturned wall's ends on the ground, west to east or north to south. */
void pc_get_wall_ends(const PC_BUILDING *b, PC_WALL_SIDE side, PC_VEC2 from,
                      PC_VEC2 to);

/*
 * Writes into order the indices of the buildings to draw, farthest first: each
 * one before those that cover it as seen from center. which holds the count
 * indices into buildings to order, at most PC_MAX_BUILDINGS of them.
 */
void pc_sort_buildings(const PC_BUILDING *buildings, const int *which,
                       int count, const PC_VEC2 center, int *order);

#endif
