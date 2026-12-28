/*
 * Where on the pavement each one walks and stands, so that they are not on top
 * of each other. They only choose: people_apart.c moves them.
 */
#include <math.h>

#include "people_internal.h"

#define RIGHT 4.5f      /* px to their right that they keep, at least, */
#define LANE 3.0f       /* and so many more from one lane to the next */
#define WIDE 12.0f      /* px between two that do not touch */
#define FACING 26.0f    /* px ahead that they mind who comes, */
#define FOLLOWED 13.0f  /* and who goes their way */
#define BESIDE 6.0f     /* px behind that still count as beside */
#define CLOSE 10.0f     /* px: so near behind another they go at his pace */
#define SWERVE 0.15f    /* what a px off their lane is worth, */
#define CHANGE 1.0f     /* and one off where they are going already */
#define ROWS 5          /* of those who stand, */
#define PLACES 5        /* and in each */
#define FAR 90.0f       /* px: nobody goes so far to stand */
#define DOOR 20.0f      /* px that they keep off where pizzas are taken, */
#define DOOR_AHEAD 50.0f /* from how far they go round it, */
#define DOOR_WORTH 3.0f  /* and a px of that over one off each other */

float _pc_get_lane_aside(const PC_PERSON *p)
{
    return (RIGHT + LANE * (float)p->lane) * (float)p->way;
}

/* One near p, from its place, along its walk and to the right of that. */
typedef struct NEIGHBOR {
    float ahead, right, pace;
} NEIGHBOR;

/* The pizzeria's door that p is about to pass, or NULL. */
static const float *find_door(const PC_WORLD *w, const PC_PERSON *p,
                              const PC_VEC2 way)
{
    int i;

    for (i = 0; i < w->stops.base_count; i++) {
        const float *door = w->stops.bases[i].door;
        const float dx = door[0] - p->place[0], dy = door[1] - p->place[1];
        const float ahead = (dx * way[0] + dy * way[1]) * (float)p->way;

        if (ahead > -DOOR && ahead < DOOR_AHEAD &&
            fabsf(dy * way[0] - dx * way[1]) < DOOR_AHEAD) {
            return door;
        }
    }
    return NULL;
}

/*
 * Those near p and not behind it, up to max. ahead is along the way that p
 * goes, right to the right of the walk's direction, from the walk's middle.
 * The player on foot is one of them.
 */
static int find_neighbors(const PC_WORLD *w, int index, NEIGHBOR *out, int max)
{
    const PC_PERSON *p = &w->people.all[index];
    int i, count = 0;
    PC_VEC2 at, way;

    pc_get_walk_point(&w->people.map, p->walk, p->along, at, way);
    for (i = 0; i <= PC_MAX_PEOPLE && count < max; i++) {
        const PC_PERSON *q =
            i < PC_MAX_PEOPLE ? &w->people.all[i] : &w->walker.person;
        const float dx = q->place[0] - p->place[0];
        const float dy = q->place[1] - p->place[1];
        NEIGHBOR n;

        if (!q->alive || i == index || fabsf(dx) > FACING ||
            fabsf(dy) > FACING) {
            continue;
        }
        n.ahead = (dx * way[0] + dy * way[1]) * (float)p->way;
        /* pixels a second, along the way of p */
        n.pace = ((q->place[0] - q->before[0]) * way[0] +
                  (q->place[1] - q->before[1]) * way[1]) *
                 (float)p->way * 120.0f;
        if (n.ahead < -BESIDE || n.ahead > (n.pace > 2.0f ? FOLLOWED : FACING)) {
            continue;
        }
        n.right = (q->place[1] - at[1]) * way[0] - (q->place[0] - at[0]) * way[1];
        out[count++] = n;
    }
    return count;
}

/* How much a line is in the way of them; 0 if of nobody. */
static float get_crowd(const NEIGHBOR *near, int count, float aside)
{
    float crowd = 0.0f;
    int i;

    for (i = 0; i < count; i++) {
        crowd += fmaxf(WIDE - fabsf(near[i].right - aside), 0.0f);
    }
    return crowd;
}

int _pc_choose_asides(const PC_WORLD *w, int index, float *asides)
{
    /* Of its lane, then the others to its right, then two to its left. */
    static const float lanes[_PC_ASIDES] = {0.0f, 1.0f, 2.0f, 3.0f, -1.5f, -3.0f};
    const PC_PERSON *p = &w->people.all[index];
    const float own = _pc_get_lane_aside(p);
    NEIGHBOR near[16];
    const int near_count = find_neighbors(w, index, near, 16);
    float costs[_PC_ASIDES], door_right = 0.0f;
    const float *door;
    PC_VEC2 at, way;
    int i, k;

    pc_get_walk_point(&w->people.map, p->walk, p->along, at, way);
    door = find_door(w, p, way);
    if (door != NULL) {
        door_right = (door[1] - at[1]) * way[0] - (door[0] - at[0]) * way[1];
    }
    for (i = 0; i < _PC_ASIDES; i++) {
        /* The last one: past a door, as far from it as the pavement goes. */
        const float line = i == 0 ? own
                           : door != NULL && i == _PC_ASIDES - 1
                               ? (door_right > 0.0f ? -FAR : FAR)
                               : (RIGHT + LANE * lanes[i]) * (float)p->way;
        const float aside =
            _pc_fit_aside(&w->people.map, p->walk, p->along, line);
        const float cost =
            get_crowd(near, near_count, aside) +
            SWERVE * fabsf(aside - own) +
            CHANGE * (fabsf(aside - p->aside) > 0.1f) +
            (door != NULL ? DOOR_WORTH *
                                fmaxf(DOOR - fabsf(door_right - aside), 0.0f)
                          : 0.0f);

        for (k = i; k > 0 && costs[k - 1] > cost; k--) { /* the best first */
            costs[k] = costs[k - 1];
            asides[k] = asides[k - 1];
        }
        costs[k] = cost;
        asides[k] = aside;
    }
    return _PC_ASIDES;
}

uint8_t _pc_get_pace(const PC_WORLD *w, int index)
{
    const PC_PERSON *p = &w->people.all[index];
    const float speed = pc_people[p->kind].walk_speed;
    NEIGHBOR near[16];
    const int count = find_neighbors(w, index, near, 16);
    PC_VEC2 at, way;
    float right, pace = speed;
    int i;

    pc_get_walk_point(&w->people.map, p->walk, p->along, at, way);
    right = (p->place[1] - at[1]) * way[0] - (p->place[0] - at[0]) * way[1];
    for (i = 0; i < count; i++) {
        if (near[i].ahead > 0.0f && near[i].ahead < CLOSE &&
            near[i].pace > 2.0f && fabsf(near[i].right - right) < WIDE) {
            pace = fminf(pace, near[i].pace * 0.9f);
        }
    }
    /* Never in each other's way for good. */
    return pace < speed ? (uint8_t)fmaxf(pace, speed * 0.5f) : 0;
}

/*
 * Pixels from the place to the nearest other who stands, or is going to, or
 * less if it is before a pizzeria's door.
 */
static float get_nearest(const PC_WORLD *w, int index, const PC_VEC2 place)
{
    float nearest = WIDE;
    int i;

    for (i = 0; i < w->stops.base_count; i++) {
        const float *door = w->stops.bases[i].door;

        nearest = fminf(nearest, hypotf(door[0] - place[0],
                                        door[1] - place[1]) + WIDE - DOOR);
    }
    for (i = 0; i < PC_MAX_PEOPLE; i++) {
        const PC_PERSON *q = &w->people.all[i];
        PC_VEC2 at, way;

        if (!q->alive || i == index ||
            (q->state != PC_PERSON_WAITING && q->state != PC_PERSON_STANDING) ||
            fabsf(q->place[0] - place[0]) > FAR ||
            fabsf(q->place[1] - place[1]) > FAR) {
            continue;
        }
        pc_get_walk_point(&w->people.map, q->walk, q->along, at, way);
        nearest = fminf(nearest, hypotf(at[0] - way[1] * q->aside - place[0],
                                        at[1] + way[0] * q->aside - place[1]));
    }
    return nearest;
}

/* The best place found to stand on. */
typedef struct STAND {
    int walk;
    float along, aside, nearest;
} STAND;

/*
 * Looks at a walk's, from so far along it on, in the direction of way. True if
 * one is clear of everybody and of the corner.
 */
static bool find_stand(const PC_WORLD *w, const _PC_MOVERS *movers, int index,
                       int walk, float from, int way, const float *corner,
                       STAND *best)
{
    const PC_WALK_MAP *map = &w->people.map;
    /* Across a road there is only the median to stand on. */
    const int rows = map->walks[walk].crossing >= 0 ? 1 : ROWS;
    const PC_PERSON *p = &w->people.all[index];
    int row, i;

    for (row = 0; row < rows; row++) {
        const float along = from + (float)(way * row) * WIDE;
        float last = INFINITY, left, right;

        if (along < 0.0f || along > map->walks[walk].length) {
            break;
        }
        left = _pc_fit_aside(map, walk, along, -FAR);
        right = _pc_fit_aside(map, walk, along, FAR);
        for (i = 0; i < PLACES; i++) { /* off the curb first, and the middle */
            const float aside =
                right > -left ? fmaxf(right - (float)i * WIDE / 2.0f, left)
                              : fminf(left + (float)i * WIDE / 2.0f, right);
            PC_VEC2 at, to;
            float nearest;

            if (aside == last) {
                continue;
            }
            last = aside;
            pc_get_walk_point(map, walk, along, at, to);
            at[0] -= to[1] * aside;
            at[1] += to[0] * aside;
            nearest = get_nearest(w, index, at);
            if (corner != NULL && map->walks[walk].crossing < 0) {
                /* All pass there. */
                nearest = fminf(nearest, hypotf(at[0] - corner[0],
                                                at[1] - corner[1]));
            }
            if (nearest > best->nearest + 0.1f &&
                _pc_is_free(w, movers, p, at)) {
                *best = (STAND){walk, along, aside, nearest};
                if (nearest >= WIDE - 0.1f) {
                    return true;
                }
            }
        }
    }
    return false;
}

void _pc_choose_stand(const PC_WORLD *w, const _PC_MOVERS *movers, int index,
                      PC_PERSON *p)
{
    const PC_WALK_MAP *map = &w->people.map;
    const bool waits = p->state == PC_PERSON_WAITING;
    /* Of the one it waits at, or has just passed. */
    const int corner = map->walks[p->walk].ends[(p->way > 0) == waits ? 1 : 0];
    const float *at =
        corner == (int)PC_NO_CORNER ? NULL : map->corners[corner].at;
    STAND best = {p->walk, p->along, p->aside, -1.0f};
    int i;

    if (!find_stand(w, movers, index, p->walk, p->along, waits ? -p->way : p->way,
                    at, &best) &&
        waits) {
        /* The other pavements that end there. */
        for (i = 0; i < map->corners[corner].count; i++) {
            const int walk = map->corners[corner].walks[i];
            const bool first = map->walks[walk].ends[0] == corner;

            if (walk != p->walk && map->walks[walk].crossing < 0 &&
                find_stand(w, movers, index, walk,
                           first ? 0.0f : map->walks[walk].length,
                           first ? 1 : -1, at, &best)) {
                break;
            }
        }
    }
    if (best.walk != p->walk) { /* it still goes to the same corner */
        p->way = map->walks[best.walk].ends[0] == corner ? -1 : 1;
        p->walk = (uint16_t)best.walk;
    }
    p->along = best.along;
    p->aside = best.aside;
}
