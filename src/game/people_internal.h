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
/* True if the point is pavement, free of what stands. */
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

/* --- People (P2) --- */

/* What can touch a person, as the step leaves it. The player's car is first. */
typedef struct _PC_MOVER {
    PC_HIT_REF ref;
    const PC_POLYGON *shape; /* in the world */
    PC_VEC2 velocity;        /* pixels/s */
    float speed, spin;       /* pixels/s; radians/s, as a body's */
    float reach;             /* of the farthest corner from its center */
    bool steady;             /* traffic that follows its lane */
} _PC_MOVER;

#define _PC_MAX_MOVERS \
    (1 + PC_MAX_TRAFFIC + PC_MAX_PARKED + PC_WORLD_BODY_COUNT)
typedef struct _PC_MOVERS {
    int count;
    _PC_MOVER all[_PC_MAX_MOVERS];
} _PC_MOVERS;

void _pc_find_movers(const PC_WORLD *w, _PC_MOVERS *out);

typedef enum _PC_ALARM { _PC_CALM, _PC_BEWARE, _PC_RUN } _PC_ALARM;

typedef struct _PC_THREAT {
    PC_HIT_REF ref;
    float seconds; /* until it is there */
    float heading; /* of its path, degrees */
    float side;    /* pixels that the person is right of the path's middle */
    float room;    /* and how many it takes to be clear of it */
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
/* Removes who is far behind, and adds others out of sight. */
void _pc_spawn_people(PC_WORLD *w, const _PC_MOVERS *movers);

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
/* True if a person fits there: no mover, nothing that stands, dry and level. */
bool _pc_is_free(const PC_WORLD *w, const _PC_MOVERS *movers,
                 const PC_VEC2 place, float radius);
/* The guarantee: nobody inside a vehicle. The last thing of a step. */
void _pc_push_people(PC_WORLD *w, const _PC_MOVERS *movers);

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

void _pc_step_events(PC_WORLD *w);
/* The lanes of a way through junction meet; how many, or 0. */
int _pc_find_event_route(const PC_WORLD *w, int meet, uint16_t *lanes,
                         int max);
/* True if a vehicle on duty takes the junction from this turn. */
bool _pc_is_turn_preempted(const PC_WORLD *w, int index, int junction,
                           int turn);
void _pc_drive_chase(PC_WORLD *w);

#endif
