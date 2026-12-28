/* Walking and running, and what hits him. */
#include <math.h>

#include "walker_internal.h"
#include "world_internal.h"

#define TURN 720.0f       /* degrees/s */
#define LEAST_PUSH 0.25f  /* of the way to walk: less stands */
#define NEW_WAY 20.0f     /* degrees: a change of the way held */
#define KNOCK 20.0f       /* px/s: a slower hull only shoves */
#define SHOVE 0.05f       /* px past the hull */
#define WAYS 16           /* around him, when a shove ends in a wall */
#define RING 4.0f         /* px from one ring of places to the next, */
#define RINGS 12

/* px/s and px a frame with the hands free; with boxes, pc_people's. */
static float get_run_speed(const PC_PERSON *p, bool loaded, float *advance)
{
    const PC_PERSON_LOOK *look = &pc_people[p->kind];
    const bool woman = p->kind == PC_PERSON_COURIER_WOMAN;

    *advance = loaded ? look->run_advance : woman ? 4.8f : 4.6f;

    return loaded ? look->run_speed : woman ? 54.0f : 46.0f;
}

/* The heading in the world of the way held. */
static float get_heading(PC_WORLD *w, const PC_CONTROLS *input)
{
    PC_WALKER *walker = &w->walker;
    const float stick =
        atan2f(input->walk_x, input->walk_y) * _PC_DEGREES;

    if (!walker->held ||
        fabsf(remainderf(stick - walker->stick, 360.0f)) > NEW_WAY) {
        walker->held = true;
        walker->stick = stick;
        walker->frame = w->view.angle;
    }
    /* Up on the screen is -90 - the view's angle in the world. */
    return -90.0f - walker->frame + stick;
}

static void walk(PC_WORLD *w, const _PC_MOVERS *movers,
                 const PC_CONTROLS *input, float dt)
{
    PC_WALKER *walker = &w->walker;
    PC_PERSON *p = &walker->person;
    const PC_PERSON_LOOK *look = &pc_people[p->kind];
    const PC_TERRAIN_MAP map = pc_get_world_map(w);
    const float push = fminf(hypotf(input->walk_x, input->walk_y), 1.0f);
    float speed = 0.0f, advance = look->run_advance, angle, heading;
    bool runs = false;

    if (push >= LEAST_PUSH) {
        heading = get_heading(w, input);
        _pc_turn_person(p, heading, TURN * dt);
        runs = input->sprint &&
               pc_get_terrain_at(&map, p->place[0], p->place[1]) !=
                   PC_TERRAIN_WATER; /* the shallows: a walk */
        speed = runs ? get_run_speed(p, w->delivery.pizzas > 0, &advance)
                     : look->walk_speed * push;
    } else {
        heading = p->heading;
        walker->held = false;
    }
    walker->speed = speed;
    angle = heading / _PC_DEGREES; /* the way held, as the picture turns */
    if (speed > 0.0f) {
        const PC_VEC2 step = {cosf(angle) * walker->speed * dt,
                              sinf(angle) * walker->speed * dt};
        const float x = p->place[0], y = p->place[1];
        float gone;

        _pc_set_person_move(p, runs ? PC_MOVE_RUN : PC_MOVE_WALK);
        _pc_slide_walker(w, movers, step);
        gone = hypotf(p->place[0] - x, p->place[1] - y);
        /* The frames are counted by the boxed run's advance. */
        p->distance += runs ? gone * look->run_advance / advance : gone;
        if (gone == 0.0f) {
            walker->speed = 0.0f;
            _pc_set_person_move(p, PC_MOVE_STAND);
        }
    } else {
        _pc_set_person_move(p, PC_MOVE_STAND);
    }
}

/*
 * Where a shove leaves him: there, or if something stands there, the nearest
 * free place around. He stays where he is if there is none.
 */
static void settle(PC_WORLD *w, const _PC_MOVERS *movers, const PC_VEC2 to)
{
    PC_PERSON *p = &w->walker.person;
    int ring, i;

    for (ring = 0; ring <= RINGS; ring++) {
        for (i = 0; i < (ring == 0 ? 1 : WAYS); i++) {
            const float angle = (float)i * 360.0f / WAYS / _PC_DEGREES;
            const PC_VEC2 at = {to[0] + cosf(angle) * RING * (float)ring,
                                to[1] + sinf(angle) * RING * (float)ring};

            if (_pc_can_walk(w, movers, at, at) &&
                pc_get_height(&w->heights, at[0], at[1]) <=
                    w->walker.z + 1.0f) {
                p->place[0] = at[0];
                p->place[1] = at[1];
                return;
            }
        }
    }
}

/* A vehicle that runs into him fells him; a slow one shoves him aside. */
static void meet_vehicles(PC_WORLD *w, const _PC_MOVERS *movers)
{
    PC_PERSON *p = &w->walker.person;
    PC_VEC2 push, to;
    float depth;
    const _PC_MOVER *m =
        _pc_find_overlap(movers, p->place, pc_people[p->kind].radius,
                         INFINITY, push, &depth);

    if (m == NULL) {
        return;
    }
    to[0] = p->place[0] + push[0] * (depth + SHOVE);
    to[1] = p->place[1] + push[1] * (depth + SHOVE);
    settle(w, movers, to);
    if (p->state == PC_PERSON_WALKING &&
        m->velocity[0] * push[0] + m->velocity[1] * push[1] >= KNOCK) {
        _pc_fell_person(w, p, m, push);
        w->walker.speed = 0.0f;
        _pc_lose_pizza(w);
    }
}

void _pc_step_walker(PC_WORLD *w, const PC_CONTROLS *input, float dt)
{
    PC_PERSON *p = &w->walker.person;
    _PC_MOVERS movers;

    if (!pc_is_on_foot(w)) {
        return;
    }
    if (w->walker.seat != PC_SEAT_ON_FOOT) { /* nothing hits him there */
        _pc_step_sequence(w, dt);
        return;
    }
    _pc_find_movers(w, &movers);
    p->before[0] = p->place[0];
    p->before[1] = p->place[1];
    p->steps += p->steps < UINT16_MAX;
    if (p->state == PC_PERSON_WALKING) {
        walk(w, &movers, input, dt);
    } else {
        w->walker.held = false;
        _pc_step_fallen(w, &movers, p, dt);
        if (p->state == PC_PERSON_FLEEING) { /* he does not: he stands */
            _pc_set_person_state(w, p, PC_PERSON_WALKING);
            _pc_set_person_move(p, PC_MOVE_STAND);
        }
    }
    meet_vehicles(w, &movers);
    w->walker.z = pc_get_height(&w->heights, p->place[0], p->place[1]);
}
