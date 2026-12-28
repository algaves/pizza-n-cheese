/* Demo scene, grown from pycarphysics (examples/demo_0.py). No SDL. */
#ifndef PC_WORLD_H
#define PC_WORLD_H

#include <stdint.h>

#include "pc/delivery.h"
#include "pc/heights.h"
#include "pc/boats.h"
#include "pc/input_step.h"
#include "pc/item.h"
#include "pc/body.h"
#include "pc/camera.h"
#include "pc/cells.h"
#include "pc/contact.h"
#include "pc/controls.h"
#include "pc/damage.h"
#include "pc/events.h"
#include "pc/handling.h"
#include "pc/level.h"
#include "pc/people.h"
#include "pc/prop.h"
#include "pc/service.h"
#include "pc/terrain.h"
#include "pc/traffic.h"
#include "pc/vehicle.h"
#include "pc/walker.h"

#define PC_MAP_SIDE 896       /* tiles per row and per column */
#define PC_TILE_SIZE 10.0f    /* pixels */
#define PC_SINK_STEPS 360     /* 3 s */
/* Steps in the sea after which the player's controls are ignored. */
#define PC_SEA_CONTROL_STEPS 60

/* Indices into PC_WORLD.bodies. The car is not one of them. */
typedef enum PC_WORLD_BODY {
    PC_WORLD_CONE, /* first of PC_WORLD_CONES */
    PC_WORLD_CRATE = PC_WORLD_CONE + 4,
    PC_WORLD_HEAVY_CRATE,
    PC_WORLD_BOULDER, /* patrols back and forth */
    PC_WORLD_BODY_COUNT
} PC_WORLD_BODY;

#define PC_WORLD_CONES (PC_WORLD_CRATE - PC_WORLD_CONE)

#define PC_MAX_RAILS 768

/*
 * A piece of a bridge's rail: its face to the road, the water on its right. It
 * goes on past both ends, over the next pieces, by lap pixels, and has drawn
 * back from the road by cut there.
 */
typedef struct PC_RAIL {
    PC_VEC2 from, to;
    float lap, cut[2];
} PC_RAIL;

/*
 * Plain data: a copy is a complete, independent world. About 3 MiB: keep it in
 * static storage, also what a function returns.
 */
typedef struct PC_WORLD {
    PC_VEHICLE car;
    PC_HANDLING handling;
    PC_BODY bodies[PC_WORLD_BODY_COUNT];
    /* Static; only those near something that moves reach the solver. */
    int building_count;
    PC_BODY buildings[PC_MAX_BUILDINGS];
    /* The garages and filling stations among them; the pumps are solid. */
    int service_count;
    PC_SERVICE services[PC_MAX_SERVICES];
    int item_count;
    PC_ITEM items[PC_MAX_ITEMS];
    PC_PROPS props; /* the trees and the lamps' posts are solid */
    int rail_count;
    PC_RAIL rails[PC_MAX_RAILS]; /* solid */
    /* Where those and the traffic lights are: see pc_index_world. */
    PC_CELLS building_cells, prop_cells, rail_cells, light_cells;
    int parked_count;
    PC_BODY parked[PC_MAX_PARKED];
    PC_TRAFFIC traffic;
    PC_PEOPLE people;
    PC_EVENTS events;
    PC_BOATS boats;
    PC_WALKER walker;
    /* He took another van in the last step: it and a parked one changed places. */
    bool swapped;
    float patrol;      /* the boulder's direction along x, 1 or -1 */
    PC_POLYGON sensor; /* follows the car and detects what is ahead */
    bool sensor_hit;
    PC_CAMERA view;
    float throttle; /* the player's, in the last step */
    float fuel; /* 0 empty, and then the car only crawls, to 1 full */
    PC_DAMAGE car_damage;
    /* Prototype: see pc/heights.h. The player's car alone falls. */
    PC_HEIGHTS heights;
    float car_z, car_vz;
    PC_DAMAGE parked_damage[PC_MAX_PARKED];
    /* Of the delivery vehicles among them: their tanks, and what waits in them. */
    float parked_fuel[PC_MAX_PARKED];
    int parked_pizzas[PC_MAX_PARKED];
    PC_DAMAGE traffic_damage[PC_MAX_TRAFFIC];
    /*
     * The last step's contacts of at least PC_LEAST_HIT. Read them right after
     * pc_step_world: a frame may run several steps, or none.
     */
    int hit_count;
    PC_HIT hits[PC_MAX_CONTACTS];
    /* What the player's car touches, however lightly. */
    bool touching; /* in the last step */
    PC_HIT touch;  /* the contact along which it moves fastest; as measured */
    int crowded; /* steps with more contacts, or things near, than fit */
    PC_TERRAIN_TYPE outside; /* past the tiles */
    /*
     * The player's car sinks after PC_SINK_STEPS with its middle in the sea,
     * and is put back on a road. The view jumps with it. sunk also tells of
     * the same jump when it is towed to a garage.
     */
    int sea_steps; /* in it, without a break */
    bool sunk;     /* in the last step */
    /*
     * The water power-up: the player's van floats and does not sink. An item
     * gives it for sail_steps, which count down; with none it does not end.
     */
    bool sails;
    int sail_steps;
    PC_STOPS stops; /* what pc_apply_level finds */
    PC_DELIVERY delivery;
    uint8_t tiles[PC_MAP_SIDE * PC_MAP_SIDE]; /* PC_TERRAIN_TYPE */
} PC_WORLD;

void pc_init_world(PC_WORLD *w);

/*
 * Replaces the terrain with the level's: each tile gets what
 * pc_get_level_spot gives at its center, and adds its buildings, its
 * bridges' rails, its parked vehicles, its traffic, its
 * boats, the props that pc/prop.h places and its people's pavements. Returns
 * NULL, or what of the level did not fit: then the world lacks some of it.
 */
const char *pc_apply_level(PC_WORLD *w, const PC_LEVEL *level,
                    const PC_ROAD_NETWORK *network);

/*
 * Finds again where the buildings, the props, the rails and the traffic lights are. Call
 * it after changing any of them by hand, and before the next step or frame.
 */
void pc_index_world(PC_WORLD *w);

/*
 * Advances one fixed step of PC_STEP_MS. The world and *input are all that it
 * depends on: once it runs, nothing else changes a world.
 */
void pc_step_world(PC_WORLD *w, const PC_INPUT *input);

/* The state of a vehicle of the world, whichever array it is in. */
typedef struct PC_WORLD_VEHICLE {
    const PC_POLYGON *shape; /* these two point into the world */
    const PC_DAMAGE *damage;
    PC_VEC2 velocity; /* pixels/s */
    float throttle;   /* 0 for a parked one */
    PC_FLEET_KIND kind;
} PC_WORLD_VEHICLE;

/* False, and *out unchanged, if ref is not a vehicle. */
bool pc_get_world_vehicle(const PC_WORLD *w, PC_HIT_REF ref,
                          PC_WORLD_VEHICLE *out);

/*
 * True while the player drives a boat: then PC_WORLD.car is the boat, at the
 * sea's height, and PC_WORLD.handling its. car_damage stays the van's, which
 * goes with him. PC_INPUT.seat gets on or off.
 */
static inline bool pc_is_aboard(const PC_WORLD *w)
{
    return w->boats.aboard > 0;
}

/* True while the player walks; PC_WORLD.car is then the van that waits. */
static inline bool pc_is_on_foot(const PC_WORLD *w)
{
    return w->walker.seat != PC_SEAT_DRIVING;
}

/* True if water carries what the player drives. */
static inline bool pc_is_afloat(const PC_WORLD *w)
{
    return w->sails || pc_is_aboard(w);
}

/*
 * What is at a place, up on what lies there or, below, on the water and the
 * sand under a clear span. Everywhere else the two are the same.
 */
float pc_get_world_height(const PC_WORLD *w, float x, float y, bool below);
PC_TERRAIN_TYPE pc_get_world_terrain(const PC_WORLD *w, float x, float y,
                                     bool below);
/* True if he is down on the sea or the sand: it is then below that counts. */
bool pc_is_player_low(const PC_WORLD *w);
/* The same, and some of him is under a clear span, or just beside it. */
bool pc_is_player_under_span(const PC_WORLD *w);

/* The player's, in km/h. */
float pc_get_player_speed(const PC_WORLD *w);
/*
 * 0 to 1, from the damage: 0 with a dead engine and one zone gone, or as much
 * spread otherwise; the engine counts as two zones. At 0 the car is towed.
 */
float pc_get_player_health(const PC_WORLD *w);

/* Where the player is, whatever he drives, or walking. */
void pc_get_player_place(const PC_WORLD *w, PC_VEC2 out);
/* Which orders come is drawn from it; set it before the first step. */
void pc_seed_delivery(PC_WORLD *w, uint32_t seed);
/*
 * Where the round sends the player: the nearest pizzeria, or the open order
 * with the least time left. False if nowhere.
 */
bool pc_get_delivery_target(const PC_WORLD *w, PC_VEC2 out);

/* Leaves every vehicle undamaged. */
void pc_repair_world(PC_WORLD *w);

/* The terrain of the world. It points into w, so do not keep it past w. */
PC_TERRAIN_MAP pc_get_world_map(const PC_WORLD *w);

#endif
