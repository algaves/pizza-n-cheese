/*
 * The traffic: the tracks its vehicles follow, built from the roads, and the
 * vehicles. Plain data, in world pixels, y down. No SDL.
 */
#ifndef PC_TRAFFIC_H
#define PC_TRAFFIC_H

#include <stdbool.h>
#include <stdint.h>

#include "pc/controls.h"
#include "pc/fleet.h"
#include "pc/level.h"
#include "pc/types.h"
#include "pc/vehicle.h"

#define PC_MAX_TRACKS 4096
#define PC_MAX_TRACK_POINTS 65535 /* so that 16 bits hold any */
#define PC_MAX_JUNCTIONS 320
#define PC_MAX_TURNS 64        /* in one junction */
#define PC_MAX_LIGHTS 512
#define PC_TRACK_STEP 16.0f    /* longest distance between two points */
#define PC_STOP_CLEAR 24.0f    /* a lane stops this far before the crossing road */
#define PC_LEAST_RADIUS 45.0f  /* of a turn */
/* The shortest lane: a vehicle waits on it clear of both junctions. */
#define PC_LEAST_LANE 41.0f

typedef struct PC_TRACK_POINT {
    float x, y;
    float speed; /* the fastest here, pixels/s: slower in a curve */
} PC_TRACK_POINT;

/*
 * A lane between two junctions, or a turn (also straight on) across one: a
 * line of evenly spaced points. The lanes come first in the map, then each
 * lane's turns together.
 */
typedef struct PC_TRACK {
    uint16_t first, count; /* into points */
    uint16_t next;         /* a lane's first turn, a turn's exit lane */
    uint8_t next_count;    /* 1 for a turn */
    int8_t turn;           /* its bit in the junction; -1 if it is a lane */
    int16_t junction;      /* that a lane ends at, or a turn crosses */
    int16_t from;          /* the junction a lane leaves; a turn's lane */
    uint8_t road, lane;    /* a lane's: 0 is the rightmost */
    bool back;             /* a lane's: against its road's direction */
    int8_t phase;          /* PC_PHASE at a lane's end; -1 without a light */
    float length, step;    /* pixels in all, and between points */
    uint64_t conflicts;    /* a turn's: those it may not share the junction with */
} PC_TRACK;

typedef struct PC_JUNCTION {
    PC_VEC2 center; /* where the centerlines cross */
    int turns;
    int controller; /* of its lights; -1 if it has none */
} PC_JUNCTION;

/* A traffic light, on the curb to the right of the lanes it stops. */
typedef struct PC_LIGHT {
    PC_VEC2 foot;
    float angle; /* the way that traffic goes: degrees clockwise from east */
    int16_t controller;
    int8_t phase;
} PC_LIGHT;

/* About 1 MiB. */
typedef struct PC_TRAFFIC_MAP {
    const char *full; /* what did not fit, so that there is no map; or NULL */
    int track_count, lane_count, point_count, junction_count;
    PC_TRACK tracks[PC_MAX_TRACKS];
    PC_TRACK_POINT points[PC_MAX_TRACK_POINTS];
    PC_JUNCTION junctions[PC_MAX_JUNCTIONS];
    int controller_count, light_count;
    PC_LIGHT lights[PC_MAX_LIGHTS];
} PC_TRAFFIC_MAP;

/*
 * False, and an empty map, if the roads do not form a network: no junctions,
 * two so near that no lane fits between, a lane that leads nowhere; or, with
 * full set, more than fits. Vehicles drive on the right. Bare roads and dead ends past the
 * last junction have no tracks.
 */
bool pc_build_traffic_map(PC_TRAFFIC_MAP *map, const PC_ROAD_NETWORK *network);

/* The point at a distance along the track, and its unit direction. */
void pc_get_track_point(const PC_TRAFFIC_MAP *map, int track, float along,
                        PC_VEC2 point, PC_VEC2 direction);

#define PC_MAX_ROUTE 8 /* more than it sees ahead */
#define PC_MAX_HELD 4

typedef enum PC_TRAFFIC_STATE {
    PC_TRAFFIC_DRIVING,   /* along its route */
    PC_TRAFFIC_KNOCKED,   /* hit or pushed off: it brakes until it stands */
    PC_TRAFFIC_REJOINING, /* back to the nearest track, slowly */
    PC_TRAFFIC_STUCK,     /* broken down, or it found no way back */
    PC_TRAFFIC_CHASING    /* police off its lane, after the player */
} PC_TRAFFIC_STATE;

/* What a vehicle of an emergency event is doing: see pc/events.h. */
typedef enum PC_DUTY {
    PC_DUTY_NONE,
    PC_DUTY_RESPONDER,
    PC_DUTY_FUGITIVE,
    PC_DUTY_PURSUER
} PC_DUTY;

/* One vehicle of the traffic, driven as the player's is, by PC_CONTROLS. */
typedef struct PC_TRAFFIC_CAR {
    PC_VEHICLE vehicle;
    PC_CONTROLS controls; /* the last step's */
    PC_FLEET_KIND kind;
    uint8_t duty; /* PC_DUTY */
    bool homing;  /* chasing: straight at the player, not back to its lane */
    /*
     * Pixels right of its track that it drives now, and wants to: to pass
     * others on duty, or to make way.
     */
    float aside, aim;
    int paint;                    /* its kind's colour: 0, or pc_fleet paints[paint - 1] */
    uint16_t route[PC_MAX_ROUTE]; /* the track it is on, then the next ones */
    float along;                  /* its middle's place on route[0] */
    float target_speed;           /* pixels/s; negative in reverse */
    PC_TRAFFIC_STATE state;
    int state_steps; /* since it changed */
    int reversing;   /* steps left of backing away */
    /*
     * The turns it may drive, and nobody else a conflicting one. It asks for
     * one before its stop line and gives it back when its tail leaves it.
     */
    int held_count;
    uint16_t held[PC_MAX_HELD];
    uint32_t arrived; /* the step it first asked for one; 0 if it is not */
    uint32_t waited_from; /* arrived, for the last one that it was given */
    int still;        /* steps it has been standing, or since it got a turn */
    int stood;        /* the same, whatever it is given */
    int sea_steps;    /* and with its middle in the sea: it is stuck */
    uint32_t random;              /* its own, so that the others do not change it */
} PC_TRAFFIC_CAR;

typedef struct PC_TRAFFIC {
    PC_TRAFFIC_MAP map;
    uint32_t step; /* counts them; everything timed comes from it */
    int count;     /* 0 also if the level's roads form no map */
    PC_TRAFFIC_CAR cars[PC_MAX_TRAFFIC];
} PC_TRAFFIC;

/*
 * A junction's roads take turns. Where the level splits one, the way that comes
 * against who turns left has green a little before the other, and that one keeps
 * it a little after: the cycle is longer for all with that controller.
 */
typedef enum PC_PHASE {
    PC_PHASE_ALONG,  /* the road that goes east and west */
    PC_PHASE_ACROSS, /* the other */
    PC_PHASE_SIDE,   /* in a longer cycle: the road that is not split, */
    PC_PHASE_FIRST,  /* the split one's way that goes first, */
    PC_PHASE_SECOND, /* the way that goes last, */
    PC_PHASE_BOTH    /* and both: at a junction that only shares the lights, and
                        for people who cross that road */
} PC_PHASE;

typedef enum PC_LAMP { PC_LAMP_RED, PC_LAMP_AMBER, PC_LAMP_GREEN } PC_LAMP;

/*
 * The lamp lit at a step. Each controller shows green to one PC_PHASE, then
 * amber, then red to all, then the same to the other road's.
 */
PC_LAMP pc_get_lamp(int controller, int phase, uint32_t step);

#endif
