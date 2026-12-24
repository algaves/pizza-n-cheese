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
 * assets/tiles.png, made by art/render_tiles.py: square tiles in this order,
 * each in a cell with its edge pixels repeated around it for filtering.
 */
#define _PC_ATLAS_COLUMNS 8
#define _PC_ATLAS_CELL 68
#define _PC_ATLAS_BORDER 2
#define _PC_ATLAS_TILE 64

/* A curb or line is named after the side of its tile that has it (or road). */
enum {
    _PC_TILE_ASPHALT = 0, /* 4: plain, stain, crack, patch */
    _PC_TILE_EDGE_N = 4,
    _PC_TILE_EDGE_E,
    _PC_TILE_EDGE_S,
    _PC_TILE_EDGE_W,
    _PC_TILE_LANE_H,
    _PC_TILE_LANE_V,
    _PC_TILE_SIDEWALK,
    _PC_TILE_CURB_N,
    _PC_TILE_CURB_E,
    _PC_TILE_CURB_S,
    _PC_TILE_CURB_W,
    _PC_TILE_CURB_OUTER_NE,
    _PC_TILE_CURB_OUTER_NW,
    _PC_TILE_CURB_OUTER_SE,
    _PC_TILE_CURB_OUTER_SW,
    _PC_TILE_CURB_INNER_NE,
    _PC_TILE_CURB_INNER_NW,
    _PC_TILE_CURB_INNER_SE,
    _PC_TILE_CURB_INNER_SW,
    _PC_TILE_GRASS = 23,     /* 4 */
    _PC_TILE_GRASS_DIRT = 27, /* 4: N, E, S, W */
    _PC_TILE_DIRT = 31,      /* 2, as the ones below */
    _PC_TILE_GRAVEL = 33,
    _PC_TILE_SAND = 35,
    _PC_TILE_MUD = 37,
    _PC_TILE_WATER = 39,
    _PC_TILE_ICE = 41
};

/* The atlas tile of a map cell; cells outside the map are asphalt. */
int _pc_get_ground_tile(const PC_TERRAIN_MAP *map, int column, int row);
/* The part of the world within radius of (cx, cy) that view puts on screen. */
void _pc_draw_terrain(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                      const PC_TRANSFORM *view, float cx, float cy,
                      float radius);

/* The scene's draw callback; context is the PC_GRAPHICS. */
void _pc_draw_drive_scene(const PC_STAGE *s, float alpha, void *context);

#endif
