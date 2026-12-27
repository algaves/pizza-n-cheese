#ifndef _PC_WALKER_INTERNAL_H
#define _PC_WALKER_INTERNAL_H

/* Shared by the files of the player on foot. */

#include "people_internal.h"

/*
 * True if he may stand at to, coming from from: not in the deep sea, up or
 * down no wall higher than a beach's, and nothing that stands or drives there.
 */
bool _pc_can_walk(const PC_WORLD *w, const _PC_MOVERS *movers,
                  const PC_VEC2 from, const PC_VEC2 to);
/* A step of so many pixels to there, or along what is in the way. */
void _pc_slide_walker(PC_WORLD *w, const _PC_MOVERS *movers,
                      const PC_VEC2 step);
/* Moves him by the controls, and vehicles move and fell him. */
void _pc_step_walker(PC_WORLD *w, const PC_CONTROLS *input, float dt);
/* The camera follows him, or else the van. */
void _pc_update_view(PC_WORLD *w, float dt);

#endif
