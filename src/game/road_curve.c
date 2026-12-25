/* Roads as polylines along centripetal Catmull-Rom curves. */
#include <math.h>
#include <string.h>

#include "pc/level.h"

#include "level_internal.h"

/* A span's cubic: start, end and the tangents there over t in [0, 1]. */
typedef struct SPAN {
    PC_VEC2 from, to, leave, arrive;
} SPAN;

/* False when the path is full. */
static bool add_sample(PC_ROAD_PATH *path, const PC_VEC2 p)
{
    PC_ROAD_SAMPLE *s = &path->samples[path->count];

    if (path->count >= PC_MAX_ROAD_SAMPLES) {
        return false;
    }
    s->x = p[0];
    s->y = p[1];
    s->distance = path->count == 0
                      ? 0.0f
                      : s[-1].distance + hypotf(p[0] - s[-1].x, p[1] - s[-1].y);
    path->count++;

    return true;
}

/* The point before or after the ends: around a loop, else mirrored. */
static void get_point(const PC_ROAD *road, int i, PC_VEC2 p)
{
    const int n = road->count;
    const int end = i < 0 ? 0 : n - 1;
    const int next = i < 0 ? 1 : n - 2;

    if (road->closed || (i >= 0 && i < n)) {
        memcpy(p, road->points[(i + n) % n], sizeof(PC_VEC2));
        return;
    }
    p[0] = 2.0f * road->points[end][0] - road->points[next][0];
    p[1] = 2.0f * road->points[end][1] - road->points[next][1];
}

/* Square root of the distance; never 0, as points may repeat. */
static float get_knot(const PC_VEC2 a, const PC_VEC2 b)
{
    return fmaxf(sqrtf(hypotf(b[0] - a[0], b[1] - a[1])), 1e-3f);
}

static void init_span(SPAN *span, const PC_ROAD *road, int i)
{
    PC_VEC2 a, b, c, d;
    float before, inside, after;
    int k;

    get_point(road, i - 1, a);
    get_point(road, i, b);
    get_point(road, i + 1, c);
    get_point(road, i + 2, d);
    before = get_knot(a, b);
    inside = get_knot(b, c);
    after = get_knot(c, d);
    for (k = 0; k < 2; k++) {
        const float slope = (c[k] - b[k]) / inside;

        span->from[k] = b[k];
        span->to[k] = c[k];
        span->leave[k] = inside * ((b[k] - a[k]) / before + slope -
                                   (c[k] - a[k]) / (before + inside));
        span->arrive[k] = inside * (slope + (d[k] - c[k]) / after -
                                    (d[k] - b[k]) / (inside + after));
    }
}

static void get_span_point(const SPAN *span, float t, PC_VEC2 p)
{
    const float s = 1.0f - t;
    int k;

    for (k = 0; k < 2; k++) {
        p[k] =
            s * s * ((1.0f + 2.0f * t) * span->from[k] + t * span->leave[k]) +
            t * t * ((3.0f - 2.0f * t) * span->to[k] - s * span->arrive[k]);
    }
}

/* Walks the span in steps of about a pixel, keeping few enough of them. */
static bool add_span(PC_ROAD_PATH *path, const SPAN *span)
{
    const int steps = 8 + (int)hypotf(span->to[0] - span->from[0],
                                      span->to[1] - span->from[1]);
    PC_VEC2 last = {span->from[0], span->from[1]}, p;
    int i;

    for (i = 1; i < steps; i++) {
        const PC_ROAD_SAMPLE *s = &path->samples[path->count - 1];

        get_span_point(span, (float)i / (float)steps, p);
        if (hypotf(p[0] - s->x, p[1] - s->y) > PC_ROAD_SAMPLE_STEP - 1.0f &&
            !add_sample(path, last)) {
            return false;
        }
        memcpy(last, p, sizeof(last));
    }

    return add_sample(path, last) && add_sample(path, span->to);
}

bool pc_build_road_network(PC_ROAD_NETWORK *network, const PC_LEVEL *level)
{
    int r, i;

    network->count = 0;
    for (r = 0; r < level->road_count; r++) {
        const PC_ROAD *road = &level->roads[r];
        const int spans = road->closed ? road->count : road->count - 1;
        PC_ROAD_PATH *path;
        SPAN span;

        if (road->count < 2) {
            continue;
        }
        path = &network->paths[network->count++];
        path->width = road->width;
        path->closed = road->closed;
        path->type = road->type;
        path->parking = road->parking;
        path->lanes = road->lanes > 0 ? road->lanes : 2;
        path->oneway = road->oneway;
        path->count = 0;
        add_sample(path, road->points[0]);
        for (i = 0; i < spans; i++) {
            init_span(&span, road, i);
            if (!add_span(path, &span)) {
                path->closed = false; /* too long: it ends here */
                _pc_set_road_bounds(path);
                return false;
            }
        }
        _pc_set_road_bounds(path);
    }
    return true;
}
