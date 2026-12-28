/* Who appears and goes, out of sight. */
#include <math.h>
#include <string.h>

#include "people_internal.h"

#define NEAREST 60.0f    /* pixels past the sight where they appear, */
#define FARTHEST 260.0f  /* at most, */
#define LEFT_BEHIND 420.0f /* and where they go */
#define TRIES 64         /* a step: most places are far from the camera */
#define FIRST_TRIES 40000 /* when the camera has just come there */
#define A_STEP 2         /* new ones */
#define APART 14.0f      /* pixels to anybody else */
#define ROOM 40.0f       /* pixels to any vehicle */
#define TRAVELLING 60.0f /* pixels/s of the player: they come ahead of him */
#define RECOUNT 60       /* steps between two counts of what is wanted */

static void remove_far(PC_WORLD *w, float limit)
{
    const PC_PLAYER *player = &w->players[0];
    PC_PEOPLE *people = &w->people;
    int i;

    for (i = 0; i < PC_MAX_PEOPLE; i++) {
        PC_PERSON *p = &people->all[i];

        if (p->alive &&
            hypotf(p->place[0] - player->view.position[0],
                   p->place[1] - player->view.position[1]) > limit) {
            _pc_set_person_state(w, p, PC_PERSON_WALKING); /* off a crossing */
            p->alive = false;
            people->count--;
        }
    }
}

/* The walk that a point is of: they follow each other in the map. */
static int find_walk(const PC_WALK_MAP *map, int point)
{
    int low = 0, high = map->walk_count - 1;

    while (low < high) {
        const int middle = (low + high + 1) / 2;

        if (map->walks[middle].first <= point) {
            low = middle;
        } else {
            high = middle - 1;
        }
    }
    return low;
}

/*
 * The walkers that the walks in reach call for: all that are wanted in the
 * city, and as many fewer as the places there weigh.
 */
static int count_target(const PC_WORLD *w, float reach)
{
    const PC_PLAYER *p = &w->players[0];
    const PC_WALK_MAP *map = &w->people.map;
    uint32_t sum = 0, found = 0;
    int i, k;

    for (i = 0; i < map->walk_count; i++) {
        const PC_WALK *walk = &map->walks[i];

        if (walk->crossing >= 0) {
            continue; /* nobody appears on a road */
        }
        for (k = walk->first; k < walk->first + walk->count; k++) {
            const float dx = map->points[k][0] - p->view.position[0];
            const float dy = map->points[k][1] - p->view.position[1];

            if (dx * dx + dy * dy <= reach * reach) {
                sum += map->weight[k];
                found++;
            }
        }
    }
    return found == 0
               ? 0
               : (int)((uint64_t)w->people.wanted * sum / (100u * found));
}

static int count_walkers(const PC_PEOPLE *people)
{
    int i, count = 0;

    for (i = 0; i < PC_MAX_PEOPLE; i++) {
        count += people->all[i].alive && !pc_is_bather(&people->all[i]);
    }
    return count;
}

/* True if p may appear at a point of the map; then it is there. */
static bool place_person(PC_WORLD *w, const _PC_MOVERS *movers, PC_PERSON *p,
                         int point, float nearest, float farthest)
{
    const PC_PLAYER *player = &w->players[0];
    PC_PEOPLE *people = &w->people;
    const PC_WALK_MAP *map = &people->map;
    PC_VEC2 travel; /* the player's, also on a boat, which is no mover */
    const float *at = map->points[point];
    const float dx = at[0] - player->view.position[0];
    const float dy = at[1] - player->view.position[1];
    const float away = hypotf(dx, dy);
    uint32_t random;
    PC_VEC2 push, place, way;
    float depth, along = 0.0f;
    int walk, kind, i;

    pc_get_boat_velocity(&player->car, travel);
    if (away < nearest || away > farthest ||
        _pc_get_random(&p->random) % 100u >= map->weight[point] ||
        (nearest > 0.0f && hypotf(travel[0], travel[1]) > TRAVELLING &&
         dx * travel[0] + dy * travel[1] < 0.0f)) {
        return false;
    }
    random = p->random;
    walk = find_walk(map, point);
    if (map->walks[walk].crossing >= 0 ||
        _pc_find_overlap(movers, at, ROOM, INFINITY, push, &depth) != NULL ||
        _pc_has_person_near(w, at, APART)) {
        return false;
    }
    kind = people->cast[_pc_get_random(&random) %
                        (uint32_t)people->walker_count];
    if (!_pc_is_kind_at_home(w, kind, at)) {
        return false;
    }
    for (i = map->walks[walk].first + 1; i <= point; i++) {
        along += hypotf(map->points[i][0] - map->points[i - 1][0],
                        map->points[i][1] - map->points[i - 1][1]);
    }
    memset(p, 0, sizeof(*p)); /* its padding too: worlds are compared */
    p->kind = (uint8_t)kind;
    p->lane = (uint8_t)(_pc_get_random(&random) % 4);
    _pc_start_walk(p, walk, _pc_get_random(&random) % 2 == 0 ? 1 : -1, along);
    p->aside = _pc_fit_aside(map, walk, along, p->aside);
    p->random = random;
    pc_get_walk_point(map, walk, along, place, way);
    p->place[0] = p->before[0] = place[0] - way[1] * p->aside;
    p->place[1] = p->before[1] = place[1] + way[0] * p->aside;
    _pc_turn_person(p, atan2f(way[1], way[0]) * _PC_DEGREES +
                           (p->way < 0 ? 180.0f : 0.0f),
                    360.0f);
    p->wary = UINT16_MAX;
    p->alive = true; /* walking: the first of the states and the moves */
    people->count++;

    return true;
}

void _pc_spawn_people(PC_WORLD *w, const _PC_MOVERS *movers,
                      const _PC_MOVERS *beach)
{
    const PC_PLAYER *player = &w->players[0];
    PC_PEOPLE *people = &w->people;
    const float sight = pc_get_people_sight(&player->view);
    const bool first = people->all[0].random == 0;
    /* What nobody has seen yet may be full of people. */
    const bool cut = first || player->sunk;
    int tries = cut ? FIRST_TRIES : TRIES, left = cut ? PC_MAX_PEOPLE : A_STEP;
    int walkers, i;

    for (i = 0; first && i < PC_MAX_PEOPLE; i++) {
        uint32_t seed = (uint32_t)i * 2654435761u + 1u;

        _pc_get_random(&seed);
        people->all[i].random = seed;
    }
    remove_far(w, sight + LEFT_BEHIND);
    if (people->beach.count > 0) {
        _pc_spawn_bathers(w, beach, cut);
    }
    if (cut || --people->recount <= 0) {
        people->target = count_target(w, sight + FARTHEST);
        people->recount = RECOUNT;
    }
    walkers = count_walkers(people);
    for (i = 0; i < PC_MAX_PEOPLE && people->count < people->wanted &&
                walkers < people->target && left > 0 && people->map.point_count > 0 &&
                people->walker_count > 0;
         i++) {
        PC_PERSON *p = &people->all[i];

        while (!p->alive && walkers < people->target && tries-- > 0) {
            /* 16 bits are enough for PC_MAX_WALK_POINTS */
            const int point = (int)(_pc_get_random(&p->random) %
                                    (uint32_t)people->map.point_count);

            if (place_person(w, movers, p, point, cut ? 0.0f : sight + NEAREST,
                             sight + FARTHEST)) {
                left--;
                walkers++;
            }
        }
    }
}
