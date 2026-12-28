/* What the player on foot cannot walk through. */
#include <math.h>

#include "walker_internal.h"

#define CLIMB 30.0f /* px: a beach's wall is some 24, a sea wall 36 */
#define AHEAD 4.0f  /* px past the step where the height is looked at */
#define GRAZE 1.0f  /* px that he may be into what stands */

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

static bool is_off_vehicles(const PC_PLAYER *p, const _PC_MOVERS *movers,
                            const PC_VEC2 at)
{
    const float radius = pc_people[p->walker.person.kind].radius;
    PC_VEC2 push;
    float depth;

    return _pc_find_overlap(movers, at, radius, INFINITY, push, &depth) ==
           NULL;
}

static bool is_off_obstacles(const PC_WORLD *w, const PC_PLAYER *p,
                             const PC_VEC2 at)
{
    const float radius = pc_people[p->walker.person.kind].radius;
    PC_HIT_REF near;

    return _pc_find_obstacles(w, at, radius - GRAZE, &near, 1) == 0;
}

bool _pc_can_walk(const PC_WORLD *w, const PC_PLAYER *p,
                  const _PC_MOVERS *movers, const PC_VEC2 from,
                  const PC_VEC2 to)
{
    return is_ground(w, from, to) && is_off_vehicles(p, movers, to) &&
           is_off_obstacles(w, p, to);
}

void _pc_slide_walker(PC_WORLD *w, PC_PLAYER *player, const _PC_MOVERS *movers,
                      const PC_VEC2 step)
{
    PC_PERSON *p = &player->walker.person;
    /* Caught in one, he may walk out of it, but into no other kind. */
    const bool in_vehicle = !is_off_vehicles(player, movers, p->place);
    const bool in_obstacle = !is_off_obstacles(w, player, p->place);
    const float tries[3][2] = {
        {step[0], step[1]}, {step[0], 0.0f}, {0.0f, step[1]}};
    int i;

    for (i = 0; i < 3; i++) {
        const PC_VEC2 to = {p->place[0] + tries[i][0],
                            p->place[1] + tries[i][1]};

        if ((tries[i][0] != 0.0f || tries[i][1] != 0.0f) &&
            is_ground(w, p->place, to) &&
            (in_vehicle || is_off_vehicles(player, movers, to)) &&
            (in_obstacle || is_off_obstacles(w, player, to))) {
            p->place[0] = to[0];
            p->place[1] = to[1];
            return;
        }
    }
}
