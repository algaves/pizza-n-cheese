/* How the bathers find their way round what is on the beach. */
#include <math.h>

#include "people_internal.h"

#define AIM_STEPS 4     /* they choose their way anew */
#define PROBE 9.0f      /* px ahead that must be free */
#define WAYS 12         /* to try, 30 degrees from each other */
#define TURN 540.0f     /* degrees/s on foot, */
#define SWIM_TURN 130.0f /* and swimming */
#define OFF_TOWELS 16.0f /* px from the middle of another's, */
#define APART 9.0f      /* and from himself, */
#define SWIM_APART 22.0f /* if both swim: half of each one's length */
#define LOST 160.0f     /* px that one looks for a beach, when off it */

/* True if going there brings p nearer to another bather, or on his towel. */
static bool is_taken(const PC_WORLD *w, int index, const PC_VEC2 at)
{
    const PC_PERSON *p = &w->people.all[index];
    const bool swims = p->state == PC_PERSON_SWIMMING;
    int i, k;

    for (i = 0; i < PC_MAX_PEOPLE; i++) {
        const PC_PERSON *q = &w->people.all[i];

        if (!q->alive || i == index || !pc_is_bather(q)) {
            continue;
        }
        for (k = 0; k < 2; k++) {
            const float *his =
                k == 0 ? w->people.beach.spots[q->spot].at : q->place;
            const float away = hypotf(his[0] - at[0], his[1] - at[1]);

            if (away < (k == 0                                  ? OFF_TOWELS
                        : swims && q->state == PC_PERSON_SWIMMING ? SWIM_APART
                                                                  : APART) &&
                away < hypotf(his[0] - p->place[0], his[1] - p->place[1])) {
                return true;
            }
        }
    }
    return false;
}

/* True if p can go so far along an angle; water of them ahead must be water. */
static bool is_step_open(const PC_WORLD *w, const _PC_MOVERS *movers, int index,
                    float angle, float distance, float water)
{
    const PC_PERSON *p = &w->people.all[index];
    const float c = cosf(angle / _PC_DEGREES), s = sinf(angle / _PC_DEGREES);
    const PC_VEC2 at = {p->place[0] + c * distance,
                        p->place[1] + s * distance};
    const PC_VEC2 far = {p->place[0] + c * water, p->place[1] + s * water};

    return _pc_is_free(w, movers, p, at) && !is_taken(w, index, at) &&
           (water <= 0.0f || _pc_is_afloat(w, far));
}

/* The same just ahead too: past a towel's edge there may be room again. */
static bool is_open(const PC_WORLD *w, const _PC_MOVERS *movers, int index,
                    float angle, float water)
{
    return is_step_open(w, movers, index, angle, PROBE, water) &&
           is_step_open(w, movers, index, angle, 1.0f, 0.0f);
}

/*
 * The way to an angle, or round what is there: on the side already chosen
 * before the other, or it would go to and fro before anything wide. False if
 * there is none.
 */
static bool find_way(PC_WORLD *w, const _PC_MOVERS *movers, int index,
                     float angle, float water, float *way)
{
    PC_PERSON *p = &w->people.all[index];
    int i;

    for (i = 0; i < WAYS; i++) {
        int side = i % 2 == index % 2 ? 1 : -1, turns = (i + 1) / 2;

        if (p->round != 0 && i > 0) { /* all of one side, then the other */
            side = i <= WAYS / 2 ? p->round : -p->round;
            turns = i <= WAYS / 2 ? i : i - WAYS / 2;
        }
        *way = angle + (float)(side * turns) * 30.0f;
        if (is_open(w, movers, index, *way, water)) {
            p->round = (int8_t)(i == 0 ? 0 : side);
            return true;
        }
    }
    return false;
}

/* The way to the nearest beach, for one who was pushed off it. */
static bool find_beach(const PC_WORLD *w, const PC_PERSON *p, PC_VEC2 way)
{
    float r;
    int i;

    for (r = 4.0f; r < LOST; r += 4.0f) {
        for (i = 0; i < 24; i++) {
            const float angle = (float)i * 15.0f / _PC_DEGREES;
            const PC_VEC2 at = {p->place[0] + cosf(angle) * r,
                                p->place[1] + sinf(angle) * r};

            /* From its towel's: no ramp. */
            if (_pc_is_beach(w, w->people.beach.spots[p->spot].at, at)) {
                way[0] = cosf(angle);
                way[1] = sinf(angle);
                return true;
            }
        }
    }
    return false;
}

bool _pc_go_to_goal(PC_WORLD *w, const _PC_MOVERS *movers, int index,
                    float speed, float water, float dt)
{
    PC_PERSON *p = &w->people.all[index];
    const float turn = water > 0.0f || p->state == PC_PERSON_SWIMMING
                           ? SWIM_TURN
                           : TURN;
    const float angle = atan2f(p->goal[1] - p->place[1],
                               p->goal[0] - p->place[0]) * _PC_DEGREES;
    PC_VEC2 way, push, to;
    float depth, open;

    if (!_pc_is_beach(w, p->place, p->place)) {
        if (!find_beach(w, p, way)) {
            return false;
        }
        to[0] = p->place[0] + way[0] * speed * dt;
        to[1] = p->place[1] + way[1] * speed * dt;
        if (_pc_find_overlap(movers, to, _pc_get_person_radius(p), INFINITY,
                             push, &depth) != NULL) {
            return false;
        }
        _pc_turn_person(p, atan2f(way[1], way[0]) * _PC_DEGREES, 360.0f);
        _pc_advance_person(p, NULL, speed * dt);
        return true;
    }
    if (((uint32_t)index + w->traffic.step) % AIM_STEPS == 0 &&
        find_way(w, movers, index, angle, water, &open)) {
        _pc_turn_person(p, open, turn * dt * AIM_STEPS);
    }
    /* A whole pixel: on the edge of a cell less may not be, and more is. */
    if (!is_step_open(w, movers, index, p->heading, 1.0f, 0.0f)) {
        p->blocked += p->blocked < UINT8_MAX;
        return false;
    }
    p->blocked = 0;
    _pc_advance_person(p, NULL, speed * dt);

    return true;
}
