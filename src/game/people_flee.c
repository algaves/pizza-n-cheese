/* Running and leaping out of the way, and going back to the pavement. */
#include <math.h>

#include "people_internal.h"

#define PROBE 6.0f       /* pixels ahead that must be free: under a post's width */
#define PROBES 12        /* ways to try, 30 degrees from each other */
#define AIM_STEPS 4      /* they choose their way anew */
#define FARTHEST 20.0f   /* pixels: a wall as near makes them take the other side */
#define ACROSS 4.0f      /* pixels past the path's middle that change the side */
#define LEAP_AT 0.45f    /* seconds before the vehicle is there */
#define LEAP 18.0f       /* pixels that it takes them */
#define LEAP_REST 30     /* steps of running between two leaps */
#define ON_WALK 20.0f    /* pixels along its pavement that it runs for */
#define THERE 3.0f      /* pixels to where it ends */
#define NEAR_BY 150.0f   /* pixels: they run away from what scared them */
#define CREEPING 20.0f   /* pixels/s: they can outrun it */
#define SAFE 180         /* steps with nothing coming, */
#define LEAST_RUN 240    /* and in all */
#define HURRY 24.0f      /* pixels from the pavement: nearer, they walk */
#define COVERED 15.0f    /* pixels/s: a hull no faster stays on a place, */
#define BESIDE 3.0f      /* and pixels from it that are clear of it: more than
                            who walks there keeps to its right and off hulls */
#define LOST 960         /* steps after which walls do not stop them */

/* True if p could go so many pixels along an angle. */
static bool is_open(const PC_WORLD *w, const _PC_MOVERS *movers,
                    const PC_PERSON *p, float angle, float distance)
{
    const float c = cosf(angle / _PC_DEGREES), s = sinf(angle / _PC_DEGREES);
    float t;

    for (t = fminf(PROBE, distance);; t = fminf(t + PROBE, distance)) {
        const PC_VEC2 at = {p->place[0] + c * t, p->place[1] + s * t};

        if (!_pc_is_free(w, movers, p, at)) {
            return false;
        }
        if (t >= distance) {
            return true;
        }
    }
}

static bool swims(const PC_WORLD *w, const PC_PERSON *p)
{
    return pc_is_bather(p) && _pc_is_afloat(w, p->place);
}

/*
 * Turns p to angle, or to the first way that is open from there toward side:
 * always the same way round, so that it gets past a wall. False if none is.
 */
static bool steer(const PC_WORLD *w, const _PC_MOVERS *movers, PC_PERSON *p,
                  float angle, float side, float distance)
{
    int i;

    for (i = 0; i < PROBES; i++) {
        const float way = angle + side * (float)i * 360.0f / PROBES;

        if (is_open(w, movers, p, way, fminf(distance, PROBE))) {
            _pc_turn_person(p, way, 360.0f);
            return true;
        }
    }
    return false;
}

void _pc_scare_person(PC_WORLD *w, const _PC_MOVERS *movers, PC_PERSON *p,
                      const _PC_THREAT *threat)
{
    const bool fresh = p->state != PC_PERSON_FLEEING;
    int side = threat->side < 0.0f ? -1 : 1;
    float left; /* to go until it is out of the way */

    if (!fresh && fabsf(threat->side) < ACROSS && p->flee_side != 0) {
        side = p->flee_side;
    } else if (fresh && fabsf(threat->side) < ACROSS && threat->beside != 0) {
        /* Its nose swings to the curb and back: not into the road for that. */
        side = threat->beside;
    }
    left = fminf(fmaxf(threat->room - (float)side * threat->side, ACROSS),
                 FARTHEST);
    if (!is_open(w, movers, p, threat->heading + 90.0f * (float)side, left) &&
        is_open(w, movers, p, threat->heading - 90.0f * (float)side, left)) {
        side = -side;
    }
    p->flee_side = (int8_t)side;
    if (threat->seconds < LEAP_AT && fabsf(threat->side) < threat->room &&
        (fresh || p->steps >= LEAP_REST) && !swims(w, p) &&
        is_open(w, movers, p, threat->heading + 90.0f * (float)side, LEAP)) {
        _pc_set_person_state(w, p, PC_PERSON_LEAPING);
        _pc_turn_person(p, threat->heading + 90.0f * (float)side, 360.0f);
        return;
    }
    if (fresh) {
        _pc_set_person_state(w, p, PC_PERSON_FLEEING);
        p->steps = LEAP_REST; /* it has not leapt: it may */
    }
    if (fresh || p->steps % AIM_STEPS == 0) {
        /* Past a wall on the way of the vehicle, not toward it. */
        steer(w, movers, p, threat->heading + 90.0f * (float)side,
              (float)-side, PROBE);
    }
}

/*
 * The way to go on running along dx, dy: along its own pavement, back to it
 * if it has left it, and round the corners. Straight away from a vehicle on
 * the pavement is over the road, and all the way over it. False where the
 * pavement ends.
 */
static bool find_refuge(const PC_WALK_MAP *map, PC_PERSON *p, float dx,
                        float dy, float *angle)
{
    const PC_WALK *walk = &map->walks[p->walk];
    PC_VEC2 at, way, out;
    float best = -INFINITY;
    int corner, i;

    pc_get_walk_point(map, p->walk, p->along, at, way);
    p->along += (p->place[0] - at[0]) * way[0] + (p->place[1] - at[1]) * way[1];
    p->along = fminf(fmaxf(p->along, 0.0f), walk->length);
    p->way = way[0] * dx + way[1] * dy < 0.0f ? -1 : 1;
    corner = walk->ends[p->way > 0 ? 1 : 0];
    if ((p->way > 0 ? walk->length - p->along : p->along) < 1.0f &&
        corner != (int)PC_NO_CORNER) {
        const PC_CORNER *c = &map->corners[corner];
        const int from = p->walk;

        for (i = 0; i < c->count; i++) {
            const PC_WALK *next = &map->walks[c->walks[i]];
            const bool forward = next->ends[0] == corner;
            const float side = forward ? 1.0f : -1.0f;
            float straight;

            pc_get_walk_point(map, c->walks[i], forward ? 0.0f : next->length,
                              at, out);
            straight = side * (out[0] * dx + out[1] * dy);
            if (c->walks[i] != from && next->crossing < 0 && straight > best) {
                best = straight;
                _pc_start_walk(p, c->walks[i], forward ? 1 : -1,
                               forward ? 0.0f : next->length);
            }
        }
    }
    pc_get_walk_point(map, p->walk, p->along + (float)p->way * ON_WALK, at,
                      way);

    *angle = atan2f(at[1] - p->place[1], at[0] - p->place[0]) * _PC_DEGREES;

    return hypotf(at[0] - p->place[0], at[1] - p->place[1]) > THERE;
}

void _pc_flee(PC_WORLD *w, const _PC_MOVERS *movers, PC_PERSON *p, bool aimed,
              float dt)
{
    const bool afloat = swims(w, p);
    float angle = p->heading;
    bool trapped = false;
    int i;

    _pc_set_person_move(p, afloat ? PC_MOVE_CRAWL : PC_MOVE_RUN);

    if (!aimed && p->steps % AIM_STEPS == 0) {
        for (i = 0; i < movers->count; i++) {
            const _PC_MOVER *m = &movers->all[i];
            const float dx = p->place[0] - m->shape->center[0];
            const float dy = p->place[1] - m->shape->center[1];

            /* Not while it still comes: that way is along its path. */
            if (m->ref.type == p->threat.type &&
                m->ref.index == p->threat.index && hypotf(dx, dy) < NEAR_BY &&
                (m->speed < CREEPING ||
                 dx * m->velocity[0] + dy * m->velocity[1] < 0.0f)) {
                angle = atan2f(dy, dx) * _PC_DEGREES;
            }
        }
        if (!pc_is_bather(p)) {
            trapped = !find_refuge(&w->people.map, p, cosf(angle / _PC_DEGREES),
                                   sinf(angle / _PC_DEGREES), &angle);
        }
        steer(w, movers, p, angle, p->flee_side < 0 ? -1.0f : 1.0f, PROBE);
    }
    if (is_open(w, movers, p, p->heading, PROBE)) { /* else it is cornered */
        _pc_advance_person(p, NULL,
                           (afloat ? _pc_get_swim_speed(p, true)
                                   : pc_people[p->kind].run_speed) * dt);
    }
    if (trapped || (p->wary >= SAFE && p->steps >= LEAST_RUN)) {
        if (pc_is_bather(p)) {
            _pc_send_bather(w, p, PC_ERRAND_HOME);
        } else {
            _pc_start_return(w, p);
        }
    }
}

void _pc_step_leap(PC_WORLD *w, PC_PERSON *p, float dt)
{
    float speed;

    if (!_pc_get_move_speed(p, &speed)) {
        _pc_set_person_state(w, p, PC_PERSON_FLEEING);
        p->wary = 0;
    } else { /* all the way was open when it leapt */
        _pc_advance_person(p, NULL, speed * dt);
    }
}

void _pc_start_return(PC_WORLD *w, PC_PERSON *p)
{
    const PC_WALK_MAP *map = &w->people.map;
    const float radius = pc_people[p->kind].radius + BESIDE;
    _PC_MOVERS movers;
    float nearest = INFINITY;
    int i, k;

    _pc_find_movers(w, &movers);
    _pc_set_person_state(w, p, PC_PERSON_RETURNING);
    for (i = 0; i < map->walk_count; i++) {
        const PC_WALK *walk = &map->walks[i];
        const PC_VEC2 *points = &map->points[walk->first];
        float along = 0.0f;

        for (k = 0; walk->crossing < 0 && k < walk->count; k++) {
            const float dx = points[k][0] - p->place[0];
            const float dy = points[k][1] - p->place[1];
            PC_VEC2 push;
            float depth;

            along += k == 0 ? 0.0f
                            : hypotf(points[k][0] - points[k - 1][0],
                                     points[k][1] - points[k - 1][1]);
            if (dx * dx + dy * dy < nearest &&
                _pc_find_overlap(&movers, points[k], radius, COVERED, push,
                                 &depth) == NULL) {
                nearest = dx * dx + dy * dy;
                p->walk = p->next = (uint16_t)i;
                p->along = along;
            }
        }
    }
    p->aside = 0.0f;
    p->way = _pc_get_random(&p->random) % 2 == 0 ? 1 : -1;
}

void _pc_return_person(PC_WORLD *w, const _PC_MOVERS *movers, PC_PERSON *p,
                       float dt)
{
    const PC_PERSON_LOOK *look = &pc_people[p->kind];
    const float side = p->flee_side < 0 ? -1.0f : 1.0f;
    PC_VEC2 to, way;
    float dx, dy, left, angle;
    bool far;

    pc_get_walk_point(&w->people.map, p->walk, p->along, to, way);
    dx = to[0] - p->place[0];
    dy = to[1] - p->place[1];
    left = hypotf(dx, dy);
    /* If something stands on the very place, beside it will do. */
    if (left < 3.0f + (float)p->steps / 120.0f) {
        _pc_set_person_state(w, p, PC_PERSON_WALKING);
        return;
    }
    angle = atan2f(dy, dx) * _PC_DEGREES;
    if (p->steps >= LOST) {
        _pc_turn_person(p, angle, 360.0f);
    } else if (p->steps % AIM_STEPS == 1) {
        steer(w, movers, p, angle, side, left);
    }
    far = left > HURRY;
    _pc_set_person_move(p, far ? PC_MOVE_RUN : PC_MOVE_WALK);
    if (p->steps >= LOST ||
        is_open(w, movers, p, p->heading, fminf(left, PROBE))) {
        _pc_advance_person(p, NULL,
                           (far ? look->run_speed : look->walk_speed) * dt);
    }
}
