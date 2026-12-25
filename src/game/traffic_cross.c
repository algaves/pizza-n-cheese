/* Where the roads cross, and so where their lanes are cut. */
#include <math.h>

#include "traffic_internal.h"

/* How far before its start (as a fraction) and past its end a segment goes. */
static void get_reach(const PC_ROAD_PATH *path, int i, float *from, float *to)
{
    const PC_ROAD_SAMPLE *s = &path->samples[i];
    const float length = s[1].distance - s->distance;
    const float extra = path->width / 2.0f / length;

    *from = !path->closed && i == 0 ? -extra : 0.0f;
    *to = !path->closed && i == path->count - 2 ? 1.0f + extra : 1.0f;
}

static bool cross_segments(const PC_ROAD_PATH *a, int i, const PC_ROAD_PATH *b,
                           int k, _PC_CROSSING *out)
{
    const PC_ROAD_SAMPLE *p = &a->samples[i], *q = &b->samples[k];
    const float dx = p[1].x - p->x, dy = p[1].y - p->y;
    const float ex = q[1].x - q->x, ey = q[1].y - q->y;
    const float px = q->x - p->x, py = q->y - p->y;
    const float side = dx * ey - dy * ex;
    float s, t, from, to;

    if (fabsf(side) < 1e-6f) {
        return false;
    }
    s = (px * ey - py * ex) / side;
    t = (px * dy - py * dx) / side;
    get_reach(a, i, &from, &to);
    if (s < from || s >= to) {
        return false;
    }
    get_reach(b, k, &from, &to);
    if (t < from || t >= to) {
        return false;
    }
    out->at[0] = p->distance + s * (p[1].distance - p->distance);
    out->at[1] = q->distance + t * (q[1].distance - q->distance);
    out->center[0] = p->x + s * dx;
    out->center[1] = p->y + s * dy;

    return true;
}

/* False if the box of a, grown by both widths, does not reach that of b. */
static bool may_cross(const PC_ROAD_PATH *a, const PC_ROAD_PATH *b)
{
    const float reach = a->width + b->width;

    return a->min_x - reach < b->max_x && b->min_x - reach < a->max_x &&
           a->min_y - reach < b->max_y && b->min_y - reach < a->max_y;
}

/* True if segment i of a, drawn out by extra, may touch a run of b. */
static bool is_run_near(const PC_ROAD_PATH *a, int i, const float *run,
                        float extra)
{
    const PC_ROAD_SAMPLE *s = &a->samples[i];

    return fminf(s[0].x, s[1].x) - extra <= run[2] &&
           fmaxf(s[0].x, s[1].x) + extra >= run[0] &&
           fminf(s[0].y, s[1].y) - extra <= run[3] &&
           fmaxf(s[0].y, s[1].y) + extra >= run[1];
}

int _pc_find_crossings(const PC_ROAD_NETWORK *network, _PC_CROSSING *out,
                       int max)
{
    int a, b, i, k, count = 0;

    for (a = 0; a < network->count; a++) {
        for (b = a + 1; b < network->count; b++) {
            const PC_ROAD_PATH *p = &network->paths[a];
            const PC_ROAD_PATH *q = &network->paths[b];
            _PC_CROSSING found = {{a, b}, {0.0f, 0.0f}, {0.0f, 0.0f}};

            for (i = 0; may_cross(p, q) && i < p->count - 1; i++) {
                for (k = 0; k < q->count - 1; k++) {
                    if (k % PC_ROAD_RUN == 0 &&
                        !is_run_near(p, i, q->runs[k / PC_ROAD_RUN],
                                     (p->width + q->width) / 2.0f + 1.0f)) {
                        k += PC_ROAD_RUN - 1;
                        continue;
                    }
                    if (!cross_segments(p, i, q, k, &found)) {
                        continue;
                    }
                    if (count == max) {
                        return -1;
                    }
                    out[count++] = found;
                }
            }
        }
    }
    return count;
}
