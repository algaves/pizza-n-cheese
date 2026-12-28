/* The boats that sail by themselves: along their way, by their controls. */
#include <math.h>
#include <stddef.h>
#include <string.h>

#include "boat_internal.h"

#define AHEAD 0.9f        /* s of travel to the place it steers for */
#define LEAST_AHEAD 34.0f /* px */
#define NEAR_PLACES 6     /* each way, where its place is sought first */
#define LOST 100.0f       /* px from there: then the whole way is */
#define SHIFT 12.0f       /* px/s, how fast it moves over to pass another */
#define STILL 0.3f        /* m/s */
#define PATIENCE 480      /* steps standing, before it goes astern */
#define ASTERN 360        /* steps */
#define STUCK 2400        /* steps without progress, before it is put back */
#define PROGRESS 48.0f    /* px of its way */
#define UNSEEN 1100.0f    /* px from the camera, both places */
#define CLEAR 60.0f       /* px more than both lengths, to the others there */

/* The nearest place of its way, from the last one; its distance in px. */
static float find_place(const PC_SEA_ROUTE *r, const PC_VEC2 at, float *along)
{
    const int last = (int)(*along / PC_SEA_STEP);
    float best = 1e6f;
    int from = last - NEAR_PLACES, count = 2 * NEAR_PLACES + 1;
    int tries, i, found = last;

    for (tries = 0; tries < 2 && best > LOST; tries++) {
        for (i = from; i < from + count; i++) {
            const PC_SEA_PLACE *p = _pc_get_sea_place(r, i);
            const float away = hypotf(p->x - at[0], p->y - at[1]);

            if (away < best) {
                best = away;
                found = i;
            }
        }
        from = 0;
        count = r->count;
    }
    *along = (float)((found % r->count + r->count) % r->count) * PC_SEA_STEP;
    return best;
}

/* The steering for the place ahead: the arc from here through it. */
static float steer(const PC_BOAT *b, const PC_SEA_ROUTE *r, float f,
                   float throttle)
{
    const PC_BOAT_LOOK *look = &pc_boats[b->kind];
    const float reach = fmaxf(LEAST_AHEAD + look->length / 4.0f,
                              fabsf(f) * _PC_BOAT_PPM * AHEAD);
    const int i = (int)((b->along + reach) / PC_SEA_STEP + 0.5f);
    const PC_SEA_PLACE *p = _pc_get_sea_place(r, i);
    const PC_SEA_PLACE *next = _pc_get_sea_place(r, i + 1);
    const float length = fmaxf(hypotf(next->x - p->x, next->y - p->y), 1e-3f);
    const float *at = b->vehicle.collider.center;
    const float x = p->x - (next->y - p->y) / length * b->aside - at[0];
    const float y = p->y + (next->x - p->x) / length * b->aside - at[1];
    const float angle = b->vehicle.collider.angle / 57.2957795f;
    const float ahead = x * cosf(angle) + y * sinf(angle);
    const float side = y * cosf(angle) - x * sinf(angle);
    const float away2 = fmaxf(x * x + y * y, 1.0f);
    const float turn = _pc_get_boat_turn(look, fmaxf(f, 0.5f), throttle);

    if (ahead < 0.0f) { /* behind: hard over */
        return side < 0.0f ? -1.0f : 1.0f;
    }
    return fmaxf(fminf(2.0f * side / away2 * fmaxf(f, 0.5f) * _PC_BOAT_PPM /
                           turn,
                       1.0f),
                 -1.0f);
}

static void think(PC_WORLD *w, int index)
{
    PC_BOAT *b = &w->boats.items[index];
    const PC_BOAT_LOOK *look = &pc_boats[b->kind];
    const PC_SEA_ROUTE *r = &w->boats.routes[b->route];
    const float dt = _PC_BOAT_THINK / 120.0f;
    const float f = b->vehicle.velocity[0] * b->vehicle.ppu / _PC_BOAT_PPM;
    _PC_BOAT_VIEW view;
    float limit, moved;

    find_place(r, b->vehicle.collider.center, &b->along);
    _pc_look_from_boat(w, index, &view);
    limit = fminf(view.limit,
                  _pc_get_sea_place(r, (int)(b->along / PC_SEA_STEP) + 1)
                      ->speed);
    if (view.blocked || !view.beside) { /* beside another it stays there */
        b->aside += fmaxf(fminf(view.aside - b->aside, SHIFT * dt),
                          -SHIFT * dt);
    }
    moved = b->along - b->mark;
    moved += moved < 0.0f ? (float)r->count * PC_SEA_STEP : 0.0f;
    b->stalled += _PC_BOAT_THINK;
    if (moved > PROGRESS && moved < (float)r->count * PC_SEA_STEP / 2.0f) {
        b->mark = b->along;
        b->stalled = 0;
    }
    b->target = limit;
    b->still = fabsf(f) < STILL ? b->still + _PC_BOAT_THINK : 0;
    if (b->reversing > 0) {
        b->reversing -= _PC_BOAT_THINK;
    } else if (b->still > 0 && b->still % PATIENCE == 0) {
        b->reversing = ASTERN;
    }
    if (b->reversing > 0) {
        b->controls.throttle = -0.7f;
        b->controls.steering = -steer(b, r, 1.0f, 1.0f);
        return;
    }
    b->controls.throttle =
        fmaxf(fminf(limit * limit / (look->top * look->top) +
                        0.8f * (limit - f),
                    1.0f),
              -1.0f);
    b->controls.steering = steer(b, r, f, b->controls.throttle);
}

/* True if nobody sees the place, and no other boat is near it. */
static bool is_place_free(const PC_WORLD *w, int index, const PC_SEA_PLACE *p)
{
    const float *eye = w->players[0].view.position;
    int i;

    if (hypotf(p->x - eye[0], p->y - eye[1]) < UNSEEN) {
        return false;
    }
    for (i = 0; i < w->boats.count; i++) {
        const PC_BOAT *other = &w->boats.items[i];

        if (i != index &&
            hypotf(other->vehicle.collider.center[0] - p->x,
                   other->vehicle.collider.center[1] - p->y) <
                pc_boats[other->kind].length +
                    pc_boats[w->boats.items[index].kind].length + CLEAR) {
            return false;
        }
    }
    return true;
}

/*
 * One that is stuck, back on its way, if nobody sees it go or come: at the
 * first free place from here on, so past what lies across the way.
 */
static void put_back(PC_WORLD *w, int index)
{
    PC_BOAT *b = &w->boats.items[index];
    const PC_SEA_ROUTE *r = &w->boats.routes[b->route];
    const float *at = b->vehicle.collider.center,
                *eye = w->players[0].view.position;
    const int here = (int)(b->along / PC_SEA_STEP);
    int i;

    if (hypotf(at[0] - eye[0], at[1] - eye[1]) < UNSEEN) {
        return;
    }
    for (i = 0; i < r->count; i++) {
        if (is_place_free(w, index, _pc_get_sea_place(r, here + i))) {
            _pc_launch_boat(&w->boats, b,
                            (float)((here + i) % r->count) * PC_SEA_STEP);
            return;
        }
    }
}

void _pc_step_boats(PC_WORLD *w, const PC_VEHICLE *player, float dt)
{
    PC_PLAYER *p = &w->players[0];
    PC_BOATS *boats = &w->boats;
    PC_VEHICLE before[PC_MAX_SEA_ROUTES * PC_MAX_ROUTE_BOATS];
    int i, sailing = 0;

    if (boats->count == 0) {
        return;
    }
    boats->step++;
    while (sailing < boats->count && boats->items[sailing].route >= 0) {
        sailing++;
    }
    for (i = 0; i < sailing; i++) {
        PC_BOAT *b = &boats->items[i];

        before[i] = b->vehicle;
        if (b->state != PC_BOAT_SAILING) {
            continue;
        }
        if ((boats->step + (uint32_t)i) % _PC_BOAT_THINK == 0) {
            think(w, i);
            if (b->stalled >= STUCK) {
                put_back(w, i);
                before[i] = b->vehicle;
            }
        }
        _pc_drive_boat(&b->vehicle, (PC_BOAT_KIND)b->kind, &b->controls, dt);
    }
    _pc_collide_boats(w);
    for (i = 0; i < sailing; i++) {
        if (boats->items[i].state == PC_BOAT_SAILING) {
            _pc_keep_afloat(w, &boats->items[i].vehicle, &before[i]);
        }
    }
    if (pc_is_aboard(w)) { /* the others see it there */
        _pc_keep_afloat(w, &p->car, player);
        boats->items[p->aboard - 1].vehicle = p->car;
    }
}
