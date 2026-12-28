/*
 * Where there is room to walk, and places along a walk, whose points are not
 * all evenly spaced.
 */
#include <math.h>
#include <string.h>

#include "level_internal.h"
#include "people_internal.h"

#define CLEAR 4.0f     /* px from what stands: a person's radius */
#define MAX_TRACE 1024 /* points of one walk */
/* In percent of the level's people: a third in the city, half that was in
 * the suburbs' sidewalks and on the grass. walk_room.c knows GREEN_WEIGHT. */
#define PAVED_WEIGHT 33
#define SIDEWALK_WEIGHT 10
#define GREEN_WEIGHT 5

/*
 * Lamps and traffic lights stand at 5 px: 14 is behind them. Tree pots at 13:
 * 25 is behind, and 1.5 before them, for where a wall leaves no way behind.
 * There a person's circle reaches the road: aside must not take it farther.
 */
const float _pc_walk_outs[_PC_WALK_OUTS] = {10.0f, 14.0f, 4.0f, 25.0f, 32.0f,
                                            1.5f};

void pc_get_walk_point(const PC_WALK_MAP *map, int walk, float along,
                       PC_VEC2 point, PC_VEC2 way)
{
    const PC_WALK *w = &map->walks[walk];
    const PC_VEC2 *p = &map->points[w->first];
    float length, dx, dy, t;
    int i = 0;

    along = fmaxf(along, 0.0f);
    for (;;) {
        dx = p[i + 1][0] - p[i][0];
        dy = p[i + 1][1] - p[i][1];
        length = hypotf(dx, dy);
        if (along <= length || i == w->count - 2) {
            break;
        }
        along -= length;
        i++;
    }
    t = length > 0.0f ? fminf(along / length, 1.0f) : 0.0f;
    point[0] = p[i][0] + dx * t;
    point[1] = p[i][1] + dy * t;
    way[0] = length > 0.0f ? dx / length : 1.0f;
    way[1] = length > 0.0f ? dy / length : 0.0f;
}

bool _pc_is_walk_ground(const _PC_WALKER *b, float x, float y)
{
    PC_SPOT spot;

    pc_get_level_spot(&spot, b->level, b->network, x, y);

    return spot.road.roads == 0 && spot.building == NULL && !spot.bridge &&
           spot.road.bridge == NULL && (!b->level->sea || spot.shore > 0.0f) &&
           spot.terrain != PC_TERRAIN_WATER && spot.terrain != PC_TERRAIN_SEA;
}

uint8_t _pc_weigh_walk(const _PC_WALKER *b, float x, float y)
{
    PC_SPOT spot;

    pc_get_level_spot(&spot, b->level, b->network, x, y);

    return spot.sidewalk ? SIDEWALK_WEIGHT
           : spot.paved  ? PAVED_WEIGHT
                         : GREEN_WEIGHT;
}

bool _pc_is_walk_clear(const _PC_WALKER *b, float x, float y)
{
    const PC_VEC2 point = {x, y};
    PC_HIT_REF near;

    return _pc_is_walk_ground(b, x, y) &&
           _pc_find_obstacles(b->world, point, CLEAR, &near, 1) == 0;
}
