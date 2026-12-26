/*
 * The small sprites that live on the water (DESIGN.md, "Animated water"):
 * glints on shallows and lakes, clots of foam that lap their edges. Their
 * places are picked when a chunk of the ground is baked. No SDL.
 */
#ifndef PC_WATER_H
#define PC_WATER_H

#include <stdbool.h>
#include <stdint.h>

#include "pc/level.h"

#define PC_WATER_PLACES 224 /* of a chunk, at most */
#define PC_WATER_SPRITES 60 /* alive at once */
#define PC_WATER_COLUMNS 16 /* ages, across water.png */
#define PC_WATER_ROWS 10

typedef enum PC_WATER_KIND {
    PC_GLINT_SHALLOW,
    PC_GLINT_LAKE,
    PC_LAP_BEACH,
    PC_LAP_WALL,
    PC_LAP_LAKE
} PC_WATER_KIND;

typedef struct PC_WATER_PLACE {
    float x, y;   /* a glint's place; a clot's on the shore */
    float nx, ny; /* of a clot: the unit vector to the land */
    uint32_t hash; /* of the place, or of the lap it is a clot of */
    uint8_t kind;  /* PC_WATER_KIND */
    uint8_t clot;  /* 0 to 6 along the lap */
} PC_WATER_PLACE;

typedef struct PC_WATER_CHUNK {
    int count;
    PC_WATER_PLACE places[PC_WATER_PLACES];
} PC_WATER_CHUNK;

typedef struct PC_WATER_SPRITE {
    PC_WATER_PLACE place;
    uint32_t born, turn; /* the step, and which of its turns this is */
} PC_WATER_SPRITE;

/* At the land's height, not at the sea's. */
static inline bool pc_is_on_lake(const PC_WATER_PLACE *p)
{
    return p->kind == PC_GLINT_LAKE || p->kind == PC_LAP_LAKE;
}

/* Zero it to start. */
typedef struct PC_WATER_LIFE {
    int count;
    PC_WATER_SPRITE sprites[PC_WATER_SPRITES];
} PC_WATER_LIFE;

/*
 * The places in the chunk that starts at (left, top) and is side px each way.
 * The same level gives the same places.
 */
void pc_pick_water(PC_WATER_CHUNK *out, const PC_LEVEL *level,
                   const PC_ROAD_NETWORK *network, float left, float top,
                   float side);

/* Ends the sprites that have run all their ages at this step. */
void pc_age_water(PC_WATER_LIFE *life, uint32_t step);

/*
 * Starts those of the chunk whose turn begins at this step, within radius of
 * the center, while fewer than limit are alive. One that has started stays.
 */
void pc_start_water(PC_WATER_LIFE *life, const PC_WATER_CHUNK *chunk,
                    uint32_t step, const PC_VEC2 center, float radius,
                    int limit);

/*
 * Where the sprite is, age steps after it was born, its width in px and its
 * cell of water.png. False if there is nothing to draw.
 */
bool pc_get_water_sprite(const PC_WATER_SPRITE *s, float age, PC_VEC2 at,
                         float *size, int *column, int *row);

#endif
