/*
 * The bathers on the sand: lying on their towels, and walking to the water,
 * along it and back. In the water they are people_swim.c's.
 */
#include <math.h>

#include "people_internal.h"

#define STEPS_PER_S 120
#define THERE 2.5f      /* px from the towel's middle: they are on it, */
#define MOVED 6.0f      /* and so many are off it */
#define NEARLY 24.0f    /* px from where they go: they run no nearer */
#define TURN 360.0f     /* degrees/s, on the towel */
#define GIVE_UP 60      /* steps without a way on: it goes elsewhere */
#define HULL 25.0f      /* px from its place to a hull: it does not stay there */
#define OUTING (40 * STEPS_PER_S) /* steps at most to get anywhere */
#define LEAST_STROLL 50 /* px along the beach, */
#define MORE_STROLL 110 /* and how many more at most */

/* From least to least + more seconds, in steps. */
static uint16_t choose_steps(PC_PERSON *p, int least, int more)
{
    return (uint16_t)(least * STEPS_PER_S +
                      (int)(_pc_get_random(&p->random) %
                            (uint32_t)(more * STEPS_PER_S)));
}

static void set_pose(PC_PERSON *p, PC_PERSON_MOVE move, int steps)
{
    _pc_set_person_move(p, move);
    p->steps = 0;
    p->left = (uint16_t)steps;
}

void _pc_set_goal(const PC_WORLD *w, PC_PERSON *p, float out, float along)
{
    const PC_BEACH_SPOT *s = &w->people.beach.spots[p->spot];

    p->goal[0] = s->at[0] + s->way[0] * s->out * out - s->way[1] * along;
    p->goal[1] = s->at[1] + s->way[1] * s->out * out + s->way[0] * along;
}

void _pc_send_bather(PC_WORLD *w, PC_PERSON *p, PC_ERRAND errand)
{
    float along = 0.0f, out = 0.0f;

    if (errand == PC_ERRAND_SWIM) {
        out = 1.0f;
    } else if (errand == PC_ERRAND_STROLL) {
        const uint32_t chance = _pc_get_random(&p->random);

        along = (float)(LEAST_STROLL + (int)(chance / 2 % MORE_STROLL)) *
                (chance % 2 == 0 ? 1.0f : -1.0f);
    }
    _pc_set_person_state(w, p,
                         _pc_is_afloat(w, p->place) ? PC_PERSON_SWIMMING
                                                    : PC_PERSON_ROAMING);
    p->errand = (uint8_t)errand;
    p->left = OUTING;
    p->round = 0;
    p->blocked = 0;
    _pc_set_goal(w, p, out, along);
}

void _pc_lay_bather(PC_WORLD *w, PC_PERSON *p)
{
    _pc_set_person_state(w, p, PC_PERSON_SUNNING);
    if (p->kind == PC_PERSON_SWIMMER) { /* his ring is on: he stands */
        set_pose(p, PC_MOVE_STAND, choose_steps(p, 1, 9));
        return;
    }
    set_pose(p, _pc_get_random(&p->random) % 2 == 0 ? PC_MOVE_LIE
                                                    : PC_MOVE_PRONE,
             choose_steps(p, 2, 30));
}

void _pc_sit_up(PC_PERSON *p)
{
    if (p->move == PC_MOVE_LIE || p->move == PC_MOVE_PRONE) {
        p->way = 1;
        set_pose(p, PC_MOVE_SIT, choose_steps(p, 2, 3));
    }
}

/* Down to the towel (way 1) or up from it (-1), one picture after another. */
static void change_pose(PC_WORLD *w, const _PC_MOVERS *movers, PC_PERSON *p)
{
    const bool down = p->way > 0;
    uint32_t chance;

    switch (p->move) {
    case PC_MOVE_RISE:
        set_pose(p, down ? PC_MOVE_HUNCH : PC_MOVE_STAND, 48);
        break;
    case PC_MOVE_HUNCH:
        set_pose(p, down ? PC_MOVE_SIT : PC_MOVE_RISE, down ? 48 : 18);
        break;
    case PC_MOVE_SIT:
        if (down) {
            chance = _pc_get_random(&p->random);
            set_pose(p, chance % 2 == 0 ? PC_MOVE_LIE : PC_MOVE_PRONE,
                     choose_steps(p, 10, 25));
        } else {
            set_pose(p, PC_MOVE_HUNCH, 48);
        }
        break;
    case PC_MOVE_LIE:
    case PC_MOVE_PRONE:
        chance = _pc_get_random(&p->random);
        p->way = chance % 3 == 0 ? 1 : -1; /* one in three only turns over */
        set_pose(p, PC_MOVE_SIT, choose_steps(p, 2, 6));
        break;
    default: /* it stands */
        if (down && p->kind != PC_PERSON_SWIMMER &&
            _pc_is_free(w, movers, p, p->place)) {
            set_pose(p, PC_MOVE_RISE, 18);
            break;
        }
        p->way = -1;
        chance = _pc_get_random(&p->random);
        _pc_send_bather(w, p, chance % 3 == 0 ? PC_ERRAND_STROLL
                                              : PC_ERRAND_SWIM);
        break;
    }
}

/* True if a vehicle stands at p's place, or almost. */
static bool is_place_lost(const PC_WORLD *w, const _PC_MOVERS *movers,
                          const PC_PERSON *p)
{
    PC_VEC2 push;
    float depth;

    return _pc_find_overlap(movers, w->people.beach.spots[p->spot].at, HULL,
                            INFINITY, push, &depth) != NULL;
}

static void lie(PC_WORLD *w, const _PC_MOVERS *movers, PC_PERSON *p, float dt)
{
    const PC_BEACH_SPOT *s = &w->people.beach.spots[p->spot];

    if (p->move == PC_MOVE_STAND && is_place_lost(w, movers, p)) {
        _pc_send_bather(w, p, PC_ERRAND_SWIM); /* not nose to nose with it */
        return;
    }

    if (hypotf(s->at[0] - p->place[0], s->at[1] - p->place[1]) > MOVED) {
        _pc_send_bather(w, p, PC_ERRAND_HOME); /* something pushed it */
        return;
    }
    _pc_turn_person(p, s->heading, TURN * dt);
    if (p->steps >= p->left) {
        change_pose(w, movers, p);
    }
}

static void roam(PC_WORLD *w, const _PC_MOVERS *movers, int index, float dt)
{
    PC_PERSON *p = &w->people.all[index];
    const PC_PERSON_LOOK *look = &pc_people[p->kind];
    const float left =
        hypotf(p->goal[0] - p->place[0], p->goal[1] - p->place[1]);
    /* random does not change on the way. */
    const bool runs = p->errand == PC_ERRAND_SWIM &&
                      (p->random >> 16) % 3 == 0 && left > NEARLY;

    if (p->errand == PC_ERRAND_HOME && left < THERE) {
        _pc_set_person_state(w, p, PC_PERSON_SUNNING);
        p->way = 1;
        set_pose(p, PC_MOVE_STAND, p->kind == PC_PERSON_SWIMMER
                                       ? (int)choose_steps(p, 3, 9)
                                       : STEPS_PER_S / 2);
        return;
    }
    if (p->errand == PC_ERRAND_SWIM && _pc_is_afloat(w, p->place)) {
        _pc_start_swim(w, p);
        return;
    }
    if (p->errand == PC_ERRAND_HOME &&
        (p->blocked >= GIVE_UP ||
         (left < 2.0f * HULL && is_place_lost(w, movers, p)))) {
        _pc_send_bather(w, p, PC_ERRAND_SWIM);
        return;
    }
    if (p->steps >= p->left || p->blocked >= GIVE_UP ||
        (p->errand == PC_ERRAND_STROLL && left < NEARLY)) {
        _pc_send_bather(w, p, PC_ERRAND_HOME);
        return;
    }
    if (!_pc_go_to_goal(w, movers, index,
                        runs ? look->run_speed : look->walk_speed, 0.0f, dt)) {
        _pc_set_person_move(p, PC_MOVE_STAND);
    } else {
        _pc_set_person_move(p, runs ? PC_MOVE_RUN : PC_MOVE_WALK);
    }
}

void _pc_step_bather(PC_WORLD *w, const _PC_MOVERS *movers, int index,
                     float dt)
{
    PC_PERSON *p = &w->people.all[index];

    if (p->state == PC_PERSON_SUNNING) {
        lie(w, movers, p, dt);
    } else if (p->state == PC_PERSON_ROAMING) {
        roam(w, movers, index, dt);
    } else {
        _pc_swim(w, movers, index, dt);
    }
}
