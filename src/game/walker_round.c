/* Running round the van to the door that he will get in by, in its axes. */
#include <math.h>

#include "walker_internal.h"
#include "world_internal.h"

#define CORNER 4.0f /* px out from the van's corners, on the way round */

/* The van's axes: where he is, from its middle. */
static void get_local(const PC_WORLD *w, const PC_VEC2 at, PC_VEC2 local)
{
    const PC_PLAYER *p = &w->players[0];
    const float a = p->car.collider.angle / _PC_DEGREES;
    const float dx = at[0] - p->car.collider.center[0];
    const float dy = at[1] - p->car.collider.center[1];

    local[0] = cosf(a) * dx + sinf(a) * dy;
    local[1] = cosf(a) * dy - sinf(a) * dx;
}

/* True if the straight way from a to b goes through the box of half h. */
static bool is_blocked(const PC_VEC2 a, const PC_VEC2 b, const PC_VEC2 h)
{
    float from = 0.0f, to = 1.0f;
    int i;

    for (i = 0; i < 2; i++) {
        const float d = b[i] - a[i];

        if (fabsf(d) < 1e-4f) {
            if (fabsf(a[i]) >= h[i]) {
                return false;
            }
            continue;
        }
        from = fmaxf(from, fminf((-h[i] - a[i]) / d, (h[i] - a[i]) / d));
        to = fminf(to, fmaxf((-h[i] - a[i]) / d, (h[i] - a[i]) / d));
    }
    return from < to;
}

/* What to make for now: the goal, or a corner of the van on the way to it. */
static void find_way(const PC_WORLD *w, const PC_VEC2 from, const PC_VEC2 goal,
                     PC_VEC2 next)
{
    const PC_FLEET_VEHICLE *size = &pc_fleet[w->players[0].car_damage.kind];
    const PC_VEC2 box = {size->length / 2.0f + 1.0f, size->width / 2.0f + 1.0f};
    const float x = size->length / 2.0f + CORNER;
    const float y = size->width / 2.0f + CORNER;
    const PC_VEC2 corners[4] = {{x, y}, {-x, y}, {-x, -y}, {x, -y}};
    float best = INFINITY;
    int i, k;

    next[0] = goal[0];
    next[1] = goal[1];
    if (!is_blocked(from, goal, box)) {
        return;
    }
    for (i = 0; i < 4; i++) {
        const float *c = corners[i];
        float rest = INFINITY;

        if (hypotf(c[0] - from[0], c[1] - from[1]) < 1.0f ||
            is_blocked(from, c, box)) {
            continue;
        }
        if (!is_blocked(c, goal, box)) {
            rest = hypotf(goal[0] - c[0], goal[1] - c[1]);
        }
        for (k = 1; k < 4; k += 2) { /* or by the corner next to it */
            const float *d = corners[(i + k) % 4];

            if (!is_blocked(d, goal, box)) {
                rest = fminf(rest, hypotf(d[0] - c[0], d[1] - c[1]) +
                                       hypotf(goal[0] - d[0],
                                              goal[1] - d[1]));
            }
        }
        rest += hypotf(c[0] - from[0], c[1] - from[1]);
        if (rest < best) {
            best = rest;
            next[0] = c[0];
            next[1] = c[1];
        }
    }
}

/* Running round to Stand; true once there. */
bool _pc_run_to_door(PC_WORLD *w, float dt)
{
    PC_PLAYER *player = &w->players[0];
    PC_PERSON *p = &player->walker.person;
    const PC_PERSON_LOOK *look = &pc_people[p->kind];
    const bool boxes = player->walker.boxes;
    const float speed = boxes ? look->run_speed : 54.0f;
    const float advance = boxes ? look->run_advance : 4.8f;
    PC_VEC2 from, goal, next;
    float dx, dy, left, gone;

    get_local(w, p->place, from);
    _pc_get_stand(w, player->walker.side, _PC_DOOR_STAND, goal);
    find_way(w, from, goal, next);
    dx = next[0] - from[0];
    dy = next[1] - from[1];
    left = hypotf(dx, dy);
    gone = fminf(left, speed * dt);
    if (left > 0.0f) {
        from[0] += dx / left * gone;
        from[1] += dy / left * gone;
        p->heading = player->car.collider.angle + atan2f(dy, dx) * _PC_DEGREES;
    }
    _pc_place_beside(player->car.collider.center, player->car.collider.angle,
                     from, p->place);
    _pc_set_person_move(p, PC_MOVE_RUN);
    p->distance += gone * look->run_advance / advance;
    return hypotf(goal[0] - from[0], goal[1] - from[1]) < 0.01f;
}
