/* One step of the people, and what all their states share. */
#include <math.h>

#include "people_internal.h"

void _pc_set_person_move(PC_PERSON *p, PC_PERSON_MOVE move)
{
    if (p->move != move) {
        p->move = (uint8_t)move;
        p->distance = 0.0f;
    }
}

void _pc_set_person_state(PC_WORLD *w, PC_PERSON *p, PC_PERSON_STATE state)
{
    static const PC_PERSON_MOVE moves[] = {
        [PC_PERSON_WALKING] = PC_MOVE_WALK,
        [PC_PERSON_STANDING] = PC_MOVE_STAND,
        [PC_PERSON_WAITING] = PC_MOVE_STAND,
        [PC_PERSON_CROSSING] = PC_MOVE_WALK,
        [PC_PERSON_WARY] = PC_MOVE_LOOK,
        [PC_PERSON_FLEEING] = PC_MOVE_RUN,
        [PC_PERSON_LEAPING] = PC_MOVE_LEAP,
        [PC_PERSON_FALLEN] = PC_MOVE_TUMBLE,
        [PC_PERSON_RISING] = PC_MOVE_RISE,
        [PC_PERSON_RETURNING] = PC_MOVE_RUN,
        [PC_PERSON_SUNNING] = PC_MOVE_STAND,
        [PC_PERSON_ROAMING] = PC_MOVE_WALK,
        [PC_PERSON_SWIMMING] = PC_MOVE_TREAD};
    const int crossing = w->people.map.walks[p->walk].crossing;

    if (p->state == PC_PERSON_CROSSING && state != PC_PERSON_CROSSING) {
        _pc_leave_crossing(w, crossing);
    }
    if (p->state != PC_PERSON_CROSSING && state == PC_PERSON_CROSSING) {
        _pc_enter_crossing(w, crossing);
    }
    p->state = (uint8_t)state;
    p->steps = 0;
    _pc_set_person_move(p, moves[state]);
}

/* From 0 to 360. */
static float wrap(float angle)
{
    angle = fmodf(angle, 360.0f);

    return angle < 0.0f ? angle + 360.0f : angle;
}

void _pc_turn_person(PC_PERSON *p, float angle, float most)
{
    const float left = remainderf(angle - p->heading, 360.0f);

    p->heading = wrap(p->heading + fminf(fmaxf(left, -most), most));
}

void _pc_advance_person(PC_PERSON *p, const float *way, float distance)
{
    const float angle = p->heading / _PC_DEGREES;

    p->place[0] += distance * (way != NULL ? way[0] : cosf(angle));
    p->place[1] += distance * (way != NULL ? way[1] : sinf(angle));
    p->distance += distance;
}

/* A vehicle comes, but not at once: a step back from its path, and a look. */
static void be_wary(PC_WORLD *w, PC_PERSON *p, const _PC_THREAT *threat)
{
    const float side = threat->side < 0.0f ? -1.0f : 1.0f;
    const float angle = (threat->heading + 90.0f * side) / _PC_DEGREES;

    _pc_set_person_state(w, p, PC_PERSON_WARY);
    p->pushed[0] = cosf(angle);
    p->pushed[1] = sinf(angle);
}

static void step_person(PC_WORLD *w, const _PC_MOVERS *movers, int index,
                        float dt)
{
    PC_PERSON *p = &w->people.all[index];
    _PC_THREAT threat;
    _PC_ALARM alarm;

    if (p->state == PC_PERSON_FALLEN || p->state == PC_PERSON_RISING) {
        _pc_step_fallen(w, movers, p, dt);
        return;
    }
    if (p->state == PC_PERSON_LEAPING) {
        _pc_step_leap(w, p, dt);
        return;
    }
    alarm = _pc_find_threat(movers, p, &threat);
    if (alarm != _PC_CALM) {
        p->wary = 0;
        p->threat = threat.ref;
    }
    if (p->state == PC_PERSON_SUNNING && alarm != _PC_CALM &&
        p->move != PC_MOVE_STAND) {
        if (alarm == _PC_RUN) {
            _pc_set_person_state(w, p, PC_PERSON_RISING); /* and then it runs */
        } else {
            _pc_sit_up(p);
        }
        return;
    }
    if (alarm == _PC_RUN) {
        _pc_scare_person(w, movers, p, &threat);
    } else if (alarm == _PC_BEWARE && (p->state == PC_PERSON_WALKING ||
                                       p->state == PC_PERSON_STANDING ||
                                       p->state == PC_PERSON_WAITING)) {
        be_wary(w, p, &threat);
    }
    switch (p->state) {
    case PC_PERSON_FLEEING:
        _pc_flee(w, movers, p, alarm == _PC_RUN, dt);
        break;
    case PC_PERSON_LEAPING:
        _pc_step_leap(w, p, dt);
        break;
    case PC_PERSON_RETURNING:
        _pc_return_person(w, movers, p, dt);
        break;
    case PC_PERSON_SUNNING:
    case PC_PERSON_ROAMING:
    case PC_PERSON_SWIMMING:
        _pc_step_bather(w, movers, index, dt);
        break;
    default:
        _pc_walk_person(w, movers, index, dt);
        break;
    }
}

void _pc_step_people(PC_WORLD *w, float dt)
{
    PC_PEOPLE *people = &w->people;
    _PC_MOVERS movers, all; /* and the boats */
    int i;

    if (people->wanted == 0) {
        return;
    }
    people->bump_count = 0;
    _pc_find_movers(w, &movers);
    all = movers;
    if (people->beach.count > 0) {
        _pc_add_boat_movers(w, &all);
    }
    _pc_spawn_people(w, &movers, &all);
    for (i = 0; i < PC_MAX_PEOPLE; i++) {
        PC_PERSON *p = &people->all[i];

        if (p->alive) {
            p->before[0] = p->place[0];
            p->before[1] = p->place[1];
            p->steps += p->steps < UINT16_MAX;
            p->wary += p->wary < UINT16_MAX;
            step_person(w, pc_is_bather(p) ? &all : &movers, i, dt);
        }
    }
    _pc_part_people(w, &movers, &all, dt);
    _pc_push_people(w, &movers, &all);
}
