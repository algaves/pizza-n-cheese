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

/* One step of all of them, after the vehicles'. */
void _pc_step_people(PC_WORLD *w, float dt);
void _pc_walk_person(PC_WORLD *w, int index, float dt);
void _pc_spawn_people(PC_WORLD *w);
/* The vehicle that will hit p, if any, and the seconds until then. */
bool _pc_find_threat(const PC_WORLD *w, const PC_PERSON *p, PC_HIT_REF *threat,
                     float *seconds);
void _pc_flee(PC_WORLD *w, int index, float dt);
void _pc_knock_down(PC_WORLD *w, int index, PC_HIT_REF by, const PC_VEC2 push,
                    float speed);
void _pc_step_fallen(PC_WORLD *w, int index, float dt);
/* The guarantee: nobody inside a vehicle. The last thing in pc_step_world. */
void _pc_push_people(PC_WORLD *w);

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
