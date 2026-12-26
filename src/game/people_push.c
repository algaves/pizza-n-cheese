/* Nobody inside a vehicle, whatever else happened in the step. */
#include <math.h>

#include "pc/terrain.h"

#include "people_internal.h"

#define SLACK 0.05f    /* pixels: rounding must not leave them inside */
#define PASSES 6       /* one mover may push p into another */
#define KNOCK 20.0f    /* pixels/s: a slower hull only shoves */
#define STILL 2.0f     /* and one that stands does not even scare */
#define PLACES 16      /* around the hull, when there is something in the way */
#define RING 6.0f      /* pixels from one ring of them to the next */
#define NEAR_RINGS 3   /* free of everything, */
#define RINGS 16       /* and of vehicles alone, if there is no such place */
#define DROP 2.0f      /* pixels: lower than the pavement is off a wall */
#define SITTING 9.0f   /* pixels: the circle of who sits, */
#define STRETCHED 17.0f /* and of who lies or swims: all of the body */
#define GRAZE 1.0f     /* pixels that they may be into what stands */

/* The circle's shortest way out of the shape; false if it is not in it. */
static bool find_exit(const PC_POLYGON *shape, const PC_VEC2 at, float radius,
                      PC_VEC2 push, float *depth)
{
    float inside = -INFINITY, nearest = INFINITY;
    PC_VEC2 out = {0.0f, 0.0f};
    int i;

    for (i = 0; i < shape->count; i++) {
        const int k = (i + 1) % shape->count;
        const float ex = shape->x[k] - shape->x[i];
        const float ey = shape->y[k] - shape->y[i];
        const float length = hypotf(ex, ey);
        const float px = at[0] - shape->x[i], py = at[1] - shape->y[i];
        const float t =
            fminf(fmaxf((px * ex + py * ey) / (length * length), 0.0f), 1.0f);
        const float qx = px - ex * t, qy = py - ey * t;
        const float away = hypotf(qx, qy);
        float nx = ey / length, ny = -ex / length, past;

        if (nx * (shape->center[0] - shape->x[i]) +
                ny * (shape->center[1] - shape->y[i]) >
            0.0f) {
            nx = -nx;
            ny = -ny;
        }
        past = px * nx + py * ny;
        if (past >= radius) {
            return false;
        }
        if (past > inside) { /* the face it is least behind */
            inside = past;
            push[0] = nx;
            push[1] = ny;
        }
        if (away < nearest) {
            nearest = away;
            out[0] = qx;
            out[1] = qy;
        }
    }
    if (inside > 0.0f && nearest > 0.0f) { /* its middle is out: a corner? */
        push[0] = out[0] / nearest;
        push[1] = out[1] / nearest;
        inside = nearest;
    }
    *depth = radius - inside;

    return *depth > 0.0f;
}

const _PC_MOVER *_pc_find_overlap(const _PC_MOVERS *movers,
                                  const PC_VEC2 place, float radius,
                                  float fastest, PC_VEC2 push, float *depth)
{
    int i;

    for (i = 0; i < movers->count; i++) {
        const _PC_MOVER *m = &movers->all[i];
        const float reach = m->reach + radius;

        if (m->speed <= fastest &&
            fabsf(place[0] - m->shape->center[0]) < reach &&
            fabsf(place[1] - m->shape->center[1]) < reach &&
            find_exit(m->shape, place, radius, push, depth)) {
            return m;
        }
    }
    return NULL;
}

float _pc_get_person_radius(const PC_PERSON *p)
{
    switch (p->move) {
    case PC_MOVE_LIE:
    case PC_MOVE_PRONE:
    case PC_MOVE_CRAWL:
        return STRETCHED;
    case PC_MOVE_HUNCH:
    case PC_MOVE_SIT:
        return SITTING;
    default:
        return pc_people[p->kind].radius;
    }
}

bool _pc_is_free(const PC_WORLD *w, const _PC_MOVERS *movers,
                 const PC_PERSON *p, const PC_VEC2 place)
{
    const float radius = _pc_get_person_radius(p);
    const PC_TERRAIN_MAP map = pc_get_world_map(w);
    const PC_TERRAIN_TYPE ground = pc_get_terrain_at(&map, place[0], place[1]);
    PC_HIT_REF near;
    PC_VEC2 push;
    float depth;

    return (pc_is_bather(p)
                ? _pc_is_beach(w, p->place, place)
                : ground != PC_TERRAIN_SEA && ground != PC_TERRAIN_WATER &&
                      pc_get_height(&w->heights, place[0], place[1]) >
                          -DROP) &&
           _pc_find_overlap(movers, place, radius, INFINITY, push, &depth) ==
               NULL &&
           _pc_find_obstacles(w, place, radius - GRAZE, &near, 1) == 0;
}

/* The place around the hull nearest to p, on one ring; false if none is free. */
static bool find_place(const PC_WORLD *w, const _PC_MOVERS *movers,
                       const PC_PERSON *p, const _PC_MOVER *m, float away,
                       bool among_all, PC_VEC2 out)
{
    const PC_POLYGON *s = m->shape;
    const float radius = _pc_get_person_radius(p);
    float nearest = INFINITY;
    int i, k;

    for (i = 0; i < PLACES; i++) {
        const float angle = (float)i * 360.0f / PLACES / _PC_DEGREES;
        const float dx = cosf(angle), dy = sinf(angle);
        float far = 0.0f, distance, depth;
        PC_VEC2 at, push;

        /* The hull reaches no farther that way than its farthest corner. */
        for (k = 0; k < s->count; k++) {
            far = fmaxf(far, (s->x[k] - s->center[0]) * dx +
                                 (s->y[k] - s->center[1]) * dy);
        }
        at[0] = s->center[0] + dx * (far + radius + SLACK + away);
        at[1] = s->center[1] + dy * (far + radius + SLACK + away);
        distance = hypotf(at[0] - p->place[0], at[1] - p->place[1]);
        if (distance < nearest &&
            (among_all ? _pc_is_free(w, movers, p, at)
                       : _pc_find_overlap(movers, at, radius, INFINITY, push,
                                          &depth) == NULL)) {
            nearest = distance;
            out[0] = at[0];
            out[1] = at[1];
        }
    }
    return nearest < INFINITY;
}

/* Pushed into a wall, or between two vehicles: somewhere beside them. */
static void settle(PC_WORLD *w, const _PC_MOVERS *movers, PC_PERSON *p,
                   const _PC_MOVER *m)
{
    PC_VEC2 at = {0.0f, 0.0f}, push; /* GCC at -O2 cannot tell it is set */
    float depth;
    int i;

    for (i = 0; i < NEAR_RINGS; i++) {
        if (find_place(w, movers, p, m, (float)i * RING, true, at)) {
            p->place[0] = at[0];
            p->place[1] = at[1];
            return;
        }
    }
    w->crowded++; /* the vehicle wins, then, not the wall */
    for (i = 0; i < RINGS && _pc_find_overlap(movers, p->place,
                                              _pc_get_person_radius(p),
                                              INFINITY, push, &depth);
         i++) {
        if (find_place(w, movers, p, m, (float)i * RING, false, at)) {
            p->place[0] = at[0];
            p->place[1] = at[1];
        }
    }
}

/* What being pushed does to p: a fall, a fright, or nothing. */
static void react(PC_WORLD *w, int index, const _PC_MOVER *m,
                  const PC_VEC2 push)
{
    PC_PERSON *p = &w->people.all[index];
    const float x = p->place[0] - m->shape->center[0];
    const float y = p->place[1] - m->shape->center[1];
    /* Of the hull there, toward p: whoever runs into a parked car is well. */
    const float speed = (m->velocity[0] - m->spin * y) * push[0] +
                        (m->velocity[1] + m->spin * x) * push[1];

    if (p->state == PC_PERSON_FALLEN) {
        return; /* once is enough: it ends, and p gets away */
    }
    if (speed >= KNOCK &&
        !(pc_is_bather(p) && _pc_is_afloat(w, p->place))) {
        _pc_knock_down(w, index, m, push, speed);
    } else if (speed > STILL && p->state != PC_PERSON_LEAPING &&
               p->state != PC_PERSON_RISING) {
        p->threat = m->ref;
        p->wary = 0;
        if (p->state != PC_PERSON_FLEEING) {
            _pc_set_person_state(w, p, PC_PERSON_FLEEING);
            _pc_turn_person(p, atan2f(push[1], push[0]) * _PC_DEGREES, 360.0f);
        }
    }
}

void _pc_push_people(PC_WORLD *w, const _PC_MOVERS *land,
                     const _PC_MOVERS *beach)
{
    int i, pass;

    for (i = 0; i < PC_MAX_PEOPLE; i++) {
        PC_PERSON *p = &w->people.all[i];
        const _PC_MOVERS *movers = pc_is_bather(p) ? beach : land;
        const _PC_MOVER *last = NULL;

        for (pass = 0; p->alive && pass < PASSES; pass++) {
            PC_VEC2 push;
            float depth;
            const _PC_MOVER *m =
                _pc_find_overlap(movers, p->place, _pc_get_person_radius(p),
                                 INFINITY, push, &depth);

            if (m == NULL) {
                break;
            }
            last = m;
            p->place[0] += push[0] * (depth + SLACK);
            p->place[1] += push[1] * (depth + SLACK);
            react(w, i, m, push);
        }
        if (last != NULL && !_pc_is_free(w, movers, p, p->place)) {
            settle(w, movers, p, last);
        }
    }
}
