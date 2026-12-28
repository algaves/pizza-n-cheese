/*
 * The level: terrain zones and roads read from a text file, and what is at a
 * point of it. The physics grid and the ground picture both come from
 * pc_get_level_spot, so what is seen is what grips. No SDL.
 *
 * Positions are world pixels, y down. File format, one statement per line,
 * '#' starts a comment. Everything must be within 4480 of the origin, where
 * the map ends:
 *
 *   zone <surface> <left> <top> <width> <height> [square]
 *       A surface is one of pc_surfaces: asphalt, dirt, gravel, grass, sand,
 *       mud, water, ice, paving, meadow, fairway, green, bunker, wheat,
 *       crop, concrete, quay, planks, runway or lot. Later zones, areas and
 *       paths cover earlier ones. Outside them and every road the ground is
 *       paving, which grips as asphalt. Edges are ragged, except with square
 *       (and for paving and what is built): exact, with a stone border around
 *       a square terrain, as around a park.
 *   sea
 *       At most once. Outside every island is water, not paving: shallow for
 *       60 px, then deep, where vehicles sink.
 *   island <surface>
 *       A land mass; its curve, closed as a road's, is the waterline. Then
 *       points, one per line, 3 to 64: <x> <y> [<beach>], how deep the sand
 *       is there, 0 unless said; between two points it changes evenly. Then
 *       close.
 *   area <surface> [stone]
 *       A closed curve of another ground: 3 to 64 points and close. It does
 *       not show over the sea. stone gives it the border of a park.
 *   path <width> <surface>
 *       A strip along a curve, square at its ends: 2 to 64 points and end, or
 *       close. No street, and it does show over the sea: that is a pier.
 *   prop <kind> <x> <y> [<degrees>]
 *       By its foot: basil, fir or palm, which have no degrees; lamp or
 *       lamp_double, whose degrees are the way of the lane beside it; boat or
 *       ship, moored with its bow that way, of a kind that its place chooses;
 *       crane, whose degrees are its pier's; or parasol, not drawn yet. Whole
 *       degrees, 0 to 359. The three of the port need a sea.
 *       A level with any of these gets no trees or lamps by rules.
 *   route <boat> <count>
 *       So many boats, 1 to 8, of one of pc_boats that sails, going round a
 *       closed curve: 3 to 128 points, one per line, and close. Keep it as far
 *       from the land and the bridges as tools/map/sea_routes.py says.
 *   item <fuel|wrench|helm> <x> <y>
 *       Something for the player to drive over and take, by its middle
 *       (pc/item.h). On the land, clear of what is solid.
 *   parked <delivery_a|delivery_b|delivery_c|hatchback|familiar|
 *           wagon|suv|minivan|ambulance> <x> <y> <degrees>
 *       A vehicle left standing, which can be pushed. The angle is clockwise
 *       on screen from east.
 *   ramp <x> <y> <degrees> <length> <width> [sand]
 *       A slipway from the land down to what is at its lower end, the sand or
 *       the sea, from the middle of its upper end, running toward degrees.
 *   traffic <count>
 *       How many vehicles drive around, 0 to 48; without it, none. They need
 *       roads that cross and lead from one to another: a closed ring around
 *       the rest is the simple way.
 *   people <count> [name ...]
 *       How many walk about, up to PC_MAX_PEOPLE, and up to PC_MAX_CAST of
 *       DESIGN.md's kinds; without names, the default cast. Without the line,
 *       none. They walk beside the roads and over crossings; those in swimwear
 *       are on the beaches alone, and take the place of others near one.
 *   events on
 *       From time to time an ambulance or a fire engine cuts across the
 *       player's way, or police chase a car (pc/events.h). Needs traffic.
 *   building <left> <top> <width> <height> [floors <1-4>]
 *            [home|shop|office|warehouse|clock|market]
 *       A solid block, 1 floor unless said, with a flat roof, walls seen as
 *       the car passes and a shadow to the south east. Keep it clear
 *       of roads: it covers whatever is under it. In the demo, keep the
 *       boulder's way clear too: y 200, x -270 to 270.
 *   building <name> <x> <y> [angle <degrees>]
 *       By its middle and type, one of pc_building_looks, which gives its size.
 *       It faces south, or turned by whole degrees clockwise on screen, 0 to
 *       359: at 90, west. Its shadow is soft. Keep it clear as the other.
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
 *       Over the sea it is a bridge, with rails; it has to end on land, as
 *       there is none across its end.
 *   span <x> <y>
 *       The bridge that this point is on is a clear span: nothing holds it up
 *       from the water, and boats pass under it. The others stand on supports.
 *   split <x> <y>
 *       At the junction with its middle here, which has lights, who comes
 *       against a left turn has green a little before it, and who turns keeps
 *       it a little after: see PC_PHASE. Not two that share a controller.
 */
#ifndef PC_LEVEL_H
#define PC_LEVEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pc/boats.h"
#include "pc/building.h"
#include "pc/fleet.h"
#include "pc/item.h"
#include "pc/prop.h"
#include "pc/terrain.h"
#include "pc/types.h"

#define PC_MAX_LEVEL_BYTES 262144 /* of its text, with a final 0 */
#define PC_MAX_ZONES 64
#define PC_MAX_ROADS 128
#define PC_MAX_BUILDINGS 768
#define PC_MAX_ISLANDS 16
#define PC_MAX_COVERS 160 /* areas and paths */
#define PC_MAX_SHAPE_POINTS 64
#define PC_MAX_SHAPE_SAMPLES 12288 /* of all their curves; whole runs */
#define PC_SHAPE_SAMPLE_STEP 16.0f
#define PC_MAX_PARKED 16
#define PC_MAX_ROUTE_BOATS 8 /* of one route */
#define PC_MAX_RAMPS 48
#define PC_MAX_TRAFFIC 48
#define PC_MAX_PEOPLE 192 /* alive at once, around the camera */
#define PC_MAX_CAST 10    /* kinds of people one level loads */
#define PC_ROAD_RUN 32 /* segments that share a bounding box */
#define PC_SHADOW 12.0f /* pixels a building's shadow reaches */
#define PC_MAX_ROAD_POINTS 128
#define PC_MAX_ROAD_SAMPLES 2560 /* some 18000 px; whole runs */
#define PC_MAX_BRIDGES 8 /* of one road */
#define PC_MAX_SPLITS 16 /* junctions */
#define PC_MAX_SPANS 32  /* clear ones, in a level */
#define PC_RAIL_WIDTH 6.0f /* pixels, outside the road's edge */
#define PC_ROAD_SAMPLE_STEP 8.0f /* longest distance between two samples */

#define PC_MEDIAN_HALF 16.0f   /* a boulevard's median, from its centerline */
/*
 * The pavement beside a road that runs through grass or meadow, from the road's
 * edge: some 3 m. Under the reach at which roads are sought, so that a bake
 * culls them as before.
 */
#define PC_SIDEWALK 24.0f
#define PC_PARKING_DEPTH 22.0f /* a parking bay, from the road's edge */
#define PC_PARKING_LEFT 1
#define PC_PARKING_RIGHT 2
#define PC_MAX_LANES 8
#define PC_MIN_LANE 18.0f
#define PC_EDGE_MARGIN 7.0f /* from a road's edge to its outer lane */

/* The ground's pictures; pc/bake.h says how large. */
typedef enum PC_PICTURE {
    PC_PICTURE_DIRT,
    PC_PICTURE_GRAVEL,
    PC_PICTURE_GRASS,
    PC_PICTURE_SAND,
    PC_PICTURE_MUD,
    PC_PICTURE_WATER,
    PC_PICTURE_ICE,
    PC_PICTURE_MEADOW,
    PC_PICTURE_FAIRWAY,
    PC_PICTURE_GREEN,
    PC_PICTURE_BUNKER,
    PC_PICTURE_WHEAT,
    PC_PICTURE_CROP,
    PC_PICTURE_CONCRETE,
    PC_PICTURE_SHALLOWS,
    PC_PICTURE_SAND_WET,
    PC_NATURAL_PICTURES, /* those above are tiled without a repetition */
    PC_PICTURE_DETAIL = PC_NATURAL_PICTURES,
    PC_PICTURE_FOAM,
    PC_PICTURE_SEA,
    PC_PICTURE_WANG,
    PC_PICTURE_PAVING,
    PC_PICTURE_PAVING_PROMENADE, /* these three may be missing */
    PC_PICTURE_PAVING_BRICK,
    PC_PICTURE_PAVING_STONE,
    PC_PICTURE_QUAY,
    PC_PICTURE_PLANKS,
    PC_PICTURE_MARKS,
    PC_PICTURE_JOINT,
    PC_PICTURE_RAILING,
    PC_PICTURES
} PC_PICTURE;

/* What the ground is of: the words of a level. */
typedef enum PC_SURFACE {
    PC_SURFACE_ASPHALT,
    PC_SURFACE_DIRT,
    PC_SURFACE_GRAVEL,
    PC_SURFACE_GRASS,
    PC_SURFACE_SAND,
    PC_SURFACE_MUD,
    PC_SURFACE_WATER,
    PC_SURFACE_ICE,
    PC_SURFACE_PAVING,
    PC_SURFACE_MEADOW,
    PC_SURFACE_FAIRWAY,
    PC_SURFACE_GREEN,
    PC_SURFACE_BUNKER,
    PC_SURFACE_WHEAT,
    PC_SURFACE_CROP,
    PC_SURFACE_CONCRETE,
    PC_SURFACE_QUAY,
    PC_SURFACE_PLANKS,
    PC_SURFACE_RUNWAY,
    PC_SURFACE_LOT,
    PC_SURFACES
} PC_SURFACE;

typedef struct PC_SURFACE_KIND {
    const char *word;
    PC_TERRAIN_TYPE terrain; /* how it grips */
    PC_PICTURE picture;
    bool built;   /* its edges are exact */
    bool painted; /* the bake draws something over the picture */
} PC_SURFACE_KIND;

extern const PC_SURFACE_KIND pc_surfaces[PC_SURFACES];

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
    float left, top, width, height; /* the footprint, before it turns */
    int floors;                     /* 1 to PC_MAX_FLOORS */
    PC_BUILDING_KIND kind;
    float angle; /* degrees clockwise on screen, about its middle */
    const PC_BUILDING_LOOK *look; /* NULL for a block, which is not turned */
} PC_BUILDING;

typedef struct PC_PARKED {
    float x, y;  /* its centre */
    float angle; /* degrees clockwise on screen from east */
    PC_FLEET_KIND kind;
} PC_PARKED;

typedef struct PC_ZONE {
    PC_SURFACE surface;
    float left, top, width, height;
    bool square; /* exact edges */
    int order;   /* in the file, among zones, areas and paths */
} PC_ZONE;

/* An island, an area or a path, as written. */
typedef struct PC_SHAPE {
    PC_SURFACE surface;
    float width; /* a path's; 0 for the others */
    bool closed;
    bool stone;
    int order; /* as a zone's */
    int count;
    PC_VEC2 points[PC_MAX_SHAPE_POINTS];
    float beach[PC_MAX_SHAPE_POINTS]; /* an island's */
} PC_SHAPE;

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

/* A slipway, or a mound of sand, down from the land, as "ramp" says. */
typedef struct PC_RAMP_LINE {
    float x, y;          /* the middle of its upper end */
    float angle;         /* downhill, degrees clockwise on screen from east */
    float length, width;
    bool sand; /* a mound of sand, not of concrete */
} PC_RAMP_LINE;

/* A closed way over the water, and what sails along it. */
typedef struct PC_LEVEL_ROUTE {
    PC_BOAT_KIND boat;
    int boats, count;
    PC_VEC2 points[PC_MAX_SEA_ROUTE_POINTS];
} PC_LEVEL_ROUTE;

/* Big (about 350 KiB), as the next ones: keep them in static storage. */
typedef struct PC_LEVEL {
    int zone_count, road_count;
    PC_ZONE zones[PC_MAX_ZONES];
    int building_count;
    PC_BUILDING buildings[PC_MAX_BUILDINGS];
    int parked_count;
    PC_PARKED parked[PC_MAX_PARKED];
    int ramp_count;
    PC_RAMP_LINE ramps[PC_MAX_RAMPS];
    int traffic_count;
    int people_count, cast_count;
    uint8_t cast[PC_MAX_CAST]; /* PC_PERSON_KIND; empty without people */
    bool events;
    PC_ROAD roads[PC_MAX_ROADS];
    int span_count;
    PC_VEC2 spans[PC_MAX_SPANS]; /* a point on each bridge that is one */
    int split_count;
    PC_VEC2 splits[PC_MAX_SPLITS]; /* the middle of each junction */
    bool sea;
    int island_count, cover_count, prop_count;
    PC_SHAPE islands[PC_MAX_ISLANDS];
    PC_SHAPE covers[PC_MAX_COVERS]; /* areas and paths, in order */
    PC_PROP props[PC_MAX_PROPS];    /* of every kind, also those not drawn */
    int route_count;
    PC_LEVEL_ROUTE routes[PC_MAX_SEA_ROUTES];
    int item_count;
    PC_ITEM items[PC_MAX_ITEMS];
} PC_LEVEL;

/* A road's centerline as a polyline along a Catmull-Rom curve. */
typedef struct PC_ROAD_SAMPLE {
    float x, y;
    float distance; /* along the road from its first point */
} PC_ROAD_SAMPLE;

/* Where a road is over the sea, by the distance along it. */
typedef struct PC_BRIDGE {
    float from, to;    /* the deck, cut square */
    float rails[2][2]; /* from and to of the left one, going forward, and the
                          right one; they stop where there is land beside */
    bool clear;        /* a clear span: boats pass under it */
} PC_BRIDGE;

/* A road's end on another one, which goes on both ways; way is 0, 0 if not. */
typedef struct PC_TEE {
    PC_VEC2 at;  /* on the other's centerline */
    PC_VEC2 way; /* unit, square to it, to its side across from this road */
} PC_TEE;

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
    int bridge_count;
    PC_BRIDGE bridges[PC_MAX_BRIDGES];
    PC_TEE tees[2]; /* at its start and its end */
} PC_ROAD_PATH;

/* A PC_SHAPE as a polyline, its samples in the pool of the network. */
typedef struct PC_SHAPE_CURVE {
    PC_SURFACE surface;
    float half; /* half a path's width; 0 for the others */
    bool closed, stone, exact;
    int order;
    float reach; /* farther than this from it, how far is not told */
    int first, count; /* its samples; none if it covers all that is near */
    float box[4];     /* left, top, right, bottom of its samples */
} PC_SHAPE_CURVE;

/* The curves of a level: roads, and the shapes of the ground. About 4 MiB. */
typedef struct PC_ROAD_NETWORK {
    int count;
    PC_ROAD_PATH paths[PC_MAX_ROADS];
    bool bridges_full; /* a road has more than PC_MAX_BRIDGES: they lack */
    bool span_lost;    /* a point of the level's spans is on no bridge */
    /*
     * The spots are of the water and the sand under the bridges and piers, and
     * without their shadows. For the ground's picture; false once built.
     */
    bool bare;
    int island_count, cover_count, sample_count;
    PC_SHAPE_CURVE islands[PC_MAX_ISLANDS];
    PC_SHAPE_CURVE covers[PC_MAX_COVERS];
    PC_ROAD_SAMPLE samples[PC_MAX_SHAPE_SAMPLES];
    float beaches[PC_MAX_SHAPE_SAMPLES]; /* at each sample, of an island */
    float runs[PC_MAX_SHAPE_SAMPLES / PC_ROAD_RUN][4]; /* as a road's */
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
    const PC_BRIDGE *bridge; /* where that place is on one, or NULL */
    PC_VEC2 away; /* unit vector to the point from the centerline */
    float other;  /* edge of the second nearest road; large if none near */
    float other_end; /* along that one to its nearest open end */
    float ahead;     /* 1 if this road leads straight to it, -1 away from it */
} PC_ROAD_HIT;

/* A place on a path, from its start and its middle line. */
typedef struct PC_STRIP {
    const PC_SHAPE_CURVE *path; /* or NULL */
    float along, across;        /* across grows to the right, going along */
    float length;               /* large if it is closed */
    PC_VEC2 right;              /* unit vector */
} PC_STRIP;

typedef struct PC_SPOT {
    PC_TERRAIN_TYPE terrain; /* what the physics uses; asphalt if paved */
    PC_SURFACE surface;      /* what shows; in shallow water, what is under */
    bool paved;              /* paving slabs, not asphalt */
    bool median;             /* a boulevard's grass median */
    bool bridge;             /* on a bridge's deck, or on its rail */
    bool sidewalk;           /* paved, by a road through grass or meadow */
    float border; /* inside a square terrain, to its edge; else large */
    PC_VEC2 inward; /* the way border grows; 0, 0 where not known */
    PC_ROAD_HIT road;
    const PC_BUILDING *building; /* the block whose roof this is, or NULL */
    bool shadow; /* in a block's, or a pier's or a bridge's on the water */
    /* To the waterline, > 0 on land, where nothing is over it; else large. */
    float shore;
    float wet;   /* how far from the water the sand is wet */
    bool seawall;      /* there is no beach: a built edge over the water */
    float beach;       /* how deep the sand of that coast is, or 0 */
    float shore_along; /* pixels along that coast, for its stones */
    int district;      /* which island's coast is nearest, from 0 */
    PC_STRIP strip;
    float wall;  /* to a quay's edge over water, > 0 on it; else < -1000 */
    float wall_along;
} PC_SPOT;

#define PC_SHALLOWS 60.0f /* pixels from the shore to the deep sea */

/* On failure returns false and writes "line N: ..." to error. */
bool pc_parse_level(PC_LEVEL *level, const char *text, char *error,
                    size_t error_size);

/*
 * Also of the islands, areas and paths. False if a road is longer than
 * PC_MAX_ROAD_SAMPLES: the last of the network, which is cut there and lacks
 * the rest; or if the others are longer than PC_MAX_SHAPE_SAMPLES together,
 * and then it has all the roads and no other.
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
