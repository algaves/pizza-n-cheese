/*
 * The level: terrain zones and roads read from a text file, and what is at a
 * point of it. The physics grid and the ground picture both come from
 * pc_get_level_spot, so what is seen is what grips. No SDL.
 *
 * Positions are world pixels, y down. File format, one statement per line,
 * '#' starts a comment. Everything must be within 4480 of the origin, where
 * the map ends:
 *
 *   zone <terrain> <left> <top> <width> <height> [square]
 *       terrain: asphalt, dirt, gravel, grass, sand, mud, water, ice or
 *       paving. Later zones cover earlier ones. Outside every zone and road
 *       the ground is paving, which grips as asphalt. Edges are ragged,
 *       except with square (and for paving): exact, with a stone border
 *       around a square terrain, as around a park.
 *   parked <delivery_a|delivery_b|delivery_c|hatchback|familiar|
 *           wagon|suv|minivan|ambulance> <x> <y> <degrees>
 *       A vehicle left standing, which can be pushed. The angle is clockwise
 *       on screen from east.
 *   traffic <count>
 *       How many vehicles drive around, 0 to 48; without it, none. They need
 *       roads that cross and lead from one to another: a closed ring around
 *       the rest is the simple way.
 *   building <left> <top> <width> <height> [floors <1-4>]
 *            [home|shop|office|warehouse|clock|market]
 *       A solid block, 1 floor unless said, with a flat roof, walls seen as
 *       the car passes and a shadow to the south east. Keep it clear
 *       of roads: it covers whatever is under it. In the demo, keep the
 *       boulder's way clear too: y 200, x -270 to 270.
 *   road <width> [street|avenue|boulevard] [lanes <n>] [oneway]
 *        [parking [left|right]]
 *       Without a kind it is a street. A street has 2 lanes, an avenue and a
 *       boulevard 4, unless lanes says 1 to 8. A two way road needs an even
 *       number; a boulevard has a grass median and cannot be oneway. A oneway
 *       road runs from its first point on, and has arrows. parking adds bays
 *       along both sides, or one: left and right are as seen going forward.
 *       Its lanes must be at least PC_MIN_LANE wide, unless only the width is
 *       given.
 *   <x> <y>          one point per line, at least two
 *   close            joins the last point to the first; or
 *   end              leaves the road open
 */
#ifndef PC_LEVEL_H
#define PC_LEVEL_H

#include <stdbool.h>
#include <stddef.h>

#include "pc/fleet.h"
#include "pc/terrain.h"
#include "pc/types.h"

#define PC_MAX_LEVEL_BYTES 262144 /* of its text, with a final 0 */
#define PC_MAX_ZONES 64
#define PC_MAX_ROADS 128
#define PC_MAX_BUILDINGS 768
#define PC_MAX_PARKED 16
#define PC_MAX_TRAFFIC 48
#define PC_ROAD_RUN 32 /* segments that share a bounding box */
#define PC_SHADOW 12.0f /* pixels a building's shadow reaches */
#define PC_MAX_ROAD_POINTS 128
#define PC_MAX_ROAD_SAMPLES 2560 /* some 18000 px; whole runs */
#define PC_ROAD_SAMPLE_STEP 8.0f /* longest distance between two samples */

#define PC_MEDIAN_HALF 16.0f   /* a boulevard's median, from its centerline */
#define PC_PARKING_DEPTH 22.0f /* a parking bay, from the road's edge */
#define PC_PARKING_LEFT 1
#define PC_PARKING_RIGHT 2
#define PC_MAX_LANES 8
#define PC_MIN_LANE 18.0f
#define PC_EDGE_MARGIN 7.0f /* from a road's edge to its outer lane */

typedef enum PC_ROAD_TYPE {
    PC_ROAD_STREET, /* also a road with no kind */
    PC_ROAD_AVENUE,
    PC_ROAD_BOULEVARD
} PC_ROAD_TYPE;

#define PC_MAX_FLOORS 4

typedef enum PC_BUILDING_KIND {
    PC_BUILDING_PLAIN, /* none named */
    PC_BUILDING_HOME,
    PC_BUILDING_SHOP,
    PC_BUILDING_OFFICE,
    PC_BUILDING_WAREHOUSE,
    PC_BUILDING_CLOCK,
    PC_BUILDING_MARKET,
    PC_BUILDING_KINDS
} PC_BUILDING_KIND;

typedef struct PC_BUILDING {
    float left, top, width, height; /* the footprint */
    int floors;                     /* 1 to PC_MAX_FLOORS */
    PC_BUILDING_KIND kind;
} PC_BUILDING;

typedef struct PC_PARKED {
    float x, y;  /* its centre */
    float angle; /* degrees clockwise on screen from east */
    PC_FLEET_KIND kind;
} PC_PARKED;

typedef struct PC_ZONE {
    PC_TERRAIN_TYPE terrain;
    float left, top, width, height;
    bool square; /* exact edges */
    bool paved;  /* paving slabs; terrain is asphalt */
} PC_ZONE;

typedef struct PC_ROAD {
    float width;
    bool closed;
    int count;
    PC_VEC2 points[PC_MAX_ROAD_POINTS];
    PC_ROAD_TYPE type;
    int parking; /* PC_PARKING_LEFT | PC_PARKING_RIGHT */
    int lanes;   /* 1 to PC_MAX_LANES; 0 counts as 2 */
    bool oneway;
} PC_ROAD;

/* Big (about 150 KiB), as the next two: keep them in static storage. */
typedef struct PC_LEVEL {
    int zone_count, road_count;
    PC_ZONE zones[PC_MAX_ZONES];
    int building_count;
    PC_BUILDING buildings[PC_MAX_BUILDINGS];
    int parked_count;
    PC_PARKED parked[PC_MAX_PARKED];
    int traffic_count;
    PC_ROAD roads[PC_MAX_ROADS];
} PC_LEVEL;

/* A road's centerline as a polyline along a Catmull-Rom curve. */
typedef struct PC_ROAD_SAMPLE {
    float x, y;
    float distance; /* along the road from its first point */
} PC_ROAD_SAMPLE;

typedef struct PC_ROAD_PATH {
    float width;
    bool closed; /* then the last sample repeats the first */
    int count;
    PC_ROAD_SAMPLE samples[PC_MAX_ROAD_SAMPLES];
    PC_ROAD_TYPE type;
    int parking, lanes;
    bool oneway;
    float min_x, min_y, max_x, max_y; /* of the centerline */
    /* The same for each run of segments: left, top, right, bottom */
    float runs[PC_MAX_ROAD_SAMPLES / PC_ROAD_RUN][4];
} PC_ROAD_PATH;

/* About 4 MiB. */
typedef struct PC_ROAD_NETWORK {
    int count;
    PC_ROAD_PATH paths[PC_MAX_ROADS];
} PC_ROAD_NETWORK;

/* What the roads are like at a point. */
typedef struct PC_ROAD_HIT {
    float edge;   /* signed distance to the nearest road edge: < 0 inside */
    float offset; /* distance to that road's centerline */
    float along;  /* that road's distance at the nearest centerline point */
    int roads;    /* roads whose surface covers the point: > 1 is a junction */
    /* Of the nearest road: */
    float half;   /* its half width */
    float end;    /* along it to its nearest open end; large on a loop */
    bool right;   /* the point is right of the centerline, going forward */
    PC_ROAD_TYPE type;
    int parking, lanes;
    bool oneway;
    PC_VEC2 away; /* unit vector to the point from the centerline */
    float other;  /* edge of the second nearest road; large if none near */
    float other_end; /* along that one to its nearest open end */
    float ahead;     /* 1 if this road leads straight to it, -1 away from it */
} PC_ROAD_HIT;

typedef struct PC_SPOT {
    PC_TERRAIN_TYPE terrain; /* what the physics uses; asphalt if paved */
    bool paved;              /* paving slabs, not asphalt */
    bool median;             /* a boulevard's grass median */
    float border; /* inside a square terrain, to its edge; else large */
    PC_VEC2 inward; /* the way border grows; 0, 0 where not known */
    PC_ROAD_HIT road;
    const PC_BUILDING *building; /* whose roof this is, or NULL */
    bool shadow;                 /* in a building's shadow */
} PC_SPOT;

/* On failure returns false and writes "line N: ..." to error. */
bool pc_parse_level(PC_LEVEL *level, const char *text, char *error,
                    size_t error_size);

/*
 * False if a road is longer than PC_MAX_ROAD_SAMPLES: the last of the network,
 * which is cut there and lacks the rest.
 */
bool pc_build_road_network(PC_ROAD_NETWORK *network, const PC_LEVEL *level);

/* With no road near, edge is large and roads is 0. */
void pc_find_road(PC_ROAD_HIT *hit, const PC_ROAD_NETWORK *network, float x,
                  float y);

void pc_get_level_spot(PC_SPOT *spot, const PC_LEVEL *level,
                       const PC_ROAD_NETWORK *network, float x, float y);

/* Deterministic value noise in [0, 1], smooth, one feature per unit. */
float pc_get_noise(float x, float y);

#endif
