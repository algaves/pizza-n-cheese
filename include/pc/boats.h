/*
 * The boats: those that lie at the piers or at anchor, and those that sail along
 * the level's routes. PC_WORLD has them. World pixels, y down. No SDL.
 */
#ifndef PC_BOATS_H
#define PC_BOATS_H

#include <stdbool.h>
#include <stdint.h>

#include "pc/controls.h"
#include "pc/handling.h"
#include "pc/types.h"
#include "pc/vehicle.h"

#define PC_MAX_BOATS 192
#define PC_MAX_SEA_ROUTES 16
#define PC_MAX_SEA_ROUTE_POINTS 128 /* in the level */
#define PC_SEA_STEP 16.0f           /* px between two places of a way */
#define PC_MAX_SEA_PLACES 640       /* of one: some 10000 px */
#define PC_MAX_CRANES 16
#define PC_BOAT_PAINTS 3 /* the kind's own colour, and at most two more */

typedef enum PC_BOAT_KIND {
    PC_BOAT_PIZZA,
    PC_BOAT_SPEED,
    PC_BOAT_LAUNCH,
    PC_BOAT_FISHING,
    PC_BOAT_SAIL, /* never under way by itself */
    PC_BOAT_PATROL,
    PC_BOAT_TRAWLER,
    PC_BOAT_CUTTER,
    PC_BOAT_CARGO, /* the ships stay where they are */
    PC_BOAT_FERRY,
    PC_BOAT_KINDS
} PC_BOAT_KIND;

/* What a kind is; the pictures' measures are DESIGN.md's. */
typedef struct PC_BOAT_LOOK {
    const char *name; /* of its pictures and in the level */
    const char *paints[PC_BOAT_PAINTS - 1];
    float mass;       /* kg */
    float top, push;  /* m/s, and m/s^2 from standing */
    float bend;       /* px, the tightest turn it makes */
    float length, width;
    float cell[2], shadow[2]; /* px a cell of its pictures covers */
    float hull[4][2]; /* the port side from the stern on, y > 0; */
    float bow;        /* and the point where the sides meet */
} PC_BOAT_LOOK;

extern const PC_BOAT_LOOK pc_boats[PC_BOAT_KINDS];

/* PC_BOAT_KINDS if there is none. */
PC_BOAT_KIND pc_find_boat(const char *name);

/* In the world, px/s. */
void pc_get_boat_velocity(const PC_VEHICLE *v, PC_VEC2 out);

typedef enum PC_BOAT_STATE {
    PC_BOAT_MOORED, /* nothing moves it */
    PC_BOAT_SAILING,
    PC_BOAT_BOARDED /* by the player: PC_WORLD.car moves it */
} PC_BOAT_STATE;

typedef struct PC_BOAT {
    uint8_t kind, paint, state;
    int8_t route;       /* -1: none */
    PC_VEHICLE vehicle; /* its place and speed: its engine is not used */
    PC_CONTROLS controls;
    float along;        /* px of its route */
    float target;       /* m/s */
    float aside;        /* px to the right of its route, to pass others */
    float mark;         /* where on it it last got on, */
    int stalled;        /* and the steps since */
    int still, reversing; /* steps */
} PC_BOAT;

/* A place of a way, and how fast its bends let a boat go there, m/s. */
typedef struct PC_SEA_PLACE {
    float x, y, speed;
} PC_SEA_PLACE;

/* A closed way over the water, a place each PC_SEA_STEP px. */
typedef struct PC_SEA_ROUTE {
    int count;
    PC_SEA_PLACE places[PC_MAX_SEA_PLACES];
} PC_SEA_ROUTE;

typedef struct PC_BOATS {
    int count;
    PC_BOAT items[PC_MAX_BOATS]; /* first those that sail */
    int route_count;
    PC_SEA_ROUTE routes[PC_MAX_SEA_ROUTES];
    int ashore; /* of the level's, left out because they are not on water */
    uint32_t step;
    int aboard;      /* the boat that the player drives, + 1; 0: none */
    bool asked;      /* he wants to get on or off: the next step tries */
    PC_HANDLING van; /* PC_WORLD.handling, while he is aboard */
    /* Only a picture: x along the pier it stands on. */
    int crane_count;
    struct {
        PC_VEC2 at;
        float angle; /* degrees clockwise */
    } cranes[PC_MAX_CRANES];
} PC_BOATS;

#endif
