/* Tumbling and getting up. */
#include <math.h>

#include "pc/timestep.h"

#include "people_internal.h"

bool _pc_get_move_speed(const PC_PERSON *p, float *speed)
{
    const PC_MOVE_FRAMES *m = &pc_person_moves[p->move];
    float t = (float)p->steps * (float)(PC_STEP_MS / 1000.0);
    int i;

    for (i = 0; i < m->count; i++) {
        if (t < m->seconds[i]) {
            *speed = m->travel[i] / m->seconds[i];
            return true;
        }
        t -= m->seconds[i];
    }
    *speed = 0.0f;

    return false;
}

void _pc_fell_person(PC_WORLD *w, PC_PERSON *p, const _PC_MOVER *by,
                     const PC_VEC2 push)
{
    /* Its nearer flank: thrown straight ahead, it would only push p on. */
    const float along = fmaxf(by->speed, 1.0f); /* it may only be turning */
    const float x = -by->velocity[1] / along;
    const float y = by->velocity[0] / along;
    const float side = (p->place[0] - by->shape->center[0]) * x +
                                   (p->place[1] - by->shape->center[1]) * y <
                               0.0f
                           ? -1.0f
                           : 1.0f;
    const float dx = push[0] + side * x, dy = push[1] + side * y;
    const float length = hypotf(dx, dy);

    p->threat = by->ref;
    p->wary = 0;
    p->pushed[0] = length > 0.1f ? dx / length : push[0];
    p->pushed[1] = length > 0.1f ? dy / length : push[1];
    _pc_set_person_state(w, p, PC_PERSON_FALLEN);
    p->distance = 0.0f;
    _pc_turn_person(p, atan2f(p->pushed[1], p->pushed[0]) * _PC_DEGREES,
                    360.0f);
}

void _pc_knock_down(PC_WORLD *w, int index, const _PC_MOVER *by,
                    const PC_VEC2 push, float speed)
{
    PC_PEOPLE *people = &w->people;

    _pc_fell_person(w, &people->all[index], by, push);
    if (people->bump_count < PC_MAX_BUMPS) {
        const int i = people->bump_count++;

        people->bumps[i].person = (int16_t)index;
        people->bumps[i].by = by->ref;
        people->bumps[i].speed = speed;
    }
}

void _pc_step_fallen(PC_WORLD *w, const _PC_MOVERS *movers, PC_PERSON *p,
                     float dt)
{
    float speed;

    if (_pc_get_move_speed(p, &speed)) {
        const PC_VEC2 to = {p->place[0] + p->pushed[0] * speed * dt,
                            p->place[1] + p->pushed[1] * speed * dt};

        if (speed > 0.0f && (_pc_is_free(w, movers, p, to) ||
                             !_pc_is_free(w, movers, p, p->place))) {
            _pc_advance_person(p, p->pushed, speed * dt);
        }
    } else if (p->state == PC_PERSON_FALLEN) {
        _pc_set_person_state(w, p, PC_PERSON_RISING);
    } else {
        _pc_set_person_state(w, p, PC_PERSON_FLEEING);
        p->wary = 0; /* from whoever hit it */
    }
}
