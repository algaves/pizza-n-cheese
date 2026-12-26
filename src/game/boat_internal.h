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
/* The level's route in equal steps; false if it is too long, or too short. */
bool _pc_build_sea_route(PC_SEA_ROUTE *r, const PC_LEVEL_ROUTE *from);
/* On its route, so far along, already at speed. */
void _pc_launch_boat(PC_BOATS *boats, PC_BOAT *b, float along);

/* The mass and the resistance to turning, for the solver. */
void _pc_get_boat_handling(PC_HANDLING *h, PC_BOAT_KIND kind);
/* The fastest it turns, rad/s, at f m/s and that throttle; < 0 astern. */
float _pc_get_boat_turn(const PC_BOAT_LOOK *look, float f, float throttle);
void _pc_drive_boat(PC_VEHICLE *v, PC_BOAT_KIND kind,
                    const PC_CONTROLS *controls, float dt);
/* True on the shore or a deck; not on what a slipway paves under water. */
bool _pc_is_ashore(const PC_WORLD *w, const PC_TERRAIN_MAP *map, float x,
                   float y);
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

/* True if he is on the water below a vehicle there, so not in its way. */
static inline bool _pc_is_player_below(const PC_WORLD *w, const PC_VEC2 at)
{
    return pc_is_aboard(w) ||
           (_pc_is_player_low(w) &&
            pc_get_height(&w->heights, at[0], at[1]) >=
                -w->heights.drop / 2.0f);
}

#define _PC_BOAT_ASIDE 42.0f /* px at most that a boat leaves its way */

/* What a boat that sails has on its way. */
typedef struct _PC_BOAT_VIEW {
    float limit; /* m/s: how fast it may go */
    float gap;   /* px to the nearest to pass */
    float aside; /* and how far to move over for it, > 0 to the right */
    bool blocked, beside; /* something is to be passed; is being passed */
} _PC_BOAT_VIEW;

void _pc_look_from_boat(const PC_WORLD *w, int index, _PC_BOAT_VIEW *view);
/* From the point to the nearest side of the shape. */
float _pc_get_shape_distance(const PC_POLYGON *p, const PC_VEC2 at);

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
