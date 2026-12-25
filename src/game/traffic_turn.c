/* The turns: from each lane into those of the roads its junction opens. */
#include <math.h>

#include "level_internal.h"
#include "traffic_internal.h"

#define BEND_LIMIT 60.0f    /* pixels/s */
#define PARALLEL 0.1f       /* sine: straighter than this has no arc */
#define LINE_STEP 4.0f      /* pixels */

typedef enum WAY { STRAIGHT, RIGHT, LEFT } WAY;

/* A lane's end, or start: where a turn begins and ends. */
typedef struct TIP {
    PC_VEC2 at, to;
} TIP;

static TIP get_tip(const PC_TRAFFIC_MAP *map, int lane, bool end)
{
    TIP tip;

    pc_get_track_point(map, lane, end ? map->tracks[lane].length : 0.0f,
                       tip.at, tip.to);
    return tip;
}

static float cross(const PC_VEC2 a, const PC_VEC2 b)
{
    return a[0] * b[1] - a[1] * b[0];
}

/* A smooth curve between tips whose lines do not meet ahead of both. */
static void trace_curve(_PC_LINE *line, const TIP *a, const TIP *b)
{
    const float length = hypotf(b->at[0] - a->at[0], b->at[1] - a->at[1]);
    const int steps = (int)ceilf(length / LINE_STEP) + 1;
    int i;

    for (i = 0; i <= steps; i++) {
        const float t = (float)i / (float)steps, s = 1.0f - t;
        const float from = s * s * (1.0f + 2.0f * t), leave = s * s * t;
        const float to = t * t * (3.0f - 2.0f * t), arrive = t * t * s;

        _pc_add_line_point(line,
                           from * a->at[0] + to * b->at[0] +
                               length * (leave * a->to[0] - arrive * b->to[0]),
                           from * a->at[1] + to * b->at[1] +
                               length * (leave * a->to[1] - arrive * b->to[1]));
    }
}

/* Straight, an arc as wide as fits, and straight. */
static void trace_turn(_PC_LINE *line, const TIP *a, const TIP *b)
{
    const PC_VEC2 way = {b->at[0] - a->at[0], b->at[1] - a->at[1]};
    const float side = cross(a->to, b->to);
    const float before = cross(way, b->to) / side; /* to where they meet */
    const float after = cross(a->to, way) / side;
    const float bend =
        atan2f(side, a->to[0] * b->to[0] + a->to[1] * b->to[1]);
    float reach, radius;
    PC_VEC2 start;
    int steps, i;

    line->count = 0;
    if (!(fabsf(side) > PARALLEL && before > 0.0f && after > 0.0f)) {
        trace_curve(line, a, b);
        return;
    }
    reach = fminf(before, after);
    radius = reach / tanf(bend / 2.0f); /* negative to the left */
    start[0] = a->at[0] + a->to[0] * (before - reach);
    start[1] = a->at[1] + a->to[1] * (before - reach);
    steps = (int)ceilf(radius * bend / LINE_STEP);
    _pc_add_line_point(line, a->at[0], a->at[1]);
    for (i = 0; i <= steps; i++) {
        const float angle = bend * (float)i / (float)steps;
        const float ahead = radius * sinf(angle);
        const float aside = radius * (1.0f - cosf(angle));

        _pc_add_line_point(line,
                           start[0] + a->to[0] * ahead - a->to[1] * aside,
                           start[1] + a->to[1] * ahead + a->to[0] * aside);
    }
    _pc_add_line_point(line, b->at[0], b->at[1]);
}

/*
 * The lanes that leave each junction, in order: those of junction i are
 * lanes[first[i]] to lanes[first[i + 1] - 1].
 */
typedef struct EXITS {
    uint16_t first[PC_MAX_JUNCTIONS + 1], lanes[PC_MAX_TRACKS];
} EXITS;

static void list_exits(EXITS *exits, const PC_TRAFFIC_MAP *map)
{
    int junction, lane, count = 0;

    for (junction = 0; junction < map->junction_count; junction++) {
        exits->first[junction] = (uint16_t)count;
        for (lane = 0; lane < map->lane_count; lane++) {
            if (map->tracks[lane].from == junction) {
                exits->lanes[count++] = (uint16_t)lane;
            }
        }
    }
    exits->first[junction] = (uint16_t)count;
}

/* False if it is back where lane comes from; else in which way exit is. */
static bool get_way(const PC_TRAFFIC_MAP *map, int lane, int exit, WAY *way)
{
    const PC_TRACK *a = &map->tracks[lane], *b = &map->tracks[exit];
    TIP from, to;

    if (a->road == b->road && a->back != b->back) {
        return false;
    }
    from = get_tip(map, lane, true);
    to = get_tip(map, exit, false);
    *way = a->road == b->road               ? STRAIGHT
           : cross(from.to, to.to) > 0.0f ? RIGHT
                                            : LEFT;
    return true;
}

/*
 * Straight on keeps the lane. The rightmost lane also turns right, into the
 * right half of the lanes there, and the leftmost left, into the left half.
 * Where the road ends its right half of lanes turns right and the rest left;
 * if only one way is open all take it. A middle lane is in both halves.
 */
static bool is_taken(const bool open[3], WAY way, int lane, int lanes,
                     int exit, int exits)
{
    if (way == STRAIGHT) {
        return exit == lane;
    }
    if (way == RIGHT ? exit >= (exits + 1) / 2 : exit < exits / 2) {
        return false;
    }
    if (open[STRAIGHT]) {
        return way == RIGHT ? lane == 0 : lane == lanes - 1;
    }
    if (open[RIGHT] && open[LEFT]) {
        return way == RIGHT ? lane < (lanes + 1) / 2 : lane >= lanes / 2;
    }
    return true;
}

static bool add_turn(PC_TRAFFIC_MAP *map, int lane, int exit, WAY way)
{
    const TIP from = get_tip(map, lane, true), to = get_tip(map, exit, false);
    const float limit =
        fminf(map->points[map->tracks[lane].first].speed,
              map->points[map->tracks[exit].first].speed);
    PC_JUNCTION *junction = &map->junctions[map->tracks[lane].junction];
    _PC_LINE line;
    PC_TRACK *turn;

    trace_turn(&line, &from, &to);
    turn = _pc_add_track(map, &line,
                         way == STRAIGHT ? limit : fminf(limit, BEND_LIMIT));
    if (junction->turns == PC_MAX_TURNS) {
        map->full = "too many turns in a junction";
    }
    if (turn == NULL || map->full != NULL) {
        return false;
    }
    turn->turn = (int8_t)junction->turns++;
    turn->junction = map->tracks[lane].junction;
    turn->from = (int16_t)lane;
    turn->next = (uint16_t)exit;
    turn->next_count = 1;
    if (map->tracks[lane].next_count++ == 0) {
        map->tracks[lane].next = (uint16_t)(turn - map->tracks);
    }
    return true;
}

bool _pc_add_turns(PC_TRAFFIC_MAP *map, const PC_ROAD_NETWORK *network)
{
    EXITS exits;
    int lane, i;

    list_exits(&exits, map);
    for (lane = 0; lane < map->lane_count; lane++) {
        const PC_TRACK *a = &map->tracks[lane];
        const int lanes = _pc_count_lanes(&network->paths[a->road], a->back);
        const int first = exits.first[a->junction];
        const int end = exits.first[a->junction + 1];
        bool open[3] = {false, false, false};
        WAY way;

        for (i = first; i < end; i++) {
            if (get_way(map, lane, exits.lanes[i], &way)) {
                open[way] = true;
            }
        }
        for (i = first; i < end; i++) {
            const int exit = exits.lanes[i];
            const PC_TRACK *b = &map->tracks[exit];

            if (get_way(map, lane, exit, &way) &&
                is_taken(open, way, a->lane, lanes, b->lane,
                         _pc_count_lanes(&network->paths[b->road],
                                         b->back)) &&
                !add_turn(map, lane, exit, way)) {
                return false;
            }
        }
        if (a->next_count == 0) {
            return false;
        }
    }
    return true;
}
