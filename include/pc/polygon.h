/* Convex polygons, ported from pycarphysics (collisions/shapes.py). */
#ifndef PC_POLYGON_H
#define PC_POLYGON_H

#include <stdbool.h>

#include "pc/types.h"

/* Must stay a multiple of 4: the SIMD projection reads vertices in groups. */
#define PC_MAX_VERTICES 16

struct PC_POLYGON {
    /*
     * Coordinates are split so four vertices can be processed at once. Unused
     * lanes up to the next multiple of 4 repeat vertex 0.
     */
    float x[PC_MAX_VERTICES];
    float y[PC_MAX_VERTICES];
    int count;
    PC_VEC2 center;
    float angle; /* degrees */
};

/* Returns false if count is not in [3, PC_MAX_VERTICES]. */
bool pc_init_polygon(PC_POLYGON *p, PC_VEC2 *points, int count,
                      PC_VEC2 center);

/* Vertices (0,0) (w,0) (w,h) (0,h), centered on (w/2, h/2). */
void pc_init_rectangle_polygon(PC_POLYGON *p, float width, float height);

/* Number of lanes to visit: count rounded up to a multiple of 4. */
int pc_get_polygon_lanes(const PC_POLYGON *p);

void pc_translate_polygon(PC_POLYGON *p, PC_VEC2 offset);
void pc_set_polygon_position(PC_POLYGON *p, PC_VEC2 position);

/* origin may be NULL to rotate around the polygon's center. */
void pc_rotate_polygon(PC_POLYGON *p, float degrees, const float *origin);
void pc_set_polygon_angle(PC_POLYGON *p, float degrees);

void pc_scale_polygon(PC_POLYGON *p, float sx, float sy);

#endif
