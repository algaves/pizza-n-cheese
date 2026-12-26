/*
 * The walk map: its tables, and the pavements from junction to junction.
 * The stretches are in walk_road.c and walk_trace.c, the corners in
 * walk_corner.c, the crossings in walk_cross.c and walk_turns.c.
 */
#include <math.h>
#include <string.h>

#include "level_internal.h"
#include "people_internal.h"

bool _pc_fill_walk_map(_PC_WALKER *b, const char *what)
{
    b->map->full = what;

    return false;
}

int _pc_add_corner(_PC_WALKER *b, const PC_VEC2 at)
{
    PC_WALK_MAP *map = b->map;
    PC_CORNER *c;

    if (map->corner_count == PC_MAX_CORNERS) {
        _pc_fill_walk_map(b, "too many corners");
        return PC_NO_CORNER;
    }
    c = &map->corners[map->corner_count];
    c->at[0] = at[0];
    c->at[1] = at[1];
    c->count = 0;

    return map->corner_count++;
}

int _pc_add_walk(_PC_WALKER *b, PC_VEC2 *points, int count, int from,
                 int to)
{
    PC_WALK_MAP *map = b->map;
    const int ends[2] = {from, to};
    PC_WALK *walk;
    int i;

    if (map->walk_count == PC_MAX_WALKS) {
        _pc_fill_walk_map(b, "too many walks");
        return -1;
    }
    if (map->point_count + count > PC_MAX_WALK_POINTS) {
        _pc_fill_walk_map(b, "too many walk points");
        return -1;
    }
    walk = &map->walks[map->walk_count];
    walk->first = (uint16_t)map->point_count;
    walk->count = (uint16_t)count;
    walk->crossing = -1;
    walk->length = 0.0f;
    memcpy(map->points[map->point_count], points,
           (size_t)count * sizeof(*points));
    map->point_count += count;
    for (i = 1; i < count; i++) {
        walk->length += hypotf(points[i][0] - points[i - 1][0],
                               points[i][1] - points[i - 1][1]);
    }
    for (i = 0; i < 2; i++) {
        walk->ends[i] = (uint16_t)ends[i];
        if (ends[i] != (int)PC_NO_CORNER) {
            PC_CORNER *c = &map->corners[ends[i]];

            if (c->count < 4) {
                c->walks[c->count++] = (uint16_t)map->walk_count;
            }
        }
    }
    return map->walk_count++;
}

static void set_junction(_PC_QUARTERS *q, const _PC_CROSSING *c,
                         const PC_ROAD_NETWORK *network)
{
    int k;

    q->center[0] = c->center[0];
    q->center[1] = c->center[1];
    for (k = 0; k < 2; k++) {
        const PC_ROAD_PATH *path = &network->paths[c->road[k]];
        PC_VEC2 before, after;
        float length;

        q->road[k] = c->road[k];
        q->at[k] = c->at[k];
        q->half[k] = path->width / 2.0f;
        _pc_get_road_place(path, c->at[k] - 4.0f, 0.0f, before);
        _pc_get_road_place(path, c->at[k] + 4.0f, 0.0f, after);
        length = hypotf(after[0] - before[0], after[1] - before[1]);
        q->u[k][0] = (after[0] - before[0]) / length;
        q->u[k][1] = (after[1] - before[1]) / length;
    }
    q->sine = fmaxf(
        fabsf(q->u[0][0] * q->u[1][1] - q->u[0][1] * q->u[1][0]), 0.5f);
}

bool pc_build_walk_map(PC_WALK_MAP *map, const PC_LEVEL *level,
                       const PC_ROAD_NETWORK *network,
                       const struct PC_WORLD *world)
{
    _PC_CROSSING crossings[PC_MAX_JUNCTIONS];
    _PC_QUARTERS all[PC_MAX_JUNCTIONS];
    const int count = _pc_find_crossings(network, crossings, PC_MAX_JUNCTIONS);
    _PC_WALKER b = {map, level, network, world, NULL};
    int i;

    map->full = NULL;
    map->walk_count = map->point_count = 0;
    map->corner_count = map->crossing_count = 0;
    memset(map->junction_first, 0, sizeof(map->junction_first));
    if (count < 0) {
        return _pc_fill_walk_map(&b, "too many junctions");
    }
    if (level->traffic_count > 0 &&
        world->traffic.map.junction_count == count) {
        b.traffic = &world->traffic.map;
    }
    for (i = 0; i < count; i++) {
        set_junction(&all[i], &crossings[i], network);
        map->junction_first[i] = (uint16_t)map->crossing_count;
        if (!_pc_add_corners(&b, &all[i]) ||
            !_pc_add_crossings(&b, &all[i], i)) {
            return false;
        }
    }
    for (i = count; i <= PC_MAX_JUNCTIONS; i++) {
        map->junction_first[i] = (uint16_t)map->crossing_count;
    }
    for (i = 0; i < network->count; i++) {
        if (!_pc_add_road_walks(&b, all, count, i)) {
            return false;
        }
    }
    _pc_measure_walks(&b);

    return true;
}

/* Those who walk first, then the bathers. */
static void set_cast(PC_PEOPLE *people, const PC_LEVEL *level)
{
    int pass, i;

    for (pass = 0; pass < 2; pass++) {
        for (i = 0; i < level->cast_count; i++) {
            const PC_PERSON p = {.kind = level->cast[i]};

            if (pc_is_bather(&p) == (pass == 1)) {
                people->cast[people->cast_count++] = p.kind;
            }
        }
        if (pass == 0) {
            people->walker_count = people->cast_count;
        }
    }
}

/* Where there are cooks, and couriers at the door. */
static bool add_kitchens(PC_PEOPLE *people, const PC_LEVEL *level)
{
    static const char *const names[] = {"pizzeria", "market", "bakery_cafe"};
    int i, k;

    for (i = 0; i < level->building_count; i++) {
        const PC_BUILDING *b = &level->buildings[i];

        for (k = 0; b->look != NULL && k < 3; k++) {
            if (strcmp(b->look->name, names[k]) != 0) {
                continue;
            }
            if (people->kitchen_count == PC_MAX_KITCHENS) {
                return false;
            }
            people->kitchens[people->kitchen_count][0] =
                b->left + b->width / 2.0f;
            people->kitchens[people->kitchen_count++][1] =
                b->top + b->height / 2.0f;
        }
    }
    return true;
}

const char *_pc_add_people(PC_WORLD *w, const PC_LEVEL *level,
                           const PC_ROAD_NETWORK *network)
{
    PC_PEOPLE *people = &w->people;

    memset(people, 0, sizeof(*people));
    if (level->people_count == 0) {
        return NULL;
    }
    people->wanted = level->people_count;
    set_cast(people, level);
    if (!pc_build_walk_map(&people->map, level, network, w)) {
        return people->map.full;
    }
    if (people->walker_count < people->cast_count && !_pc_find_beaches(w)) {
        return "too many places on the beaches";
    }
    return add_kitchens(people, level) ? NULL : "too many kitchens";
}
