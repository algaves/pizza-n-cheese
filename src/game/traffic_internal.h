#ifndef _PC_TRAFFIC_INTERNAL_H
#define _PC_TRAFFIC_INTERNAL_H

/* Shared by the files that build and use the traffic's tracks. */

#include "pc/traffic.h"

/* Where two roads' centerlines cross. */
typedef struct _PC_CROSSING {
    int road[2];
    float at[2]; /* along each; may be before its start or past its end */
    PC_VEC2 center;
} _PC_CROSSING;

/*
 * Open ends reach half their width farther, as they are painted. Returns how
 * many there are, or -1 if more than max.
 */
int _pc_find_crossings(const PC_ROAD_NETWORK *network, _PC_CROSSING *out,
                       int max);

/* As dense as wanted; _pc_add_track spaces them out again. */
#define _PC_MAX_LINE 1024
typedef struct _PC_LINE {
    int count;
    PC_VEC2 points[_PC_MAX_LINE];
} _PC_LINE;

void _pc_add_line_point(_PC_LINE *line, float x, float y);

/*
 * Appends a track with the line's points and speeds, at most limit; the rest
 * of it is zero. NULL if it does not fit.
 */
PC_TRACK *_pc_add_track(PC_TRAFFIC_MAP *map, const _PC_LINE *line,
                        float limit);

/* The turns from every lane, with the map holding only lanes. */
bool _pc_add_turns(PC_TRAFFIC_MAP *map, const PC_ROAD_NETWORK *network);

/* Which turns of each junction cannot be driven at once. */
void _pc_find_conflicts(PC_TRAFFIC_MAP *map);

/*
 * Lights at the junctions of an avenue or a boulevard. Those with little room
 * between them share a controller, so that few have to wait there. False if
 * they do not fit.
 */
bool _pc_add_lights(PC_TRAFFIC_MAP *map, const PC_ROAD_NETWORK *network);

/*
 * Splits the green of the road, at the junction at a point, whose left turns
 * cross who comes against them. False if there is none, or no lights, or their
 * controller has one split already.
 */
bool _pc_split_phases(PC_TRAFFIC_MAP *map, const PC_VEC2 at);

#define _PC_DEGREES 57.29577951308232f /* in a radian */

/* 0 to 65535. */
uint32_t _pc_get_random(uint32_t *state);

/* A lane's or a turn's next track, at random. */
uint16_t _pc_choose_next(PC_TRAFFIC_CAR *car, const PC_TRACK *track);
/* Puts the vehicle's route on a track, going on at random. */
void _pc_start_route(const PC_TRAFFIC_MAP *map, PC_TRAFFIC_CAR *car,
                     int track, float along);
/*
 * Moves along to where the vehicle is now, on the next track if it went on to
 * it. offset is how far it is right of the track, in pixels, and turned how
 * much its nose points right of it, in degrees.
 */
void _pc_follow_route(const PC_TRAFFIC_MAP *map, PC_TRAFFIC_CAR *car,
                      float *offset, float *turned);

/* A straight piece of the way ahead. */
typedef struct _PC_PIECE {
    PC_VEC2 at, way; /* its start, and its unit direction */
    float start;     /* pixels along the route from the vehicle's middle */
    float length;
    float speed;     /* allowed at its start */
} _PC_PIECE;

#define _PC_MAX_PIECES 64

/* The route's pieces up to reach pixels ahead, the first under the vehicle. */
int _pc_get_path(const PC_TRAFFIC_MAP *map, const PC_TRAFFIC_CAR *car,
                 float reach, _PC_PIECE *pieces);

#endif
