/* The bathers in the water. */
#include <math.h>

#include "people_internal.h"

#define STEPS_PER_S 120
#define CRAWL 16.0f     /* px/s: DESIGN.md's */
#define ESCAPE 24.0f    /* and from what comes */
#define DRIFT 3.0f      /* the same in a ring */
#define DRIFT_AWAY 8.0f
#define BODY 16.0f      /* px ahead that have to be water, to swim on, */
#define WADE 6.0f       /* and to the shore: less, and they stand up */
#define LAP 45          /* px along the beach, */
#define MORE_LAP 100    /* and how many more at most */
#define LAP_STEPS (14 * STEPS_PER_S)
#define ARRIVED 10.0f   /* px */
#define GIVE_UP 60      /* steps without a way on */

float _pc_get_swim_speed(const PC_PERSON *p, bool flees)
{
    return p->kind == PC_PERSON_SWIMMER ? (flees ? DRIFT_AWAY : DRIFT)
           : flees                      ? ESCAPE
                                        : CRAWL;
}

static void tread(PC_PERSON *p)
{
    _pc_set_person_move(p, PC_MOVE_TREAD);
    p->errand = PC_ERRAND_STAY;
    p->steps = 0;
    p->left = (uint16_t)(3 * STEPS_PER_S +
                         _pc_get_random(&p->random) % (4 * STEPS_PER_S));
}

void _pc_start_swim(PC_WORLD *w, PC_PERSON *p)
{
    _pc_set_person_state(w, p, PC_PERSON_SWIMMING);
    p->laps = (uint8_t)(2 + _pc_get_random(&p->random) % 3);
    tread(p);
}

/* Along the beach, before its towel. */
static void start_lap(const PC_WORLD *w, PC_PERSON *p)
{
    const uint32_t chance = _pc_get_random(&p->random);
    const float along = (float)(LAP + (int)(chance / 2 % MORE_LAP)) *
                        (chance % 2 == 0 ? 1.0f : -1.0f);

    p->laps--;
    p->errand = PC_ERRAND_SWIM;
    p->steps = 0;
    p->left = LAP_STEPS;
    p->round = 0;
    p->blocked = 0;
    _pc_set_goal(w, p, 1.0f, along);
}

void _pc_swim(PC_WORLD *w, const _PC_MOVERS *movers, int index, float dt)
{
    PC_PERSON *p = &w->people.all[index];
    const bool home = p->errand == PC_ERRAND_HOME;
    const float angle = p->heading / _PC_DEGREES;
    const PC_VEC2 head = {p->place[0] + cosf(angle) * WADE,
                          p->place[1] + sinf(angle) * WADE};

    if (p->errand == PC_ERRAND_STAY) {
        if (p->steps < p->left) {
            return;
        }
        if (p->laps == 0) {
            _pc_send_bather(w, p, PC_ERRAND_HOME);
        } else {
            start_lap(w, p);
        }
        return;
    }
    if (home &&
        (!_pc_is_afloat(w, p->place) || !_pc_is_afloat(w, head))) {
        _pc_set_person_state(w, p, PC_PERSON_ROAMING); /* it can stand */
        return;
    }
    if (!home && (p->steps >= p->left || p->blocked >= GIVE_UP ||
                  hypotf(p->goal[0] - p->place[0],
                         p->goal[1] - p->place[1]) < ARRIVED)) {
        tread(p);
        return;
    }
    _pc_set_person_move(p, _pc_go_to_goal(w, movers, index,
                                          _pc_get_swim_speed(p, false),
                                          home ? 0.0f : BODY, dt)
                               ? PC_MOVE_CRAWL
                               : PC_MOVE_TREAD);
}
