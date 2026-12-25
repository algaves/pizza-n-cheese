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

#endif
