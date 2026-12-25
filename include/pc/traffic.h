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

#define PC_MAX_TRACKS 512
#define PC_MAX_TRACK_POINTS 8192
#define PC_MAX_JUNCTIONS 64
#define PC_MAX_TURNS 64        /* in one junction */
#define PC_TRACK_STEP 16.0f    /* longest distance between two points */
#define PC_STOP_CLEAR 24.0f    /* a lane stops this far before the crossing road */
#define PC_LEAST_RADIUS 45.0f  /* of a turn */
/* A lane shorter than this cannot hold a vehicle clear of both junctions. */
#define PC_SHORT_LANE 64.0f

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
    float length, step;    /* pixels in all, and between points */
    uint64_t conflicts;    /* a turn's: those it may not share the junction with */
} PC_TRACK;

typedef struct PC_JUNCTION {
    PC_VEC2 center; /* where the centerlines cross */
    int turns;
} PC_JUNCTION;

typedef struct PC_TRAFFIC_MAP {
    int track_count, lane_count, point_count, junction_count;
    PC_TRACK tracks[PC_MAX_TRACKS];
    PC_TRACK_POINT points[PC_MAX_TRACK_POINTS];
    PC_JUNCTION junctions[PC_MAX_JUNCTIONS];
} PC_TRAFFIC_MAP;

/*
 * False, and an empty map, if the roads do not form a network: no junctions,
 * two so near that no lane fits between, a lane that leads nowhere, or more
 * than fits. Vehicles drive on the right. Bare roads and dead ends past the
 * last junction have no tracks.
 */
bool pc_build_traffic_map(PC_TRAFFIC_MAP *map, const PC_ROAD_NETWORK *network);

/* The point at a distance along the track, and its unit direction. */
void pc_get_track_point(const PC_TRAFFIC_MAP *map, int track, float along,
                        PC_VEC2 point, PC_VEC2 direction);

#define PC_MAX_ROUTE 8 /* enough to cross every short lane in a row */

/* One vehicle of the traffic, driven as the player's is, by PC_CONTROLS. */
typedef struct PC_TRAFFIC_CAR {
    PC_VEHICLE vehicle;
    PC_CONTROLS controls; /* the last step's */
    PC_FLEET_KIND kind;
    int paint;                    /* index into pc_paints */
    uint16_t route[PC_MAX_ROUTE]; /* the track it is on, then the next ones */
    float along;                  /* its middle's place on route[0] */
    float target_speed;           /* pixels/s */
    uint32_t random;              /* its own, so that the others do not change it */
} PC_TRAFFIC_CAR;

typedef struct PC_TRAFFIC {
    PC_TRAFFIC_MAP map;
    uint32_t step; /* counts them; everything timed comes from it */
    int count;     /* 0 also if the level's roads form no map */
    PC_TRAFFIC_CAR cars[PC_MAX_TRAFFIC];
} PC_TRAFFIC;

#endif
