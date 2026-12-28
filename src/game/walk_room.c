/* How far aside of a walk's points there is pavement: for walking abreast. */
#include <math.h>

#include "people_internal.h"

#define STEP 2.0f   /* px between the places tried, */
#define TRIES 7     /* and how many on each side */
#define EDGE 3.0f   /* px left to the road or the water */
#define SWEPT 5.0f  /* and more near a corner: who turns there */
#define NEAR 60.0f  /* px from it, passes close and would scare them */
#define GRASS 5    /* the weight of a walk without pavement */
#define ZEBRA 5     /* px to each side that a crossing is painted */

/*
 * The clear px on one side of a point; way is the walk's there, and edge what
 * is left to the road.
 */
static uint8_t measure(const _PC_WALKER *b, const float *at, const PC_VEC2 way,
                       float side, float edge)
{
    /* One who walks on a pavement stays on it, off the grass beside. */
    const bool paved = _pc_weigh_walk(b, at[0], at[1]) > GRASS;
    int i;

    for (i = 1; i <= TRIES; i++) {
        const float away = (float)i * STEP * side, past = away + edge * side;

        /* The room to a wall or a post is a person's own already. */
        if (!_pc_is_walk_clear(b, at[0] - way[1] * away,
                               at[1] + way[0] * away) ||
            !_pc_is_walk_ground(b, at[0] - way[1] * past,
                                at[1] + way[0] * past) ||
            (paved && _pc_weigh_walk(b, at[0] - way[1] * away,
                                     at[1] + way[0] * away) <= GRASS)) {
            break;
        }
    }
    return (uint8_t)((float)(i - 1) * STEP);
}

void _pc_measure_walks(_PC_WALKER *b)
{
    PC_WALK_MAP *map = b->map;
    int i, k, side;

    for (i = 0; i < map->walk_count; i++) {
        const PC_WALK *walk = &map->walks[i];
        float along = 0.0f;

        for (k = 0; k < walk->count; k++) {
            const int point = walk->first + k;
            const int from = k < walk->count - 1 ? point : point - 1;
            const float dx = map->points[from + 1][0] - map->points[from][0];
            const float dy = map->points[from + 1][1] - map->points[from][1];
            const float length = fmaxf(hypotf(dx, dy), 1e-6f);
            const PC_VEC2 way = {dx / length, dy / length};
            const float *at = map->points[point];
            const bool on_road =
                walk->crossing >= 0 && !_pc_is_walk_clear(b, at[0], at[1]);
            const bool turning =
                walk->crossing < 0 && fminf(along, walk->length - along) < NEAR;

            along += k < walk->count - 1 ? length : 0.0f;
            map->weight[point] = _pc_weigh_walk(b, at[0], at[1]);
            for (side = 0; side < 2; side++) {
                map->room[point][side] =
                    on_road ? ZEBRA
                            : measure(b, at, way, side == 0 ? -1.0f : 1.0f,
                                      EDGE + (turning ? SWEPT : 0.0f));
            }
        }
    }
}

/* The clear px to one side of a walk, so far along it. */
static float get_room(const PC_WALK_MAP *map, int walk, float along, int side)
{
    const PC_WALK *w = &map->walks[walk];
    const PC_VEC2 *p = &map->points[w->first];
    int i = 0;

    for (; i < w->count - 2; i++) {
        const float length =
            hypotf(p[i + 1][0] - p[i][0], p[i + 1][1] - p[i][1]);

        if (along <= length) {
            break;
        }
        along -= length;
    }
    return fminf(map->room[w->first + i][side],
                 map->room[w->first + i + 1][side]);
}

float _pc_fit_aside(const PC_WALK_MAP *map, int walk, float along, float aside)
{
    const float room = get_room(map, walk, along, aside > 0.0f);

    return fminf(fmaxf(aside, -room), room);
}
