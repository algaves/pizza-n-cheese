/*
 * Filled shapes. Coordinates and thickness are in view units, so the view
 * transform scales them (a line 1 / zoom thick stays one pixel wide).
 */
#ifndef PC_SHAPE_H
#define PC_SHAPE_H

#include "pc/color.h"

struct PC_GRAPHICS;

/* A convex polygon of either winding, 3 to PC_MAX_DRAW_VERTICES corners. */
void pc_draw_filled_polygon(struct PC_GRAPHICS *g, const float *x,
                            const float *y, int count, PC_COLOR color);
void pc_draw_filled_rectangle(struct PC_GRAPHICS *g, float left, float top,
                              float right, float bottom, PC_COLOR color);
void pc_draw_line(struct PC_GRAPHICS *g, float x1, float y1, float x2,
                  float y2, PC_COLOR color, float thickness);

#endif
