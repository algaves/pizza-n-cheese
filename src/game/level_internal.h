#ifndef _PC_LEVEL_INTERNAL_H
#define _PC_LEVEL_INTERNAL_H

/* Shared by the files that read a level. */

#include "pc/level.h"

#define _PC_ROAD_NEAR 48.0f  /* roads farther from a point are not sought */
#define _PC_EDGE_WOBBLE 5.0f /* pixels a zone's edge strays, at most */

typedef struct _PC_PARSER {
    PC_LEVEL *level;
    PC_ROAD *road;   /* the one still open, or NULL; */
    PC_SHAPE *shape; /* or the island, area or path */
    PC_LEVEL_ROUTE *route; /* or the boats' */
    int open_line;   /* where it started */
} _PC_PARSER;

/* A curve being sampled; count starts at 0. */
typedef struct _PC_TRACE {
    const PC_VEC2 *points;
    int point_count;
    bool closed;
    PC_ROAD_SAMPLE *samples;
    int count, room;
    float step; /* longest distance between two samples */
} _PC_TRACE;

/* Adds the curve from point i to the next one; false when it is full. */
bool _pc_trace_span(_PC_TRACE *trace, int i);

/* False if they do not fit: then there are none. */
bool _pc_build_shapes(PC_ROAD_NETWORK *network, const PC_LEVEL *level);

/* A sampled curve, with a box for each PC_ROAD_RUN segments. */
typedef struct _PC_POLYLINE {
    const PC_ROAD_SAMPLE *samples;
    const float (*runs)[4];
    int count;
    float step;
} _PC_POLYLINE;

/* The nearest place of one to a point. */
typedef struct _PC_NEAREST {
    float offset; /* before the search: only nearer ones count */
    float along;
    bool right;
    PC_VEC2 away, forward; /* to the point, and along the curve; any length */
    int segment;
    const PC_ROAD_PATH *path; /* the caller's */
} _PC_NEAREST;

void _pc_find_nearest(_PC_NEAREST *best, const _PC_POLYLINE *line, float x,
                      float y);

/* Sets every road's tees, from the finished paths. */
void _pc_find_tees(PC_ROAD_NETWORK *network);
/*
 * True where the place is of a road that ended before it, at a T: over the
 * centerline of the other, whose far edge its round end must not bulge.
 */
bool _pc_is_past_tee(const _PC_NEAREST *best, float x, float y);

/* Where the roads go over the sea. Call it with all else built. */
void _pc_find_bridges(PC_ROAD_NETWORK *network, const PC_LEVEL *level);
/* True if there is only water at the point, but for roads. */
bool _pc_is_water(const PC_LEVEL *level, const PC_ROAD_NETWORK *network,
                  float x, float y);
/* True if the side's rail, 0 the left one, goes on so far along. */
static inline bool _pc_has_rail(const PC_BRIDGE *bridge, int side, float along)
{
    return along >= bridge->rails[side][0] && along <= bridge->rails[side][1];
}
/* True on a rail: no other road crosses it. */
static inline bool _pc_is_rail(const PC_ROAD_HIT *road)
{
    return road->bridge != NULL && road->roads == 0 &&
           road->edge < PC_RAIL_WIDTH &&
           _pc_has_rail(road->bridge, road->right, road->along);
}

#define _PC_FAR 1e6f /* a distance to what is not there */

/* The curve's nearest place; false if there is none nearer than limit. */
bool _pc_find_side(_PC_NEAREST *best, const PC_ROAD_NETWORK *network,
                   const PC_SHAPE_CURVE *c, float x, float y, float limit);
/* True if the point is inside a closed curve. */
bool _pc_is_inside(const PC_ROAD_NETWORK *network, const PC_SHAPE_CURVE *c,
                   float x, float y);
/* The spot's shore, and what is there without areas and paths. */
void _pc_find_shore(PC_SPOT *spot, const PC_ROAD_NETWORK *network, float x,
                    float y);
/*
 * The last area or path over the point that came after `order` in the file, or
 * NULL. Ragged ones are tested at (rx, ry). It sets the spot's border or strip;
 * the shore has to be found. Piers are passed over without planks.
 */
const PC_SHAPE_CURVE *_pc_find_cover(PC_SPOT *spot,
                                     const PC_ROAD_NETWORK *network, float x,
                                     float y, float rx, float ry, int order,
                                     bool planks);
/* True on a bridge or a pier, also where a road crosses the bridge. */
static inline bool _pc_is_deck(const PC_SPOT *spot)
{
    return spot->bridge || spot->surface == PC_SURFACE_PLANKS ||
           (spot->road.bridge != NULL && spot->road.roads > 0);
}
/* What there is under the bridges and piers. */
/*
 * The coast alone, as if nothing lay on it: what a road, a zone or a path
 * covers still says how far the sea is.
 */
void _pc_get_coast(PC_SPOT *spot, const PC_ROAD_NETWORK *network, float x,
                   float y);

void _pc_get_under(PC_SPOT *spot, const PC_LEVEL *level,
                   const PC_ROAD_NETWORK *network, float x, float y);
/* The spot's wall, and on water a pier's shadow. */
void _pc_find_wall(PC_SPOT *spot, const PC_ROAD_NETWORK *network, float x,
                   float y);

/* A zebra, from the edge of the road that is crossed, before it. */
#define _PC_ZEBRA_FROM 3.0f
#define _PC_ZEBRA_TO 14.0f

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

/* The point so far along the road, and to the right of its centerline. */
void _pc_get_road_place(const PC_ROAD_PATH *path, float at, float right,
                        PC_VEC2 point);

/* box: left, top, right, bottom of all, of which there is at least one. */
void _pc_set_bounds(const PC_ROAD_SAMPLE *samples, int count, float box[4],
                    float (*runs)[4]);

/* Each takes a line's words and returns what is wrong with them, or NULL. */
const char *_pc_add_building(PC_LEVEL *level, char *const *words, int count);
const char *_pc_add_prop(PC_LEVEL *level, char *const *words, int count);
/* Reads count finite numbers. */
bool _pc_to_numbers(char *const *words, float *numbers, int count);
/* Whole degrees, 0 to 359. */
bool _pc_is_heading(float degrees);
const char *_pc_add_ramp(PC_LEVEL *level, char *const *words, int count);
const char *_pc_add_span(PC_LEVEL *level, char *const *words, int count);
const char *_pc_add_split(PC_LEVEL *level, char *const *words, int count);
const char *_pc_add_parked(PC_LEVEL *level, char *const *words, int count);
/* How many vehicles drive around. */
const char *_pc_set_traffic(PC_LEVEL *level, char *const *words, int count);
/* The people that walk about, and their cast. */
const char *_pc_set_people(PC_LEVEL *level, char *const *words, int count);
const char *_pc_set_events(PC_LEVEL *level, char *const *words, int count);
const char *_pc_add_zone(PC_LEVEL *level, char *const *words, int count);
const char *_pc_start_road(_PC_PARSER *p, char *const *words, int count,
                           int line);
/* The words after a road's width; its width must be set. */
const char *_pc_set_road_kind(PC_ROAD *road, char *const *words, int count);
/* A line inside a road: a point, "close" or "end". */
const char *_pc_continue_road(_PC_PARSER *p, char *const *words, int count);
/* The same for an island, an area or a path. */
const char *_pc_start_shape(_PC_PARSER *p, char *const *words, int count,
                            int line);
const char *_pc_continue_shape(_PC_PARSER *p, char *const *words, int count);
/* The same for the boats' ways. */
const char *_pc_start_sea_route(_PC_PARSER *p, char *const *words, int count,
                            int line);
const char *_pc_continue_sea_route(_PC_PARSER *p, char *const *words, int count);
/* PC_SURFACES if there is no such word. */
PC_SURFACE _pc_find_surface(const char *word);
/* True for the first word of a statement. */
bool _pc_is_statement(const char *word);
const char *_pc_add_item(PC_LEVEL *level, char *const *words, int count);

/* On a lake's water, and not on the shallows of the sea. */
bool _pc_is_lake(const PC_SPOT *s);
bool _pc_has_lake(const PC_LEVEL *level, const PC_ROAD_NETWORK *network);
/* Moves at along the unit vector way to a lake's edge; false if none is in reach. */
bool _pc_cross_bank(const PC_LEVEL *level, const PC_ROAD_NETWORK *network,
                    PC_VEC2 at, const PC_VEC2 way, float reach);
/* Moves at to the nearest edge of a lake; land gets the unit vector out of it. */
bool _pc_find_bank(const PC_LEVEL *level, const PC_ROAD_NETWORK *network,
                   PC_VEC2 at, PC_VEC2 land, float reach);

#endif
