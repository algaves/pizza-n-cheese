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
    _PC_DRIVE_SPRITE, /* the car's picture, over the sensor's near end */
    _PC_DRIVE_BUILDINGS /* over everything: they are tall */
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

/* A building's footprint of the ground's picture, moved from center by k. */
void _pc_draw_raised_ground(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                            const PC_BUILDING *b, const PC_VEC2 center,
                            float k, float scale);
/* The buildings within radius of (cx, cy), leaning away from center. */
void _pc_draw_buildings(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                        const PC_VEC2 center, float cx, float cy, float radius,
                        float scale);

/* The car at pose, zoom screen pixels per world pixel. */
void _pc_draw_car(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                  const PC_POSE *pose, float zoom);
void _pc_unload_car_atlas(PC_DRIVE_SCENE *scene);

/* The scene's draw callback; context is the PC_GRAPHICS. */
void _pc_draw_drive_scene(const PC_STAGE *s, float alpha, void *context);

#endif
