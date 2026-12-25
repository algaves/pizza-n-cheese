#ifndef _PC_LEVEL_INTERNAL_H
#define _PC_LEVEL_INTERNAL_H

/* Shared by the files that read a level. */

#include "pc/level.h"

#define _PC_ROAD_NEAR 48.0f  /* roads farther from a point are not sought */
#define _PC_EDGE_WOBBLE 5.0f /* pixels a zone's edge strays, at most */

typedef struct _PC_PARSER {
    PC_LEVEL *level;
    PC_ROAD *road; /* the one still open, or NULL */
    int road_line;
} _PC_PARSER;

/* A strip of lanes across a road, in pixels from its centerline. */
typedef struct _PC_LANES {
    float from, to;
    int count;
} _PC_LANES;

/* One side of a two way road, outwards; side is PC_PARKING_LEFT or RIGHT. */
_PC_LANES _pc_get_side_lanes(PC_ROAD_TYPE type, int lanes, int parking,
                             int side, float half);
/* The whole of a one way road, from its left, which is negative. */
_PC_LANES _pc_get_oneway_lanes(int lanes, int parking, float half);
/* How many go that way; back is against the road's own direction. */
int _pc_count_lanes(const PC_ROAD_PATH *path, bool back);
/*
 * The middle of a lane, counted from the rightmost as its drivers see it, 0:
 * pixels to the right of the centerline, going forward.
 */
float _pc_get_lane_offset(const PC_ROAD_PATH *path, bool back, int lane);

/* Fills the boxes of a path, which has at least one sample. */
void _pc_set_road_bounds(PC_ROAD_PATH *path);

/* Each takes a line's words and returns what is wrong with them, or NULL. */
const char *_pc_add_building(PC_LEVEL *level, char *const *words, int count);
/* Reads count finite numbers. */
bool _pc_to_numbers(char *const *words, float *numbers, int count);
const char *_pc_add_parked(PC_LEVEL *level, char *const *words, int count);
/* How many vehicles drive around. */
const char *_pc_set_traffic(PC_LEVEL *level, char *const *words, int count);
const char *_pc_add_zone(PC_LEVEL *level, char *const *words, int count);
const char *_pc_start_road(_PC_PARSER *p, char *const *words, int count,
                           int line);
/* The words after a road's width; its width must be set. */
const char *_pc_set_road_kind(PC_ROAD *road, char *const *words, int count);
/* A line inside a road: a point, "close" or "end". */
const char *_pc_continue_road(_PC_PARSER *p, char *const *words, int count);

#endif
