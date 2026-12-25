/* A vehicle's way: the tracks it will take, and what lies ahead on them. */
#include <math.h>

#include "traffic_internal.h"

uint32_t _pc_get_random(uint32_t *state)
{
    *state = *state * 1664525u + 1013904223u;
    return *state >> 16;
}

static uint16_t choose_next(PC_TRAFFIC_CAR *car, const PC_TRACK *track)
{
    const uint32_t which = _pc_get_random(&car->random) % track->next_count;

    /* A lane's turns follow each other; a turn has one exit. */
    return (uint16_t)(track->next + which);
}

void _pc_start_route(const PC_TRAFFIC_MAP *map, PC_TRAFFIC_CAR *car,
                     int track, float along)
{
    int i;

    car->route[0] = (uint16_t)track;
    car->along = along;
    for (i = 1; i < PC_MAX_ROUTE; i++) {
        car->route[i] = choose_next(car, &map->tracks[car->route[i - 1]]);
    }
}

bool _pc_follow_route(const PC_TRAFFIC_MAP *map, PC_TRAFFIC_CAR *car,
                      float *offset, float *turned)
{
    const float *center = car->vehicle.collider.center;
    const float length = map->tracks[car->route[0]].length;
    PC_VEC2 point, way;
    float dx, dy;
    int i;

    /* Twice: in a curve the first is a little off. */
    for (i = 0; i < 2; i++) {
        pc_get_track_point(map, car->route[0], car->along, point, way);
        dx = center[0] - point[0];
        dy = center[1] - point[1];
        car->along = fmaxf(car->along + dx * way[0] + dy * way[1], 0.0f);
    }
    *offset = way[0] * dy - way[1] * dx;
    *turned = remainderf(car->vehicle.collider.angle -
                             atan2f(way[1], way[0]) * _PC_DEGREES,
                         360.0f);
    if (car->along < length) {
        return false;
    }
    car->along -= length;
    for (i = 1; i < PC_MAX_ROUTE; i++) {
        car->route[i - 1] = car->route[i];
    }
    car->route[i - 1] = choose_next(car, &map->tracks[car->route[i - 2]]);

    return true;
}

int _pc_get_path(const PC_TRAFFIC_MAP *map, const PC_TRAFFIC_CAR *car,
                 float reach, _PC_PIECE *pieces)
{
    int leg = 0, count = 0;
    const PC_TRACK *track = &map->tracks[car->route[0]];
    int i = (int)(car->along / track->step);
    float start = (float)i * track->step - car->along;

    while (start < reach && count < _PC_MAX_PIECES) {
        const PC_TRACK_POINT *p = &map->points[track->first + i];
        _PC_PIECE *piece = &pieces[count++];

        piece->at[0] = p->x;
        piece->at[1] = p->y;
        piece->length = hypotf(p[1].x - p->x, p[1].y - p->y);
        piece->way[0] = (p[1].x - p->x) / piece->length;
        piece->way[1] = (p[1].y - p->y) / piece->length;
        piece->start = start;
        piece->speed = p->speed;
        start += track->step;
        if (++i >= track->count - 1) {
            if (++leg == PC_MAX_ROUTE) {
                break;
            }
            track = &map->tracks[car->route[leg]];
            i = 0;
        }
    }
    return count;
}
