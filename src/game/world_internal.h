#ifndef _PC_WORLD_INTERNAL_H
#define _PC_WORLD_INTERNAL_H

/* Shared by the files that make up the demo scene. */

#include <stdint.h>

#include "pc/body.h"
#include "pc/contact.h"
#include "pc/vehicle_body.h"
#include "pc/world.h"

#include "traffic_internal.h"

#define _PC_BOULDER_LANE 200.0f /* y it patrols along */

void _pc_add_parked_bodies(PC_WORLD *w, const PC_LEVEL *level);
/* A vehicle of that kind standing still in that slot; not its damage. */
void _pc_put_parked(PC_WORLD *w, int i, PC_FLEET_KIND kind,
                    const PC_VEC2 at, float angle);
/* Also the garages and filling stations. What did not fit, or NULL. */
const char *_pc_add_buildings(PC_WORLD *w, const PC_LEVEL *level);
/*
 * Trees and street lamps: the level's own, or by rules if it has none. Call it
 * once everything else is placed and indexed. Returns what is wrong, or NULL.
 */
const char *_pc_add_props(PC_WORLD *w, const PC_LEVEL *level,
                          const PC_ROAD_NETWORK *network);

/*
 * The rails of the bridges, in pieces. Returns what did not fit, or NULL.
 */
const char *_pc_add_rails(PC_WORLD *w, const PC_ROAD_NETWORK *network);

/* The unit vector along a piece; returns its length. */
float _pc_get_rail_way(const PC_RAIL *rail, PC_VEC2 way);
/* The point as pixels along it, from its start, and out of the road. */
void _pc_get_rail_place(const PC_RAIL *rail, const PC_VEC2 point,
                        PC_VEC2 place);

/* --- Static obstacles: the buildings, trees, rails, posts and pumps --- */

/* A rail is thicker than it looks, over the water: nothing gets through. */
#define _PC_RAIL_BACK 16.0f

#define _PC_TREE_RADIUS 7.0f /* pixels, of its pot */
#define _PC_POST_RADIUS 3.0f /* of a lamp's or a traffic light's */
#define _PC_MAX_OBSTACLES 128 /* near everything that moves, in one step */

/*
 * Those with a side within reach pixels of the point, by type and index: the
 * first max, and how many. The only place that searches for them; it looks at
 * the cells near the point alone.
 */
int _pc_find_obstacles(const PC_WORLD *w, const PC_VEC2 point, float reach,
                       PC_HIT_REF *out, int max);
/* The static body of one of them. */
void _pc_get_obstacle(const PC_WORLD *w, PC_HIT_REF ref, PC_BODY *out);

/*
 * The bodies one step solves together: PC_WORLD.bodies from 0, the parked
 * vehicles from parked, the traffic from traffic, the obstacles near
 * something that may touch them from obstacles, and the player's car last, at
 * player.
 */
typedef struct _PC_SCRATCH {
    PC_BODY bodies[PC_WORLD_BODY_COUNT + PC_MAX_PARKED + PC_MAX_TRAFFIC +
                   _PC_MAX_OBSTACLES + 1];
    int parked, traffic, obstacles, player;
    PC_HIT_REF obstacle_refs[_PC_MAX_OBSTACLES];
    bool full; /* more obstacles were near than fit */
} _PC_SCRATCH;

/*
 * Copies to s what the player or a body before s->obstacles may be touching, and sets s->player just after them.
 */
void _pc_add_near_obstacles(const PC_WORLD *w, const PC_BODY *player,
                            _PC_SCRATCH *s);

/* spans.c. True if what is at that place is up on the land, and he is not. */
bool _pc_is_above_player(const PC_WORLD *w, const PC_PLAYER *p,
                         const PC_VEC2 at);
/* Takes out the contacts of his with what passes over him; how many are left. */
int _pc_drop_contacts_above(const PC_WORLD *w, const _PC_SCRATCH *s,
                            PC_CONTACT *contacts, int count);

/* Fills w->hits and damages the vehicles. Call it before the solved bodies are copied back. */
void _pc_record_hits(PC_WORLD *w, const _PC_SCRATCH *s,
                     const PC_CONTACT *contacts, float (*impulses)[2],
                     int count, float dt);

/* --- A player's own part of a step: world_player.c --- */

/* What the end of his part needs from its start. */
typedef struct _PC_TURN {
    PC_CONTROLS controls; /* what the car is driven with */
    PC_DAMAGE kept;       /* the van's, while it is on a boat */
    PC_VEHICLE before;
    PC_VEC2 from; /* where the car was before all of it */
} _PC_TURN;

/* What he asks for, and his car driven; before everything else moves. */
void _pc_start_player(PC_WORLD *w, PC_PLAYER *p, const PC_INPUT *input,
                      const PC_TERRAIN_MAP *map, _PC_TURN *turn, float dt);
/* The sea, the services, the walk, the delivery, his sensor and his view. */
void _pc_finish_player(PC_WORLD *w, PC_PLAYER *p, const PC_INPUT *input,
                       const _PC_TURN *turn, float dt);

/* Steps the loose bodies, then collides them and the car. */
void _pc_step_bodies(PC_WORLD *w, const PC_TERRAIN_MAP *map, float dt);

/* --- Traffic --- */

#define _PC_NO_HIT 1e6f
#define _PC_SIGHT 340.0f  /* pixels: to stop from the fastest road's speed */
#define _PC_BRAKING 27.0f /* pixels/s^2, 3 m/s^2: comfortable */

/*
 * Builds the tracks and places the level's vehicles; none if it cannot.
 * Returns what did not fit, or NULL.
 */
const char *_pc_add_traffic(PC_WORLD *w, const PC_LEVEL *level,
                     const PC_ROAD_NETWORK *network);
void _pc_get_traffic_handling(PC_HANDLING *h, PC_FLEET_KIND kind);

/* van_table.c. The player's, when he drives that kind. */
void _pc_get_player_handling(PC_HANDLING *h, PC_FLEET_KIND kind);
/* True for the delivery vehicles, the only ones that the player takes. */
bool _pc_is_van(PC_FLEET_KIND kind);
/* walker_swap.c. The player's van and the parked one in slot i change places. */
void _pc_swap_van(PC_WORLD *w, PC_PLAYER *p, int i);
/* Each vehicle looks around 15 times a second. */
#define _PC_THINK_STEPS 8
/*
 * Moves a vehicle that is stuck, has stood for long, or is far behind the
 * camera, to a free lane around it, and repairs it, if the player can see
 * neither place, or if it has sunk where the player sees it. Few are tried in a
 * step; if there is no lane around, nothing moves.
 */
void _pc_relocate_traffic(PC_WORLD *w);
#define _PC_LANE_START 40.0f /* pixels a vehicle is put from a lane's ends */
#define _PC_LANE_END 60.0f
/* Puts a vehicle on a lane as another kind, repaired and moving. */
void _pc_place_traffic(PC_WORLD *w, int index, PC_FLEET_KIND kind, int paint,
                       int lane, float along);
/* The same where it is, going on as it goes. */
void _pc_change_vehicle(PC_WORLD *w, int index, PC_FLEET_KIND kind, int paint);
/* True if a vehicle has the right to a turn into the lane. */
bool _pc_is_lane_awaited(const PC_TRAFFIC *t, int lane);
#define _PC_PLAYER -2 /* as an index of the traffic, the player's car */
/*
 * True if a vehicle may be put there: the traffic but for index is farther
 * than room pixels, and nothing else is near. With -1 it is the longest.
 */
bool _pc_is_place_open(const PC_WORLD *w, int index, const PC_VEC2 place,
                       const PC_VEC2 way, float room);
/* As new, standing there and facing along way. */
void _pc_stand_vehicle(PC_VEHICLE *v, PC_FLEET_KIND kind, const PC_VEC2 at,
                       const PC_VEC2 way);
/* world_fall.c. before: the car as it was at the start of the step. */
bool _pc_is_airborne(const PC_WORLD *w, const PC_PLAYER *p);
void _pc_step_fall(PC_WORLD *w, PC_PLAYER *p, const PC_HANDLING *handling,
                   float dt, const PC_VEHICLE *before);
/* world_water.c. The traffic's steps in the sea; */
void _pc_count_sea_steps(PC_WORLD *w, const PC_TERRAIN_MAP *map);
/* and his, which takes his car out of it. */
void _pc_step_water(PC_WORLD *w, PC_PLAYER *p);
/* world_services.c. With an empty tank the engine only drives at a crawl. */
void _pc_limit_empty(const PC_PLAYER *p, PC_CONTROLS *controls);
/* The nearest place of a lane with nothing on it, or where the game starts. */
void _pc_find_road(const PC_WORLD *w, const PC_PLAYER *p, PC_VEC2 at,
                   PC_VEC2 way);
/* Stands the player's car there, and the view with it: a cut. */
void _pc_put_player(PC_WORLD *w, PC_PLAYER *p, const PC_VEC2 at,
                    const PC_VEC2 way);
/* To the nearest garage with room, or else to a road, repaired. */
void _pc_tow_player(PC_WORLD *w, PC_PLAYER *p);
/* Takes so much off the damage of each zone and of the engine. */
void _pc_repair_player(PC_PLAYER *p, float amount);
/*
 * Fills the tank of the player who stands before a filling station, repairs
 * him before a garage, and tows him there if he has no health left.
 */
void _pc_step_services(PC_WORLD *w, PC_PLAYER *p, float dt);
/* True if at is within reach of the player's vehicle's sides. */
bool _pc_is_near_player(const PC_PLAYER *p, const PC_VEC2 at, float reach);
/* True if some of the player's vehicle stands on the ground of a PC_SERVICE. */
bool _pc_is_on_area(const PC_PLAYER *p, const PC_SERVICE *s);
/* stop_door.c: where one on foot stands, on the pavement before the door. */
void _pc_set_door(PC_STOP *stop, const PC_LEVEL *level,
                  const PC_ROAD_NETWORK *network);
/* Its area reaches the far lanes of a boulevard. */
void _pc_reach_across(PC_STOP *out, const PC_TRAFFIC_MAP *map,
                      const PC_ROAD_NETWORK *network);
/* Once all stands: moves each door that something takes. */
void _pc_clear_doors(PC_WORLD *w);
/* After the traffic's map: NULL, or what did not fit. */
const char *_pc_add_stops(PC_WORLD *w, const PC_LEVEL *level,
                          const PC_ROAD_NETWORK *network);
void _pc_step_delivery(PC_WORLD *w, PC_PLAYER *p, bool horn);
/* delivery_toss.c */
void _pc_step_tosses(PC_DELIVERY *d);
void _pc_toss_pizza(PC_WORLD *w, PC_PLAYER *p, bool horn);
/* delivery_cook.c. A van's worth into the oven, and a step of it there. */
void _pc_start_batch(PC_PLAYER *p);
void _pc_cook(PC_DELIVERY *d);
/* delivery_hand.c. The pizzas taken at a door, handed over and lost. */
void _pc_take_pizzas(PC_WORLD *w, PC_PLAYER *p);
void _pc_hand_over(PC_WORLD *w, PC_PLAYER *p);
void _pc_lose_pizza(PC_PLAYER *p);
/* delivery_loss.c. By the step's crashes; and all, to the sea or the tow. */
void _pc_lose_in_crashes(PC_WORLD *w, PC_PLAYER *p);
void _pc_lose_all(PC_PLAYER *p);
/* Back to a pizzeria once no order is open. */
void _pc_close_round(PC_DELIVERY *d);
/* delivery_round.c. The drawn orders into a round, each with its time. */
void _pc_set_round(PC_WORLD *w, PC_PLAYER *p);
/* delivery_pay.c. A step of every open order's clock. */
void _pc_run_clocks(PC_DELIVERY *d);
void _pc_pay_order(PC_DELIVERY *d, int order, int price);
/*
 * beach_find.c. After the people, who have the places. What did not fit, or
 * NULL.
 */
const char *_pc_add_beach_stops(PC_WORLD *w);
/* world_input.c. The first thing in a step: what is not held, but the seat. */
void _pc_use_input(PC_WORLD *w, PC_PLAYER *p, const PC_INPUT *input);
/* walker_seat.c. Out, in, or on or off a boat if asked; once in each step. */
void _pc_use_seat(PC_WORLD *w, PC_PLAYER *p, bool asked);
/* A place in the open, if a lane reaches it; false if there is no room left. */
bool _pc_add_open_stop(PC_WORLD *w, const PC_VEC2 spot, bool park);
/* park_find.c. After the beaches'. What did not fit, or NULL. */
const char *_pc_add_park_stops(PC_WORLD *w, const PC_LEVEL *level,
                               const PC_ROAD_NETWORK *network);
/* True if the request was a boat's: boarded, or aboard and left or not. */
bool _pc_use_boat(PC_WORLD *w, PC_PLAYER *p);
/* An order for each pizza aboard, from the pizzeria PC_DELIVERY.base. */
void _pc_draw_orders(PC_WORLD *w, PC_PLAYER *p);
void _pc_add_items(PC_WORLD *w, const PC_LEVEL *level);
/* Gives the player those that he is over, and counts the others back. */
void _pc_step_items(PC_WORLD *w, PC_PLAYER *p);
/* Thinks for each vehicle and moves it, before the bodies' step. */
void _pc_drive_traffic(PC_WORLD *w, const PC_TERRAIN_MAP *ground, float dt);

/*
 * Asks for, takes or gives back the right to pass the junction ahead, and
 * returns how fast the vehicle may go for its stop line.
 */
float _pc_yield(PC_WORLD *w, int index);
/* Follows what hits, pushes and damage do to it, from where it is now. */
void _pc_update_state(PC_WORLD *w, int index, float offset, float turned);
/* Steers one that is rejoining, and sets its target speed. */
void _pc_rejoin(PC_WORLD *w, int index, float offset, PC_CONTROLS *controls);
/*
 * The same to a point, no faster than most: round what stands, looking reach
 * pixels ahead, and back if it is blocked.
 */
void _pc_drive_toward(PC_WORLD *w, int index, const PC_VEC2 to, float reach,
                      float most, PC_CONTROLS *controls);
/* Puts it on the nearest track, wherever it stands. False if none will do. */
bool _pc_find_track(const PC_TRAFFIC_MAP *map, PC_TRAFFIC_CAR *car);
/* Gives back the turns that its tail has left, or all of them. */
void _pc_release_passed(const PC_TRAFFIC_MAP *map, PC_TRAFFIC_CAR *car);
void _pc_release_all(PC_TRAFFIC_CAR *car);

/* What its light shows, or green without one. */
PC_LAMP _pc_get_lane_lamp(const PC_TRAFFIC *t, int lane);

/* The shortest lane where one waits clear of both junctions, as PC_LEAST_LANE. */
float _pc_get_least_lane(PC_FLEET_KIND kind);

/* What a vehicle asks for at its next stop line. */
typedef struct _PC_REQUEST {
    int lane;   /* that ends there; -1 if it is already on the turn */
    int turn, exit;
    float left; /* pixels from its nose to where the turn starts */
    float reach; /* and from its middle to where it ends */
} _PC_REQUEST;

/* False if it already holds every turn of its route. */
bool _pc_get_request(const PC_TRAFFIC_MAP *map, const PC_TRAFFIC_CAR *car,
                     _PC_REQUEST *out);
/* True if something that will not leave by itself is before or on the turn. */
bool _pc_is_way_obstructed(const PC_WORLD *w, int index, const _PC_REQUEST *r);
/* True if there is room for it, but for those that are passing now. */
bool _pc_is_way_open(const PC_WORLD *w, int index, const _PC_REQUEST *r);

/* The fastest from which it brakes to ahead, pixels/s, in distance pixels. */
float _pc_get_braking_speed(float ahead, float distance);
/* The same with another braking, pixels/s^2. */
float _pc_get_firm_speed(float braking, float ahead, float distance);
#define _PC_DUTY_BRAKING 60.0f /* of those on duty: near what the tires hold */
/* The braking that a vehicle counts on. */
float _pc_get_braking(const PC_TRAFFIC_CAR *car);
/*
 * How far along the path, from its pixel from on, the shape first comes within
 * half_width of it, and the piece where; or _PC_NO_HIT, and hit as it was.
 */
float _pc_sweep_path(const _PC_PIECE *pieces, int count, float from,
                     float half_width, const PC_POLYGON *shape,
                     const _PC_PIECE **hit);
/* The speed that everything in the way ahead leaves to a vehicle. */
float _pc_look_ahead(const PC_WORLD *w, int index, const _PC_PIECE *pieces,
                     int count);

/* How a driver looks at what is ahead. */
typedef struct _PC_MANNER {
    float braking;     /* pixels/s^2 */
    float side;        /* pixels left on each side */
    float kept;        /* pixels to what is ahead, when stopped, */
    float kept_player; /* to the player, */
    float kept_duty;   /* and to who is on duty */
    float kept_time;   /* s of travel more, when moving */
    bool blind;        /* to who is on duty */
    bool beside;       /* also what is beside its front half */
} _PC_MANNER;

float _pc_look_with(const PC_WORLD *w, int index, const _PC_PIECE *pieces,
                    int count, const _PC_MANNER *how);
/* How fast it may go straight along the piece, for walls and trees too. */
float _pc_look_along(const PC_WORLD *w, int index, const _PC_PIECE *piece);
/*
 * traffic_pass.c: the same as _pc_look_ahead, but going round the van that the
 * player left on its lane: it sets the vehicle's aim.
 */
float _pc_look_past(PC_WORLD *w, int index, const _PC_PIECE *pieces, int count);
#define _PC_PASS_ROOM 3.0f /* px between the van and who passes it */
/*
 * pass_side.c: the px right of its track on which it goes round the van, away
 * pixels ahead on the piece there; or 0 if there is none, or not yet.
 */
float _pc_choose_pass_side(const PC_WORLD *w, int index, float away,
                           const _PC_PIECE *there);
/* True if it stands too near behind that van, or its queue, to go round. */
bool _pc_is_boxed_in(const PC_WORLD *w, int index);
/* True if it is near the van that the player left standing. */
bool _pc_is_by_left_van(const PC_WORLD *w, int index);

/* Fills the PC_MAP_SIDE by PC_MAP_SIDE terrain grid of the demo. */
void _pc_init_tiles(uint8_t *tiles);

#endif
