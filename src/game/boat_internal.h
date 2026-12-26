#ifndef _PC_BOAT_INTERNAL_H
#define _PC_BOAT_INTERNAL_H

/* Shared by the files that move the boats. */

#include "pc/world.h"

#define _PC_BOAT_PPM 9.0f    /* px a metre */
#define _PC_BOAT_THINK 8     /* steps between two looks around */
#define _PC_BOAT_CRUISE 0.6f /* of its top speed */

/*
 * The level's boats, ships and cranes, and those of its routes. Call it once
 * the tiles are set. Returns what did not fit, or NULL.
 */
const char *_pc_add_boats(PC_WORLD *w, const PC_LEVEL *level);
/* As new, still, with its bow toward angle, degrees clockwise from east. */
void _pc_place_boat(PC_VEHICLE *v, PC_BOAT_KIND kind, const PC_VEC2 at,
                    float angle);
/* On its route, so far along, already at speed. */
void _pc_launch_boat(PC_BOATS *boats, PC_BOAT *b, float along);

/* The mass and the resistance to turning, for the solver. */
void _pc_get_boat_handling(PC_HANDLING *h, PC_BOAT_KIND kind);
/* The fastest it turns, rad/s, at f m/s and that throttle; < 0 astern. */
float _pc_get_boat_turn(const PC_BOAT_LOOK *look, float f, float throttle);
void _pc_drive_boat(PC_VEHICLE *v, PC_BOAT_KIND kind,
                    const PC_CONTROLS *controls, float dt);
/*
 * Puts it back as it was before the step, bouncing off softly, if a side came
 * against the shore, a pier or a bridge.
 */
void _pc_keep_afloat(const PC_WORLD *w, PC_VEHICLE *v,
                     const PC_VEHICLE *before);

/* The place of a route at index, which may be past its end or negative. */
static inline const PC_SEA_PLACE *_pc_get_sea_place(const PC_SEA_ROUTE *r,
                                                    int index)
{
    return &r->places[(index % r->count + r->count) % r->count];
}

/* True if the player's car is down on the sea. */
static inline bool _pc_is_player_low(const PC_WORLD *w)
{
    return w->heights.drop > 0.0f && w->car_z < -w->heights.drop / 2.0f;
}

typedef enum _PC_BOAT_SIGHT {
    _PC_BOAT_CLEAR,
    _PC_BOAT_BESIDE, /* passing something */
    _PC_BOAT_BLOCKED /* something stands in the way, to be passed */
} _PC_BOAT_SIGHT;

/*
 * What a boat that sails has before it, at worst. *limit gets lower if it must
 * slow down, m/s.
 */
_PC_BOAT_SIGHT _pc_look_from_boat(const PC_WORLD *w, int index, float *limit);

/* What the player asked for, at the start of a step: on a boat, or off it. */
void _pc_use_boat(PC_WORLD *w);
/*
 * Leaves the boat where it is, if he is aboard, with the van's handling back.
 * The caller must then put PC_WORLD.car and car_z somewhere.
 */
void _pc_drop_boat(PC_WORLD *w);

/* The boats against each other and the player, with their hits. */
void _pc_collide_boats(PC_WORLD *w);
/*
 * All of the above, after the bodies' step, which starts the hits. player is
 * PC_WORLD.car before the step.
 */
void _pc_step_boats(PC_WORLD *w, const PC_VEHICLE *player, float dt);

#endif
