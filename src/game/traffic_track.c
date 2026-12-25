/* A track's points: evenly spaced, each with the speed its curve allows. */
#include <math.h>

#include "traffic_internal.h"

/* pixels/s^2 sideways, 4 m/s^2: 40 pixels/s in the tightest turn. */
#define SIDEWAYS 36.0f
#define SLOWEST 25.0f /* pixels/s */

void _pc_add_line_point(_PC_LINE *line, float x, float y)
{
    if (line->count < _PC_MAX_LINE) {
        line->points[line->count][0] = x;
        line->points[line->count][1] = y;
        line->count++;
    }
}

static float get_length(const _PC_LINE *line)
{
    float length = 0.0f;
    int i;

    for (i = 1; i < line->count; i++) {
        length += hypotf(line->points[i][0] - line->points[i - 1][0],
                         line->points[i][1] - line->points[i - 1][1]);
    }
    return length;
}

static void space_points(PC_TRACK_POINT *points, int count,
                         const _PC_LINE *line, float step)
{
    float walked = 0.0f;
    int i, k = 1;

    for (i = 0; i < count; i++) {
        for (;;) {
            const float *a = line->points[k - 1], *b = line->points[k];
            const float piece = hypotf(b[0] - a[0], b[1] - a[1]);

            if (walked + piece >= (float)i * step || k == line->count - 1) {
                const float t =
                    piece > 0.0f ? ((float)i * step - walked) / piece : 0.0f;

                points[i].x = a[0] + (b[0] - a[0]) * t;
                points[i].y = a[1] + (b[1] - a[1]) * t;
                break;
            }
            walked += piece;
            k++;
        }
    }
    points[count - 1].x = line->points[line->count - 1][0];
    points[count - 1].y = line->points[line->count - 1][1];
}

/* The turn at each point, over a step, gives the radius. */
static void set_speeds(PC_TRACK_POINT *p, int count, float step, float limit)
{
    int i;

    for (i = 0; i < count; i++) {
        p[i].speed = limit;
    }
    for (i = 1; i < count - 1; i++) {
        const float ax = p[i].x - p[i - 1].x, ay = p[i].y - p[i - 1].y;
        const float bx = p[i + 1].x - p[i].x, by = p[i + 1].y - p[i].y;
        const float turn = fabsf(atan2f(ax * by - ay * bx, ax * bx + ay * by));
        const float safe = sqrtf(SIDEWAYS * step / fmaxf(turn, 1e-4f));

        p[i].speed = fmaxf(fminf(limit, safe), SLOWEST);
    }
    if (count > 2) {
        p[0].speed = p[1].speed;
        p[count - 1].speed = p[count - 2].speed;
    }
}

PC_TRACK *_pc_add_track(PC_TRAFFIC_MAP *map, const _PC_LINE *line,
                        float limit)
{
    static const PC_TRACK none;
    const float length = get_length(line);
    const int count = (int)ceilf(length / PC_TRACK_STEP) + 1;
    PC_TRACK_POINT *points = &map->points[map->point_count];
    PC_TRACK *track = &map->tracks[map->track_count];

    if (line->count == _PC_MAX_LINE) {
        map->full = "a lane between two junctions is too long";
    } else if (map->track_count == PC_MAX_TRACKS) {
        map->full = "too many lanes and turns";
    } else if (map->point_count + count > PC_MAX_TRACK_POINTS) {
        map->full = "the lanes and turns are too long in all";
    }
    if (map->full != NULL || line->count < 2 || !(length > 1.0f)) {
        return NULL;
    }
    *track = none;
    track->first = (uint16_t)map->point_count;
    track->count = (uint16_t)count;
    track->length = length;
    track->step = length / (float)(count - 1);
    space_points(points, count, line, track->step);
    set_speeds(points, count, track->step, limit);
    map->point_count += count;
    map->track_count++;

    return track;
}

void pc_get_track_point(const PC_TRAFFIC_MAP *map, int track, float along,
                        PC_VEC2 point, PC_VEC2 direction)
{
    const PC_TRACK *t = &map->tracks[track];
    const int last = t->count - 2;
    int i = (int)(along / t->step);
    const PC_TRACK_POINT *p;
    float length;

    i = i < 0 ? 0 : i > last ? last : i;
    p = &map->points[t->first + i];
    length = hypotf(p[1].x - p->x, p[1].y - p->y);
    direction[0] = (p[1].x - p->x) / length;
    direction[1] = (p[1].y - p->y) / length;
    along = along / t->step - (float)i;
    point[0] = p->x + (p[1].x - p->x) * along;
    point[1] = p->y + (p[1].y - p->y) * along;
}
