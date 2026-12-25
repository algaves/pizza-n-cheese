#ifndef _PC_WORLD_INTERNAL_H
#define _PC_WORLD_INTERNAL_H

/* Shared by the files that make up the demo scene. */

#include <stdint.h>

#include "pc/body.h"
#include "pc/world.h"

#define _PC_BOULDER_LANE 200.0f /* y it patrols along */

void _pc_add_parked_bodies(PC_WORLD *w, const PC_LEVEL *level);
void _pc_add_buildings(PC_WORLD *w, const PC_LEVEL *level);

/*
 * The bodies one step solves together: PC_WORLD.bodies from 0, the parked
 * vehicles from parked, copies of the buildings near something that moves from
 * buildings, and the player's car last, at player.
 */
typedef struct _PC_SCRATCH {
    PC_BODY bodies[PC_WORLD_BODY_COUNT + PC_MAX_PARKED + PC_MAX_BUILDINGS + 1];
    int parked, buildings, player;
    int building_index[PC_MAX_BUILDINGS]; /* in PC_WORLD.buildings */
} _PC_SCRATCH;

/*
 * Copies to s the buildings that the player or a body before s->buildings may
 * be touching, and sets s->player just after them.
 */
void _pc_add_near_buildings(const PC_WORLD *w, const PC_BODY *player,
                            _PC_SCRATCH *s);

/* Fills w->hits and damages the vehicles. Call it before the solved bodies are copied back. */
void _pc_record_hits(PC_WORLD *w, const _PC_SCRATCH *s,
                     const PC_CONTACT *contacts, float (*impulses)[2],
                     int count, float dt);

/* Steps the loose bodies, then collides them and the car. */
void _pc_step_bodies(PC_WORLD *w, const PC_TERRAIN_MAP *map, float dt);

/* Fills the PC_MAP_SIDE by PC_MAP_SIDE terrain grid of the demo. */
void _pc_init_tiles(uint8_t *tiles);

#endif
