/*
 * How much a tyre slips on its ground, and from when that shows: the rules of
 * docs/plans/tracks.md, "Slip". The marks use them; whatever else must start
 * with the marks, as a screech, calls the same. No SDL.
 */
#ifndef PC_TYRE_SLIP_H
#define PC_TYRE_SLIP_H

#include <stdbool.h>

#include "pc/handling.h"
#include "pc/level.h"

/* How a tyre's ground takes it: a row of the plan's table. */
typedef enum PC_TYRE_GROUND {
    PC_TYRE_HARD,
    PC_TYRE_PLANKS,
    PC_TYRE_SAND,
    PC_TYRE_GRASS,
    PC_TYRE_CROP,
    PC_TYRE_EARTH,
    PC_TYRE_MUD,
    PC_TYRE_GRAVEL,
    PC_TYRE_ICE,
    PC_TYRE_WATER,
    PC_TYRE_GROUNDS
} PC_TYRE_GROUND;

/*
 * The slip, m/s, from which a ground is marked and at which it is marked
 * fully, and the mark's strength at from.
 */
typedef struct PC_SLIP_RULE {
    float from, to, least;
} PC_SLIP_RULE;

extern const PC_SLIP_RULE pc_slip_rules[PC_TYRE_GROUNDS];

/* The ground at a point. It reads the level: not to be called every step. */
PC_TYRE_GROUND pc_get_tyre_ground(const PC_LEVEL *level,
                                  const PC_ROAD_NETWORK *network, float x,
                                  float y);

/* What a vehicle does, as its tyres feel it. */
typedef struct PC_TYRE_MOTION {
    float f, r;     /* m/s, forward and to the right */
    float yaw;      /* rad/s, to the right */
    float wheel;    /* the front wheels' angle, radians, to the right */
    float throttle; /* -1 to 1 */
    bool handbrake;
} PC_TYRE_MOTION;

typedef struct PC_TYRE_SLIP {
    float slide, across; /* m/s along the wheel and to its side */
    float slip;          /* the two together */
} PC_TYRE_SLIP;

#define PC_FRONT_AXLE 1.2f /* m from the middle, as the physics' wheels */
#define PC_REAR_AXLE 1.4f
#define PC_HALF_TRACK 0.75f

/* side: -1 the left wheel, 1 the right one, 0 the middle of the axle. */
void pc_get_tyre_slip(PC_TYRE_SLIP *out, const PC_HANDLING *h,
                      const PC_TYRE_MOTION *m, bool front, int side,
                      PC_TYRE_GROUND ground);

#endif
