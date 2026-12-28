#ifndef _PC_PEOPLE_INTERNAL_H
#define _PC_PEOPLE_INTERNAL_H

/* Shared by the files of the pedestrians, their traffic and the events. */

#include "pc/world.h"

#include "world_internal.h"

/* --- The walk map --- */

/*
 * The level's people: the walk map and the cast; nothing without a people
 * line. Call it once everything is placed and indexed. Returns what did not
 * fit, or NULL.
 */
const char *_pc_add_people(PC_WORLD *w, const PC_LEVEL *level,
                           const PC_ROAD_NETWORK *network);

/* What a walk map is built from. */
typedef struct _PC_WALKER {
    PC_WALK_MAP *map;
    const PC_LEVEL *level;
    const PC_ROAD_NETWORK *network;
    const PC_WORLD *world;
    const PC_TRAFFIC_MAP *traffic; /* or NULL */
} _PC_WALKER;

/* Sets map->full and returns false. */
bool _pc_fill_walk_map(_PC_WALKER *b, const char *what);
/* True if the point is pavement, or a yard. */
bool _pc_is_walk_ground(const _PC_WALKER *b, float x, float y);

/*
 * How many people a place of a walk draws, in percent: all on a city's
 * pavement, few on a sidewalk out of it, fewer where there is none.
 */
uint8_t _pc_weigh_walk(const _PC_WALKER *b, float x, float y);
/* The same, and a person fits there beside what stands. */
bool _pc_is_walk_clear(const _PC_WALKER *b, float x, float y);

#define _PC_WALK_OUTS 6
/* px from a road's edge to a pavement's middle, by preference. */
extern const float _pc_walk_outs[_PC_WALK_OUTS];

/* A new corner's index, or PC_NO_CORNER if full. */
int _pc_add_corner(_PC_WALKER *b, const PC_VEC2 at);
/*
 * Adds a walk through count points, at least 2, and links it to its corners.
 * Returns its index, or -1 if full.
 */
int _pc_add_walk(_PC_WALKER *b, PC_VEC2 *points, int count, int from,
                 int to);
/*
 * The pavement beside a road from at `from` to at `to`, side 1 to its right
 * going forward and -1 to its left, between two corners (or PC_NO_CORNER).
 * Cut where there is no room. False if something is full.
 */
bool _pc_trace_walk(_PC_WALKER *b, const PC_ROAD_PATH *path, int side,
                    float from, float to, int first, int last);

/* A junction of two roads, as the pavements see it. */
typedef struct _PC_QUARTERS {
    int road[2];
    float at[2];          /* of the crossing, along each */
    PC_VEC2 center, u[2]; /* and the roads' directions there */
    float half[2], sine;  /* the angle between them */
    /* By the arm of road 0, then of road 1: 0 back, 1 forward. */
    uint16_t corner[2][2];
    float along[2][2][2]; /* of each corner, from the junction, on each road */
} _PC_QUARTERS;

/* The junction's corners, and the walks across the arms that have no road. */
bool _pc_add_corners(_PC_WALKER *b, _PC_QUARTERS *q);
/* True if road k goes on past the junction in direction d, -1 or 1. */
bool _pc_has_arm(const _PC_WALKER *b, const _PC_QUARTERS *q, int k, int d);
/* The pavements of one road, between its junctions. */
bool _pc_add_road_walks(_PC_WALKER *b, const _PC_QUARTERS *all, int count,
                        int road);

/* One arm of a junction, and what its crossings share. */
typedef struct _PC_ARM {
    const PC_ROAD_PATH *path;
    int road, junction;
    float at;       /* of the zebra's middle, along the road */
    PC_VEC2 center; /* of the junction */
    PC_VEC2 u, right; /* out along the arm, and to the road's right */
} _PC_ARM;

/* The junction's turns that drive over the line from from to to. */
uint64_t _pc_find_crossing_turns(const PC_TRAFFIC_MAP *map, int junction,
                                 const PC_VEC2 from, const PC_VEC2 to);
/*
 * Counts in c the arm's lanes that end at the junction, [0], or start at it,
 * [1], between the offsets low and high from the road's middle.
 */
void _pc_find_crossing_lanes(const PC_TRAFFIC_MAP *map, const _PC_ARM *a,
                             float low, float high, PC_CROSSING *c);
/*
 * A post may stand between a corner and the curb: then a point to go by, out
 * from the curb. offset is the curb's, from the road's middle. False if the
 * straight line will do, or nothing does.
 */
bool _pc_find_crossing_elbow(const _PC_WALKER *b, const _PC_ARM *a,
                             float offset, const PC_VEC2 corner,
                             const PC_VEC2 curb, PC_VEC2 by);
/* The junction's crossings: where a zebra is painted or a light stands. */
bool _pc_add_crossings(_PC_WALKER *b, const _PC_QUARTERS *q, int junction);

/* PC_WALK_MAP.room, once all the walks are there. */
void _pc_measure_walks(_PC_WALKER *b);
/* The nearest to aside, pixels right of a walk there, that is still on it. */
float _pc_fit_aside(const PC_WALK_MAP *map, int walk, float along, float aside);

/* --- People (P2) --- */

/* What can touch a person, as the step leaves it. The player's car is first. */
typedef struct _PC_MOVER {
    PC_HIT_REF ref;
    const PC_POLYGON *shape; /* in the world */
    PC_VEC2 velocity;        /* pixels/s */
    float speed, spin;       /* pixels/s; radians/s, as a body's */
    float reach;             /* of the farthest corner from its center */
    bool steady;             /* traffic that follows its lane */
    bool siren;              /* on duty: it is heard from twice as far */
    bool low;                /* on the sea or the sand under the walls */
} _PC_MOVER;

#define _PC_MAX_MOVERS \
    (1 + PC_MAX_TRAFFIC + PC_MAX_PARKED + PC_WORLD_BODY_COUNT + PC_MAX_BOATS)
typedef struct _PC_MOVERS {
    int count;
    _PC_MOVER all[_PC_MAX_MOVERS];
} _PC_MOVERS;

void _pc_find_movers(const PC_WORLD *w, _PC_MOVERS *out);
/*
 * Adds the boats around the camera, for the bathers alone: the others walk on
 * the piers over them.
 */
void _pc_add_boat_movers(const PC_WORLD *w, _PC_MOVERS *out);
/* Of the circle that nothing may be in: larger for who lies or swims. */
float _pc_get_person_radius(const PC_PERSON *p);

typedef enum _PC_ALARM { _PC_CALM, _PC_BEWARE, _PC_RUN } _PC_ALARM;

typedef struct _PC_THREAT {
    PC_HIT_REF ref;
    float seconds; /* until it is there */
    float heading; /* of its path, degrees */
    float side;    /* pixels that the person is right of the path's middle */
    float room;    /* and how many it takes to be clear of it */
    int beside;    /* 1 or -1: right or left of it as it goes now, if it keeps
                      to its lane; else 0 */
} _PC_THREAT;

/* How bad the worst of what comes at p is; out is set unless it is calm. */
_PC_ALARM _pc_find_threat(const _PC_MOVERS *movers, const PC_PERSON *p,
                          _PC_THREAT *out);

/*
 * One step of all of them: the last thing in pc_step_world. A crossing's
 * people are those in PC_PERSON_CROSSING, with walk as its walk; who wants it
 * is in PC_PERSON_WAITING, with next as its walk.
 */
void _pc_step_people(PC_WORLD *w, float dt);
/* The only way to change a state: it enters and leaves the crossings. */
void _pc_set_person_state(PC_WORLD *w, PC_PERSON *p, PC_PERSON_STATE state);
/* Shows another move from its start, unless it is that already. */
void _pc_set_person_move(PC_PERSON *p, PC_PERSON_MOVE move);
/* Turns p toward an angle, by at most so many degrees. */
void _pc_turn_person(PC_PERSON *p, float angle, float most);
/* Moves p along its heading, or along way if it is not NULL. */
void _pc_advance_person(PC_PERSON *p, const float *way, float distance);

/* Walking, standing, waiting, crossing and being wary. */
void _pc_walk_person(PC_WORLD *w, const _PC_MOVERS *movers, int index,
                     float dt);
/* Where p walks on its pavement if nobody is in its way. */
float _pc_get_lane_aside(const PC_PERSON *p);
/* True if p stays on its pavement or crossing there, or comes nearer to it. */
bool _pc_is_on_walk(const PC_WALK_MAP *map, const PC_PERSON *p,
                    const PC_VEC2 to);

/* Steps on its walk without getting on: then it minds nobody for a while. */
#define _PC_BLOCKED 90
#define _PC_ASIDES 6
/* Those that it could take, the best first: away from the others. */
int _pc_choose_asides(const PC_WORLD *w, int index, float *asides);
/* PC_PERSON.pace. */
uint8_t _pc_get_pace(const PC_WORLD *w, int index);
/*
 * Where p, who waits at the end of its walk or stands on it, does so: at the
 * nearest place where nobody does, in rows from where it is; or from its corner
 * along another pavement, which is then its walk. The least bad if all are taken.
 */
void _pc_choose_stand(const PC_WORLD *w, const _PC_MOVERS *movers, int index,
                      PC_PERSON *p);
/* Whoever goes somewhere keeps a little off the others. beach has the boats. */
void _pc_part_people(PC_WORLD *w, const _PC_MOVERS *land,
                     const _PC_MOVERS *beach, float dt);
/*
 * Removes who is far behind, and adds others out of sight. beach is land and
 * the boats.
 */
void _pc_spawn_people(PC_WORLD *w, const _PC_MOVERS *land,
                      const _PC_MOVERS *beach);

/* Runs or leaps out of the way. */
void _pc_scare_person(PC_WORLD *w, const _PC_MOVERS *movers, PC_PERSON *p,
                      const _PC_THREAT *threat);
/* One step of running; aimed if _pc_scare_person has just been called. */
void _pc_flee(PC_WORLD *w, const _PC_MOVERS *movers, PC_PERSON *p, bool aimed,
              float dt);
void _pc_step_leap(PC_WORLD *w, PC_PERSON *p, float dt);
/* Puts p on a walk, there, going its way (1) or against it (-1). */
void _pc_start_walk(PC_PERSON *p, int walk, int way, float along);
/* Sends p to the nearest pavement under no hull, and a step of the way there. */
void _pc_start_return(PC_WORLD *w, PC_PERSON *p);
void _pc_return_person(PC_WORLD *w, const _PC_MOVERS *movers, PC_PERSON *p,
                       float dt);

/* The same for one who may not be of the crowd: no bump is noted. */
void _pc_fell_person(PC_WORLD *w, PC_PERSON *p, const _PC_MOVER *by,
                     const PC_VEC2 push);
/* Down p goes, away from and out of the way of what hit it at speed. */
void _pc_knock_down(PC_WORLD *w, int index, const _PC_MOVER *by,
                    const PC_VEC2 push, float speed);
void _pc_step_fallen(PC_WORLD *w, const _PC_MOVERS *movers, PC_PERSON *p,
                     float dt);
/* Pixels/s in the frame of a timed move that p shows; false once it is over. */
bool _pc_get_move_speed(const PC_PERSON *p, float *speed);

/*
 * The first mover not faster than fastest with a circle in it, or NULL. push
 * is then the unit vector of the shortest way out, and depth how far that is.
 */
const _PC_MOVER *_pc_find_overlap(const _PC_MOVERS *movers,
                                  const PC_VEC2 place, float radius,
                                  float fastest, PC_VEC2 push, float *depth);
/*
 * True if p fits there: no mover, nothing that stands, dry and level; or for a
 * bather, on the sand or in the shallows.
 */
bool _pc_is_free(const PC_WORLD *w, const _PC_MOVERS *movers,
                 const PC_PERSON *p, const PC_VEC2 place);
/*
 * The guarantee: nobody inside a vehicle. The last thing of a step. beach is
 * land and the boats.
 */
void _pc_push_people(PC_WORLD *w, const _PC_MOVERS *land,
                     const _PC_MOVERS *beach);

/* --- Bathers --- */

/* The places for towels, all over the level. False if they are too many. */
bool _pc_find_beaches(PC_WORLD *w);
/*
 * True on the sand under the walls and in the shallows, off what is deep; and
 * on a ramp for who is on it, at from.
 */
bool _pc_is_beach(const PC_WORLD *w, const PC_VEC2 from, const PC_VEC2 at);
/* True where the water is deep enough to swim. */
bool _pc_is_afloat(const PC_WORLD *w, const PC_VEC2 at);

/* One step of SUNNING, ROAMING or SWIMMING. */
void _pc_step_bather(PC_WORLD *w, const _PC_MOVERS *movers, int index,
                     float dt);
void _pc_swim(PC_WORLD *w, const _PC_MOVERS *movers, int index, float dt);
/* Sends p home, to swim or along the beach, from wherever it is. */
void _pc_send_bather(PC_WORLD *w, PC_PERSON *p, PC_ERRAND errand);
/*
 * Its goal: along px to the side of its towel, and out, 0 to 1, of the way to
 * where one swims.
 */
void _pc_set_goal(const PC_WORLD *w, PC_PERSON *p, float out, float along);
/* It lies on its towel, or stands there, already for a while. */
void _pc_lay_bather(PC_WORLD *w, PC_PERSON *p);
void _pc_start_swim(PC_WORLD *w, PC_PERSON *p);
/* Whoever lies looks up. */
void _pc_sit_up(PC_PERSON *p);
/*
 * A step toward p's goal round what is in the way, with water px of water
 * ahead. False if it stays where it is.
 */
bool _pc_go_to_goal(PC_WORLD *w, const _PC_MOVERS *movers, int index,
                    float speed, float water, float dt);
/* px/s, when nothing comes and when something does. */
float _pc_get_swim_speed(const PC_PERSON *p, bool flees);
/* Fills the beaches out of sight. */
void _pc_spawn_bathers(PC_WORLD *w, const _PC_MOVERS *movers, bool cut);
/* False for a cook or a courier far from any kitchen. */
bool _pc_is_kind_at_home(const PC_WORLD *w, int kind, const PC_VEC2 at);

/* --- People and traffic (P3 implements, P2 calls the first three) --- */

/* True if a person may start across now, taking seconds to get over. */
bool _pc_may_walk(const PC_WORLD *w, int crossing, float seconds);
void _pc_enter_crossing(PC_WORLD *w, int crossing);
void _pc_leave_crossing(PC_WORLD *w, int crossing);
/* The counters of PC_CROSSING_USE, once a step. */
void _pc_step_crossings(PC_WORLD *w);
/* False if the turn crosses a crossing that is in use or courted. */
bool _pc_is_turn_clear(const PC_WORLD *w, int junction, int turn);
/* The speed that the people ahead leave to a vehicle, pixels/s. */
float _pc_see_people(const PC_WORLD *w, int index, const _PC_PIECE *pieces,
                     int count);
bool _pc_has_person_near(const PC_WORLD *w, const PC_VEC2 place, float reach);

/* --- Emergency events (P4) --- */

#define _PC_EVENT_APART 85.0f /* pixels between its vehicles at the start */

/* None until a while after this. */
void _pc_init_events(PC_WORLD *w, bool on);
/* Starts, watches and ends them; without them it changes nothing. */
void _pc_step_events(PC_WORLD *w);

typedef struct _PC_EVENT_WAY {
    int count;
    uint16_t tracks[PC_EVENT_WAY];
    float along; /* where the first vehicle starts on the first of them */
    float due;   /* as PC_EMERGENCY.due */
    uint16_t meet;
} _PC_EVENT_WAY;

/*
 * A way that starts out of sight, with room for so many vehicles, and crosses
 * the player's at a junction within slack seconds of him. False if none does.
 */
bool _pc_find_event_way(const PC_WORLD *w, int cars, float slack,
                        _PC_EVENT_WAY *out);

/* Notes when a chase is over. */
void _pc_step_chase(PC_WORLD *w);
/* Steps that it has been about one place, back and forth or standing. */
void _pc_count_pinned(PC_EMERGENCY *now, const PC_TRAFFIC_CAR *car);
/* True for those of a chase that is over: they stay where they are. */
bool _pc_is_halted(const PC_WORLD *w, int index);

/* The farthest vehicle out of sight that is not on duty, or -1. */
int _pc_find_spare(const PC_WORLD *w);

/* --- The police after the player (#153) --- */

/*
 * offences.c. What he hit and knocked down in the step; before is his vehicle
 * as the step found it.
 */
void _pc_note_offences(PC_WORLD *w, const PC_VEHICLE *before);
/* wanted.c. True if it will not drive again: another comes in its place. */
bool _pc_is_wreck(const PC_WORLD *w, int index);
/* Calls the police, and tells when the chase is over. */
void _pc_step_wanted(PC_WORLD *w);
/* True if he is on the land, where a car can get to him. */
bool _pc_is_in_reach(const PC_WORLD *w);
/* True if he stands, or walks, and that one of the police is beside him. */
bool _pc_is_cornered_by(const PC_WORLD *w, int index);
/* pursuit_call.c. One more police car, from out of sight; false if no lane
 * will do now. */
bool _pc_call_police(PC_WORLD *w);
/*
 * pursuit_route.c. Pixels from each lane's end, of PC_MAX_TRACKS, to a lane by
 * him. Notes how far he is from any track.
 */
void _pc_find_pursuit_costs(PC_WORLD *w, float *cost);
/* The way to him along the lanes, from the turns it does not hold yet. */
void _pc_plan_pursuit(PC_WORLD *w, int index);
/* pursuit_sight.c. Where he is, and his velocity in pixels/s; on foot he has none. */
void _pc_get_player_motion(const PC_WORLD *w, PC_VEC2 at, PC_VEC2 going);
/*
 * True if it is after the player in his van: it is faster, does not brake for
 * him, and goes on after a hit.
 */
bool _pc_is_hunting(const PC_WORLD *w, int index);
/*
 * Pixels/s faster than he that it hits him: enough to feel it, and nothing if
 * he stands or lets go, or it would push him along and never catch him.
 */
float _pc_get_ram(const PC_WORLD *w);
/* pursuit_ram.c. How fast it may come, on its lane, to him if he stands. */
float _pc_get_arrival_speed(const PC_WORLD *w, int index);
/* The engine and the tires that it hunts him with. */
void _pc_tune_pursuit(PC_HANDLING *h);
/* True if a police car can go straight there. */
bool _pc_is_line_open(const PC_WORLD *w, const PC_TRAFFIC_CAR *car,
                      const PC_VEC2 to);
/* pursuit_drive.c. Lane, straight at him, or back to a lane. */
void _pc_think_pursuit(PC_WORLD *w, int index);
/* pursuit_ram.c. The steering and the target speed of one off its lane. */
void _pc_pursue(PC_WORLD *w, int index, float offset, PC_CONTROLS *controls);

/* True if it drives on duty, and has not been standing for long. */
bool _pc_is_rushing(const PC_WORLD *w, int index);
/*
 * How far right of a lane's middle there is room to pass who stands in it:
 * half way to the lane on that side, -1 the left and 1 the right; or 0.
 */
float _pc_get_pass(const PC_TRAFFIC_MAP *map, int lane, int side);
/* True if the junction is kept for one on duty that comes from another lane. */
bool _pc_is_turn_preempted(const PC_WORLD *w, int turn);
/* The lamp's leave for a turn from the lane, or the siren's instead. */
bool _pc_has_leave(const PC_WORLD *w, int index, int lane, int turn);
/* True if a citizen has to pull over and stop. */
bool _pc_must_make_way(const PC_WORLD *w, int index);
/* True if nobody should start over the crossing now. */
bool _pc_is_siren_coming(const PC_WORLD *w, int crossing);

/* Its route again, as the event planned it. */
void _pc_keep_way(PC_WORLD *w, int index);
/* From here on it goes where its route does. */
void _pc_leave_way(PC_WORLD *w, int index);
#define _PC_DUTY_SPEED 170.0f /* pixels/s at most: to stop within _PC_SIGHT */
/* As fast as it may go now; also sets the line that it takes. */
float _pc_choose_duty_speed(PC_WORLD *w, int index);
/* PC_TRAFFIC_CAR.aside after so many seconds more on the way to aim. */
float _pc_get_aside(const PC_TRAFFIC_CAR *car, float seconds);

#endif
