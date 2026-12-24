#ifndef _PC_DRIVE_SCENE_INTERNAL_H
#define _PC_DRIVE_SCENE_INTERNAL_H

/* Shared by the files that make up the driving scene. */

#include "pc/drive_scene.h"

/* A node's kind is also its layer: drawn in this order. */
enum {
    _PC_DRIVE_TERRAIN,
    _PC_DRIVE_BODY, /* link: index into PC_WORLD.bodies */
    _PC_DRIVE_CAR,
    _PC_DRIVE_SENSOR,
    _PC_DRIVE_SPRITE /* the car's picture, over the sensor's near end */
};

/*
 * The baked chunks are centred on the map and reach 120 px past it, enough for
 * the round end of a road leaving it; one more chunk surrounds them.
 */
#define _PC_GROUND_ORIGIN (-PC_GROUND_CHUNKS * PC_CHUNK_PIXELS / 2)
#define _PC_OUTER_CHUNK (PC_GROUND_CHUNKS * PC_GROUND_CHUNKS)

/* Parses assets/level.txt and bakes its ground. */
bool _pc_load_ground(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g);
void _pc_unload_ground(PC_DRIVE_SCENE *scene);
/* The part of the world within radius of (cx, cy) that view puts on screen. */
void _pc_draw_terrain(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                      const PC_TRANSFORM *view, float cx, float cy,
                      float radius);

/* The scene's draw callback; context is the PC_GRAPHICS. */
void _pc_draw_drive_scene(const PC_STAGE *s, float alpha, void *context);

#endif
