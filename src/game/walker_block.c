/* What the player on foot cannot walk through. */
#include <math.h>

#include "walker_internal.h"

#define CLIMB 30.0f /* px: a beach's wall is some 24, a sea wall 36 */
#define AHEAD 4.0f  /* px past the step where the height is looked at */
#define GRAZE 1.0f  /* px that he may be into what stands */
/* From a customer: in reach of the door, and inside its mark's ring (12). */
#define CUSTOMER 11.0f

/* Nothing of the ground: only the sea and walls. */
static bool is_ground(const PC_WORLD *w, const PC_VEC2 from, const PC_VEC2 to)
{
    const PC_TERRAIN_MAP map = pc_get_world_map(w);
    const float dx = to[0] - from[0], dy = to[1] - from[1];
    const float length = fmaxf(hypotf(dx, dy), 1e-3f);
    const float height = pc_get_height(&w->heights, from[0], from[1]);
    const PC_TERRAIN_TYPE under = pc_get_terrain_at(&map, to[0], to[1]);

    /* Beside a deck the shallows count as high as it: no floor to step on. */
    if (under == PC_TERRAIN_WATER && pc_has_deck(&w->heights, to[0], to[1]) &&
        pc_get_terrain_at(&map, from[0], from[1]) != PC_TERRAIN_WATER) {
        return false;
    }
    return under != PC_TERRAIN_SEA &&
           fabsf(pc_get_height(&w->heights, to[0], to[1]) - height) <= CLIMB &&
           fabsf(pc_get_height(&w->heights, to[0] + dx / length * AHEAD,
                               to[1] + dy / length * AHEAD) -
                 height) <= CLIMB;
}

static bool is_off_vehicles(const PC_WORLD *w, const _PC_MOVERS *movers,
                            const PC_VEC2 at)
{
    const float radius = pc_people[w->walker.person.kind].radius;
    PC_VEC2 push;
    float depth;

    return _pc_find_overlap(movers, at, radius, INFINITY, push, &depth) ==
           NULL;
}

static bool is_off_obstacles(const PC_WORLD *w, const PC_VEC2 at)
{
    const float radius = pc_people[w->walker.person.kind].radius;
    PC_HIT_REF near;

    return _pc_find_obstacles(w, at, radius - GRAZE, &near, 1) == 0;
}

/*
 * Nearer to someone who waits for a pizza than he may stand.
 * shortcut: once served they are only a picture, and he walks through them;
 * keep them in the world if that is seen.
 */
static bool meets_customer(const PC_WORLD *w, const PC_VEC2 from,
                           const PC_VEC2 to)
{
    const PC_DELIVERY *d = &w->delivery;
    int i;

    for (i = 0; i < d->order_count; i++) {
        const float *at = pc_get_order_stop(&w->stops, &d->orders[i])->door;
        const float away = hypotf(to[0] - at[0], to[1] - at[1]);

        if (d->orders[i].open && away < CUSTOMER &&
            away < hypotf(from[0] - at[0], from[1] - at[1])) {
            return true;
        }
    }
    return false;
}

bool _pc_can_walk(const PC_WORLD *w, const _PC_MOVERS *movers,
                  const PC_VEC2 from, const PC_VEC2 to)
{
    return is_ground(w, from, to) && is_off_vehicles(w, movers, to) &&
           is_off_obstacles(w, to);
}

void _pc_slide_walker(PC_WORLD *w, const _PC_MOVERS *movers,
                      const PC_VEC2 step)
{
    PC_PERSON *p = &w->walker.person;
    /* Caught in one, he may walk out of it, but into no other kind. */
    const bool in_vehicle = !is_off_vehicles(w, movers, p->place);
    const bool in_obstacle = !is_off_obstacles(w, p->place);
    const float tries[3][2] = {
        {step[0], step[1]}, {step[0], 0.0f}, {0.0f, step[1]}};
    int i;

    for (i = 0; i < 3; i++) {
        const PC_VEC2 to = {p->place[0] + tries[i][0],
                            p->place[1] + tries[i][1]};

        if ((tries[i][0] != 0.0f || tries[i][1] != 0.0f) &&
            is_ground(w, p->place, to) && !meets_customer(w, p->place, to) &&
            (in_vehicle || is_off_vehicles(w, movers, to)) &&
            (in_obstacle || is_off_obstacles(w, to))) {
            p->place[0] = to[0];
            p->place[1] = to[1];
            return;
        }
    }
}
