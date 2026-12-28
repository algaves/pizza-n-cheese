/*
 * Those who are too near each other make room, a little in each step: they
 * choose their ways (people_room.c), but on a corner or in a narrow place all
 * the ways may be the same. Who stands stays where it is, others go round it.
 */
#include <math.h>

#include "people_internal.h"

#define FEET 10.0f    /* px between two on foot, */
#define SWIMMERS 24.0f /* and in the water: a body is 34 long */
#define FORCE 14.0f   /* px/s at most: less than they walk */
#define ROUND 1.0f    /* and of that aside, to get past who is ahead */
#define DEAD_AHEAD 0.1f /* sine */
#define ON_WALK 0.5f    /* px off it, where it bends */

/* True if p can be moved: it goes somewhere, and nothing scares it. */
static bool is_going(const PC_PERSON *p)
{
    switch (p->state) {
    case PC_PERSON_WAITING:
    case PC_PERSON_STANDING:
        return p->move == PC_MOVE_WALK; /* not there yet */
    case PC_PERSON_WALKING:
    case PC_PERSON_CROSSING:
    case PC_PERSON_RETURNING:
    case PC_PERSON_ROAMING:
    case PC_PERSON_SWIMMING:
        return true;
    default:
        return false;
    }
}

/* Adds to push what q, away px off along dx, dy, does to p. */
static void add_push(const PC_PERSON *p, const PC_PERSON *q, float dx,
                     float dy, float away, float room, PC_VEC2 push)
{
    const float angle = p->heading / _PC_DEGREES;
    const float c = cosf(angle), s = sinf(angle);
    const float share = (is_going(q) ? 0.5f : 1.0f) * (room - away) / room;
    /* Two on one spot part as they face. */
    const float x = away > 0.01f ? -dx / away : -s;
    const float y = away > 0.01f ? -dy / away : c;
    /* Past who is ahead on the side where p is already, or to its right. */
    const float ahead = fmaxf(-(x * c + y * s), 0.0f) *
                        (y * c - x * s < -DEAD_AHEAD ? -ROUND : ROUND);

    push[0] += share * (x - s * ahead);
    push[1] += share * (y + c * ahead);
}

bool _pc_is_on_walk(const PC_WALK_MAP *map, const PC_PERSON *p,
                    const PC_VEC2 to)
{
    PC_VEC2 at, way;
    float along, right, off, before;

    if (pc_is_bather(p) || p->state == PC_PERSON_RETURNING) {
        return true;
    }
    /* Beside where it is, not beside where it is going: the walk bends. */
    pc_get_walk_point(map, p->walk, p->along, at, way);
    along = p->along + (to[0] - at[0]) * way[0] + (to[1] - at[1]) * way[1];
    along = fminf(fmaxf(along, 0.0f), map->walks[p->walk].length);
    pc_get_walk_point(map, p->walk, along, at, way);
    right = (to[1] - at[1]) * way[0] - (to[0] - at[0]) * way[1];
    right = _pc_fit_aside(map, p->walk, along, right);
    at[0] -= way[1] * right;
    at[1] += way[0] * right;
    off = hypotf(to[0] - at[0], to[1] - at[1]);
    before = hypotf(p->place[0] - at[0], p->place[1] - at[1]);

    return off < ON_WALK || off < before;
}

void _pc_part_people(PC_WORLD *w, const _PC_MOVERS *land,
                     const _PC_MOVERS *beach, float dt)
{
    PC_PEOPLE *people = &w->people;
    int i, k;

    for (i = 0; i < PC_MAX_PEOPLE; i++) {
        PC_PERSON *p = &people->all[i];
        const bool bather = pc_is_bather(p);
        const bool swims = p->state == PC_PERSON_SWIMMING;
        PC_VEC2 push = {0.0f, 0.0f}, to;
        float length;

        if (!p->alive || !is_going(p) ||
            (!bather && p->blocked >= _PC_BLOCKED)) { /* it goes through */
            continue;
        }
        for (k = 0; k <= PC_MAX_PEOPLE; k++) { /* the player on foot too */
            const PC_PERSON *q =
                k < PC_MAX_PEOPLE ? &people->all[k] : &w->walker.person;
            const float dx = q->place[0] - p->place[0];
            const float dy = q->place[1] - p->place[1];
            const float room =
                swims && q->state == PC_PERSON_SWIMMING ? SWIMMERS : FEET;

            if (q->alive && k != i && fabsf(dx) < room && fabsf(dy) < room &&
                pc_is_bather(q) == bather && hypotf(dx, dy) < room) {
                add_push(p, q, dx, dy, hypotf(dx, dy), room, push);
            }
        }
        length = hypotf(push[0], push[1]);
        if (length < 0.01f) {
            continue;
        }
        length = fminf(2.0f * length, 1.0f) * FORCE * dt / length;
        to[0] = p->place[0] + push[0] * length;
        to[1] = p->place[1] + push[1] * length;
        if (_pc_is_on_walk(&people->map, p, to) &&
            _pc_is_free(w, bather ? beach : land, p, to) &&
            (!swims || _pc_is_afloat(w, to))) {
            p->place[0] = to[0];
            p->place[1] = to[1];
        }
    }
}
