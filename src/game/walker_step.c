/* Walking and running, what hits him, and the camera on him. */
#include <math.h>

#include "walker_internal.h"
#include "world_internal.h"

#define TURN 180.0f       /* degrees/s */
#define FULL 0.9f         /* of the throttle: held so, he runs, */
#define RUN_AFTER 48      /* after so many steps */
#define NEARER 1.5f       /* the camera, on foot */
#define KNOCK 20.0f       /* px/s: a slower hull only shoves */
#define SHOVE 0.05f       /* px past the hull */

/* px/s and px a frame with the hands free; with boxes, pc_people's. */
static float get_run_speed(const PC_PERSON *p, bool loaded, float *advance)
{
    const PC_PERSON_LOOK *look = &pc_people[p->kind];
    const bool woman = p->kind == PC_PERSON_COURIER_WOMAN;

    *advance = loaded ? look->run_advance : woman ? 4.8f : 4.6f;

    return loaded ? look->run_speed : woman ? 54.0f : 46.0f;
}

static void walk(PC_WORLD *w, const _PC_MOVERS *movers,
                 const PC_CONTROLS *input, float dt)
{
    PC_WALKER *walker = &w->walker;
    PC_PERSON *p = &walker->person;
    const PC_PERSON_LOOK *look = &pc_people[p->kind];
    const PC_TERRAIN_MAP map = pc_get_world_map(w);
    const float push = fabsf(input->throttle);
    float speed = 0.0f, advance = look->run_advance, angle;
    bool runs;

    _pc_turn_person(p, p->heading + input->steering * TURN * dt, TURN * dt);
    walker->held_steps = input->throttle >= FULL
                             ? walker->held_steps + (walker->held_steps <
                                                     RUN_AFTER)
                             : 0;
    runs = walker->held_steps >= RUN_AFTER &&
           pc_get_terrain_at(&map, p->place[0], p->place[1]) !=
               PC_TERRAIN_WATER; /* the shallows: a walk */
    if (push > 0.0f) {
        speed = runs ? get_run_speed(p, w->delivery.pizzas > 0, &advance)
                     : look->walk_speed * push;
    }
    walker->speed = input->throttle < 0.0f ? -speed : speed;
    angle = p->heading / _PC_DEGREES;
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

/* A vehicle that runs into him fells him; a slow one shoves him aside. */
static void meet_vehicles(PC_WORLD *w, const _PC_MOVERS *movers)
{
    PC_PERSON *p = &w->walker.person;
    const PC_TERRAIN_MAP map = pc_get_world_map(w);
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
    if (pc_get_terrain_at(&map, to[0], to[1]) != PC_TERRAIN_SEA) {
        p->place[0] = to[0];
        p->place[1] = to[1];
    }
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
    _pc_find_movers(w, &movers);
    p->before[0] = p->place[0];
    p->before[1] = p->place[1];
    p->steps += p->steps < UINT16_MAX;
    if (p->state == PC_PERSON_WALKING) {
        walk(w, &movers, input, dt);
    } else {
        _pc_step_fallen(w, &movers, p, dt);
        if (p->state == PC_PERSON_FLEEING) { /* he does not: he stands */
            _pc_set_person_state(w, p, PC_PERSON_WALKING);
            _pc_set_person_move(p, PC_MOVE_STAND);
        }
    }
    meet_vehicles(w, &movers);
    w->walker.z = pc_get_height(&w->heights, p->place[0], p->place[1]);
}

/* A vehicle that is where he is and goes as he does: what the camera knows. */
static void stand_in(const PC_WORLD *w, PC_VEHICLE *out)
{
    const PC_PERSON *p = &w->walker.person;

    *out = w->car;
    out->collider.center[0] = p->place[0];
    out->collider.center[1] = p->place[1];
    out->chassis.angle = -p->heading;
    out->velocity[0] = w->walker.speed / out->ppu;
    out->velocity[1] = 0.0f;
}

void _pc_update_view(PC_WORLD *w, float dt)
{
    PC_VEHICLE him;

    w->view.nearness = pc_is_on_foot(w) ? NEARER : 1.0f;
    if (!pc_is_on_foot(w)) {
        pc_update_camera(&w->view, &w->car, dt);
        return;
    }
    stand_in(w, &him);
    pc_update_camera(&w->view, &him, dt);
}

void pc_snap_view(PC_WORLD *w)
{
    const float zoom = w->view.zoom_factor;
    PC_VEHICLE him = w->car;

    if (pc_is_on_foot(w)) {
        stand_in(w, &him);
    }
    pc_init_camera(&w->view, &him);
    w->view.nearness = pc_is_on_foot(w) ? NEARER : 1.0f;
    w->view.zoom_factor = zoom;
    w->view.zoom *= zoom * w->view.nearness;
}
