#ifndef _PC_DRIVE_SCENE_INTERNAL_H
#define _PC_DRIVE_SCENE_INTERNAL_H

/* Shared by the files that make up the driving scene. */

#include "pc/graphics.h"
#include "pc/stage.h"
#include "pc/world.h"

/* A node's kind is also its layer: drawn in this order. */
enum {
    _PC_DRIVE_TERRAIN,
    _PC_DRIVE_GRID,
    _PC_DRIVE_BODY, /* link: index into PC_WORLD.bodies */
    _PC_DRIVE_CAR,
    _PC_DRIVE_SENSOR,
    _PC_DRIVE_SPRITE /* the car's picture, over the sensor's near end */
};

/* The part of the world within radius of (cx, cy). */
void _pc_draw_terrain(PC_GRAPHICS *g, const PC_WORLD *w, float cx, float cy,
                      float radius);
void _pc_draw_grid(PC_GRAPHICS *g, float cx, float cy, float radius,
                   float thickness);

/* The scene's draw callback; context is the PC_GRAPHICS. */
void _pc_draw_drive_scene(const PC_STAGE *s, float alpha, void *context);

#endif
