/* Which turns of a junction cross or come too near. */
#include <math.h>

#include "traffic_internal.h"

/* Pixels between the middles of two vehicles that pass; 16 is touching. */
#define ROOM 18.0f
#define BEND_ROOM 26.0f /* if either turns: its ends sweep more */
#define BEND 0.95f      /* cosine between a turn's ends */

static float get_square_distance(const PC_TRACK_POINT *p,
                                 const PC_TRACK_POINT *s)
{
    const float dx = s[1].x - s->x, dy = s[1].y - s->y;
    const float px = p->x - s->x, py = p->y - s->y;
    const float t = fminf(
        fmaxf((px * dx + py * dy) / (dx * dx + dy * dy), 0.0f), 1.0f);
    const float x = px - t * dx, y = py - t * dy;

    return x * x + y * y;
}

/* True if a point of a comes within room of b. */
static bool is_near(const PC_TRAFFIC_MAP *map, const PC_TRACK *a,
                    const PC_TRACK *b, float room)
{
    int i, k;

    for (i = 0; i < a->count; i++) {
        for (k = 0; k < b->count - 1; k++) {
            if (get_square_distance(&map->points[a->first + i],
                                    &map->points[b->first + k]) <
                room * room) {
                return true;
            }
        }
    }
    return false;
}

static bool is_bend(const PC_TRAFFIC_MAP *map, int track)
{
    PC_VEC2 at, from, to;

    pc_get_track_point(map, track, 0.0f, at, from);
    pc_get_track_point(map, track, map->tracks[track].length, at, to);

    return from[0] * to[0] + from[1] * to[1] < BEND;
}

void _pc_find_conflicts(PC_TRAFFIC_MAP *map)
{
    int i, k;

    for (i = map->lane_count; i < map->track_count; i++) {
        for (k = i + 1; k < map->track_count; k++) {
            PC_TRACK *a = &map->tracks[i], *b = &map->tracks[k];
            float room;

            /* From the same lane one follows the other. */
            if (a->junction != b->junction || a->from == b->from) {
                continue;
            }
            room = is_bend(map, i) || is_bend(map, k) ? BEND_ROOM : ROOM;
            if (is_near(map, a, b, room) || is_near(map, b, a, room)) {
                a->conflicts |= (uint64_t)1 << b->turn;
                b->conflicts |= (uint64_t)1 << a->turn;
            }
        }
    }
}
