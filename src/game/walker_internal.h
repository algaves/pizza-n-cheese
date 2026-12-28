#ifndef _PC_WALKER_INTERNAL_H
#define _PC_WALKER_INTERNAL_H

/* Shared by the files of the player on foot. */

#include "people_internal.h"

/*
 * True if he may stand at to, coming from from: not in the deep sea, up or
 * down no wall higher than a beach's, and nothing that stands or drives there.
 */
bool _pc_can_walk(const PC_WORLD *w, const PC_PLAYER *p,
                  const _PC_MOVERS *movers, const PC_VEC2 from,
                  const PC_VEC2 to);
/* A step of so many pixels to there, or along what is in the way. */
void _pc_slide_walker(PC_WORLD *w, PC_PLAYER *p, const _PC_MOVERS *movers,
                      const PC_VEC2 step);
/*
 * walker_door.c. The points of a kind's door, in vehicle axes: px to the nose
 * and to the right. Those of the passenger's door have y negated.
 */
enum {
    _PC_DOOR_STAND,
    _PC_DOOR_STEP,
    _PC_DOOR_DUCK,
    _PC_DOOR_HIPS,
    _PC_DOOR_SEAT,
    _PC_DOOR_POINTS
};
void _pc_get_door_point(PC_FLEET_KIND kind, int side, int point, PC_VEC2 out);
/* The world's place of a point in the axes of a vehicle at center, degrees. */
void _pc_place_beside(const float *center, float angle, const PC_VEC2 local,
                      PC_VEC2 out);
/* True if the door and he have room on that side of the vehicle. */
bool _pc_has_door_room(const PC_WORLD *w, const PC_PLAYER *p,
                       const _PC_MOVERS *movers, const PC_POLYGON *van,
                       PC_FLEET_KIND kind, int side);
/*
 * The side with room: first (0 or 1), or the passenger's if traffic is on the
 * driver's; else the other; else -1.
 */
int _pc_choose_door(const PC_WORLD *w, const PC_PLAYER *p,
                    const _PC_MOVERS *movers, const PC_POLYGON *van,
                    PC_FLEET_KIND kind, int first);

/* walker_sequence.c: the doors, from and to PC_SEAT_DRIVING. */
void _pc_begin_getting_out(PC_PLAYER *p, int side);
void _pc_begin_getting_in(PC_PLAYER *p, int side);
void _pc_step_sequence(PC_WORLD *w, PC_PLAYER *p, float dt);
/* walker_round.c: a step round the van to the door; true once there. */
bool _pc_run_to_door(PC_PLAYER *p, float dt);

/* Moves him by the controls, and vehicles move and fell him. */
void _pc_step_walker(PC_WORLD *w, PC_PLAYER *p, const PC_CONTROLS *input,
                     float dt);
/* The camera follows him, or else the van. */
void _pc_update_view(PC_PLAYER *p, float dt);

/* Where he stands outside a door: farther out with the boxes. */
void _pc_get_stand(const PC_PLAYER *p, int side, int point, PC_VEC2 out);

#endif
