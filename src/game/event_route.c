/*
 * A way for an emergency: from a lane out of sight to a junction that the
 * player is about to reach, over it from another road, and far on.
 */
#include <math.h>

#include "people_internal.h"

#define NEAREST 1000.0f   /* pixels from the camera where it starts */
#define FARTHEST 1500.0f
#define ROOM 150.0f       /* and from other traffic, that moves */
#define PLACE_STEP 80.0f  /* between the places tried on a lane */
#define ON_LANE 45.0f     /* pixels from the middle of the player's lane */
#define SAME_WAY 0.7f     /* cosine between his way and the lane's */
#define MOVING 40.0f      /* pixels/s: slower, he will not arrive */
#define SOONEST 6.0f      /* s until he is at the junction */
#define LATEST 20.0f
#define HOPS 8            /* junctions ahead of him that are looked at */
#define BEYOND 2400.0f    /* pixels that it goes on after them */
#define SHORT 75.0f       /* a lane where a fire engine blocks a junction */
#define SHORT_COST 5.0f   /* s that it is worth to avoid one */
#define FASTER 1.35f      /* times the traffic's speed that it averages, */
#define FASTER_TURN 1.15f /* and in turns */
#define NOWHERE 1e6f

/* What is asked of the search, and the best found so far. */
typedef struct SEARCH {
    const PC_WORLD *w;
    int cars;
    float missed; /* s between them, of the best */
    _PC_EVENT_WAY *out;
} SEARCH;

static float get_seconds(const PC_TRAFFIC_MAP *map, int track)
{
    const PC_TRACK *t = &map->tracks[track];
    const float speed = map->points[t->first + t->count / 2].speed;

    return t->length /
           fminf(speed * (track < map->lane_count ? FASTER : FASTER_TURN),
                 _PC_DUTY_SPEED);
}

/* The lane that the player drives along, or -1. */
static int find_player_lane(const PC_WORLD *w, const PC_VEC2 way, float *along)
{
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    const float *at = w->players[0].car.collider.center;
    float nearest = ON_LANE;
    int i, k, found = -1;

    for (i = 0; i < map->lane_count; i++) {
        const PC_TRACK *t = &map->tracks[i];

        for (k = 0; k + 1 < t->count; k++) {
            const PC_TRACK_POINT *p = &map->points[t->first + k];
            const float away = hypotf(p->x - at[0], p->y - at[1]);

            if (away < nearest &&
                (p[1].x - p->x) * way[0] + (p[1].y - p->y) * way[1] >
                    SAME_WAY * t->step) {
                nearest = away;
                found = i;
                *along = (float)k * t->step;
            }
        }
    }
    return found;
}

/*
 * The straightest turn of a lane, among those that cross another turn if that
 * is not -1; or -1. One into a lane shorter than shortest only if all are.
 */
static int find_turn(const PC_TRAFFIC_MAP *map, int lane, int crossed,
                     float shortest)
{
    const PC_TRACK *t = &map->tracks[lane];
    float straightest = -10.0f;
    PC_VEC2 at, from, to;
    int i, found = -1;

    pc_get_track_point(map, lane, t->length, at, from);
    for (i = t->next; i < t->next + t->next_count; i++) {
        float straight;

        if (crossed >= 0 &&
            !(map->tracks[crossed].conflicts >> map->tracks[i].turn & 1)) {
            continue;
        }
        pc_get_track_point(map, i, map->tracks[i].length, at, to);
        straight = from[0] * to[0] + from[1] * to[1];
        if (map->tracks[map->tracks[i].next].length < shortest) {
            straight -= 5.0f; /* more than any two cosines differ */
        }
        if (straight > straightest) {
            straightest = straight;
            found = i;
        }
    }
    return found;
}

/*
 * The seconds from each lane's start to its end at the junction, and the turn
 * to take from it; where the player comes from does not count.
 */
static void find_costs(const PC_TRAFFIC_MAP *map, int meet, int player_lane,
                       int crossed, float *cost, uint16_t *turn)
{
    bool changed = true;
    int i;

    for (i = 0; i < map->lane_count; i++) {
        const PC_TRACK *t = &map->tracks[i];

        cost[i] = NOWHERE;
        turn[i] = 0;
        if (t->junction == meet &&
            (player_lane < 0 || t->road != map->tracks[player_lane].road) &&
            find_turn(map, i, crossed, 0.0f) >= 0) {
            cost[i] = get_seconds(map, i);
        }
    }
    while (changed) {
        changed = false;
        for (i = map->lane_count; i < map->track_count; i++) {
            const PC_TRACK *t = &map->tracks[i];
            float c = cost[t->next];

            if (t->junction == meet || c >= NOWHERE) {
                continue;
            }
            c += get_seconds(map, i) + get_seconds(map, t->from) +
                 (map->tracks[t->from].length < SHORT ? SHORT_COST : 0.0f);
            if (c < cost[t->from] - 1e-3f) {
                cost[t->from] = c;
                turn[t->from] = (uint16_t)i;
                changed = true;
            }
        }
    }
}

static bool has_track(const _PC_EVENT_WAY *way, int track)
{
    int i;

    for (i = 0; i < way->count && way->tracks[i] != track; i++) {
    }
    return i < way->count;
}

/* From the lane to the junction, over it and on, as straight as it can. */
static bool trace_way(const PC_TRAFFIC_MAP *map, int lane, int meet,
                      int crossed, const uint16_t *turn, _PC_EVENT_WAY *way)
{
    float beyond = 0.0f;
    bool met = false;

    way->count = 0;
    way->tracks[way->count++] = (uint16_t)lane;
    while (beyond < BEYOND && way->count + 2 <= PC_EVENT_WAY) {
        const bool here = map->tracks[lane].junction == meet && !met;
        const int next = here  ? find_turn(map, lane, crossed, SHORT)
                         : met ? find_turn(map, lane, -1, SHORT)
                               : turn[lane];

        lane = map->tracks[next].next;
        if (has_track(way, lane)) { /* a ring: from here on, at random */
            break;
        }
        met = met || here; /* not if the ring closes there: it is not on it */
        way->tracks[way->count++] = (uint16_t)next;
        way->tracks[way->count++] = (uint16_t)lane;
        beyond += met ? map->tracks[next].length + map->tracks[lane].length
                      : 0.0f;
    }
    return met;
}

/* True if all the event's vehicles fit there, out of sight. */
static bool is_start_open(const SEARCH *s, int lane, float along)
{
    const PC_PLAYER *p = &s->w->players[0];
    int i;

    for (i = 0; i < s->cars; i++) {
        PC_VEC2 at, way;
        float away;

        pc_get_track_point(&s->w->traffic.map, lane,
                           along - (float)i * _PC_EVENT_APART, at, way);
        away = hypotf(at[0] - p->view.position[0],
                      at[1] - p->view.position[1]);
        if (away < NEAREST || away > FARTHEST ||
            !_pc_is_place_open(s->w, -1, at, way, ROOM)) {
            return false;
        }
    }
    return !_pc_is_lane_awaited(&s->w->traffic, lane);
}

/* due: s until the player is at the junction, or less than 0 if he stands. */
static void search(SEARCH *s, int meet, int player_lane, float due)
{
    const PC_TRAFFIC_MAP *map = &s->w->traffic.map;
    const int crossed =
        player_lane >= 0 ? find_turn(map, player_lane, -1, 0.0f) : -1;
    float cost[PC_MAX_TRACKS], along;
    uint16_t turn[PC_MAX_TRACKS];
    int i;

    find_costs(map, meet, player_lane, crossed, cost, turn);
    for (i = 0; i < map->lane_count; i++) {
        const float length = map->tracks[i].length;

        if (cost[i] >= NOWHERE) {
            continue;
        }
        for (along = _PC_LANE_START + (float)(s->cars - 1) * _PC_EVENT_APART;
             along <= length - _PC_LANE_END; along += PLACE_STEP) {
            const float seconds =
                cost[i] - get_seconds(map, i) * along / length;
            const float missed =
                due < 0.0f ? seconds * 1e-3f : fabsf(seconds - due);
            _PC_EVENT_WAY way;

            if (missed < s->missed && is_start_open(s, i, along) &&
                trace_way(map, i, meet, crossed, turn, &way)) {
                way.along = along;
                way.meet = (uint16_t)meet;
                way.due = due;
                s->missed = missed;
                *s->out = way;
            }
        }
    }
}

/* The junction nearest to who stands. */
static int find_junction(const PC_WORLD *w)
{
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    const float *at = w->players[0].car.collider.center;
    float nearest = INFINITY;
    int i, found = 0;

    for (i = 0; i < map->junction_count; i++) {
        const float *center = map->junctions[i].center;
        const float away = hypotf(center[0] - at[0], center[1] - at[1]);

        if (away < nearest) {
            nearest = away;
            found = i;
        }
    }
    return found;
}

bool _pc_find_event_way(const PC_WORLD *w, int cars, float slack,
                        _PC_EVENT_WAY *out)
{
    const PC_PLAYER *p = &w->players[0];
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    SEARCH s = {w, cars, slack, out};
    float speed, along = 0.0f, due;
    PC_BODY car;
    PC_VEC2 way;
    int lane, hop;

    out->count = 0;
    pc_load_vehicle_body(&car, &p->car, &p->handling);
    speed = hypotf(car.velocity[0], car.velocity[1]);
    if (speed < MOVING) {
        search(&s, find_junction(w), -1, -1.0f);
        return out->count > 0;
    }
    way[0] = car.velocity[0] / speed;
    way[1] = car.velocity[1] / speed;
    lane = find_player_lane(w, way, &along);
    if (lane < 0) { /* off the roads nobody knows where he goes */
        return false;
    }
    due = (map->tracks[lane].length - along) / speed;
    for (hop = 0; hop < HOPS && due <= LATEST; hop++) {
        const int turn = find_turn(map, lane, -1, 0.0f);

        if (due >= SOONEST) {
            search(&s, map->tracks[lane].junction, lane, due);
        }
        lane = map->tracks[turn].next;
        due += (map->tracks[turn].length + map->tracks[lane].length) / speed;
    }
    return out->count > 0;
}
