/* The nearest road to a point. The ground's bake calls it per texel. */
#include <math.h>

#include "level_internal.h"

#define NO_ROAD 1e6f /* the edge distance with no road near */

typedef struct NEAREST {
    float offset; /* only roads nearer than this count */
    float along;
    bool right;
    PC_VEC2 away, forward; /* to the point, and along the road; any length */
    const PC_ROAD_PATH *path;
} NEAREST;

/*
 * Samples are at most a step apart, so from one at distance d nothing nearer
 * than the best can come for (d - best) / step samples: those are skipped.
 */
static void find_nearest(NEAREST *best, const PC_ROAD_PATH *path, float x,
                         float y)
{
    int i = 0;

    while (i < path->count - 1) {
        const PC_ROAD_SAMPLE *s = &path->samples[i];
        const float *run = path->runs[i / PC_ROAD_RUN];
        const float px = x - s->x, py = y - s->y;
        float d, sx, sy, square, dot, t, dx, dy;
        int skip;

        if (x < run[0] - best->offset || x > run[2] + best->offset ||
            y < run[1] - best->offset || y > run[3] + best->offset) {
            i = (i / PC_ROAD_RUN + 1) * PC_ROAD_RUN;
            continue;
        }
        d = sqrtf(px * px + py * py);
        skip = (int)((d - best->offset) / PC_ROAD_SAMPLE_STEP);

        if (skip > 0) {
            i += skip;
            continue;
        }
        sx = s[1].x - s->x;
        sy = s[1].y - s->y;
        square = sx * sx + sy * sy;
        dot = px * sx + py * sy;
        t = dot <= 0.0f ? 0.0f : dot >= square ? 1.0f : dot / square;
        dx = px - t * sx;
        dy = py - t * sy;
        if (dx * dx + dy * dy < best->offset * best->offset) {
            best->offset = sqrtf(dx * dx + dy * dy);
            best->along = s->distance + t * (s[1].distance - s->distance);
            best->right = sx * py - sy * px > 0.0f; /* y points down */
            best->away[0] = dx;
            best->away[1] = dy;
            best->forward[0] = sx;
            best->forward[1] = sy;
        }
        i++;
    }
}

static float get_end(const NEAREST *best)
{
    const PC_ROAD_PATH *path = best->path;
    const float length = path->samples[path->count - 1].distance;

    return path->closed ? NO_ROAD : fminf(best->along, length - best->along);
}

static float get_length(const PC_VEC2 v)
{
    return fmaxf(sqrtf(v[0] * v[0] + v[1] * v[1]), 1e-6f);
}

static void take_road(PC_ROAD_HIT *hit, const NEAREST *best)
{
    const PC_ROAD_PATH *path = best->path;
    const float length = get_length(best->away);

    hit->offset = best->offset;
    hit->along = best->along;
    hit->right = best->right;
    hit->half = path->width / 2.0f;
    hit->end = get_end(best);
    hit->away[0] = best->away[0] / length;
    hit->away[1] = best->away[1] / length;
    hit->type = path->type;
    hit->parking = path->parking;
    hit->lanes = path->lanes;
    hit->oneway = path->oneway;
}

/* How the nearest road stands to the second one. */
static void take_other(PC_ROAD_HIT *hit, const NEAREST *best,
                       const NEAREST *other)
{
    const float dot = other->away[0] * best->forward[0] +
                      other->away[1] * best->forward[1];

    /* Its end is told from this road's centerline, the same across it. */
    NEAREST middle = *other;

    middle.along -= (best->away[0] * other->forward[0] +
                     best->away[1] * other->forward[1]) /
                    get_length(other->forward);
    hit->other_end = get_end(&middle);
    hit->ahead = -dot / (get_length(other->away) * get_length(best->forward));
}

void pc_find_road(PC_ROAD_HIT *hit, const PC_ROAD_NETWORK *network, float x,
                  float y)
{
    NEAREST first = {.path = NULL}, second = {.path = NULL};
    int r;

    *hit = (PC_ROAD_HIT){0};
    hit->edge = hit->other = NO_ROAD;
    hit->offset = hit->end = hit->other_end = NO_ROAD;
    for (r = 0; r < network->count; r++) {
        const PC_ROAD_PATH *path = &network->paths[r];
        const float half = path->width / 2.0f;
        const float limit = half + _PC_ROAD_NEAR;
        NEAREST best = {.offset = limit, .path = path};
        float edge;

        /* Most roads of a city are nowhere near. */
        if (x < path->min_x - limit || x > path->max_x + limit ||
            y < path->min_y - limit || y > path->max_y + limit) {
            continue;
        }
        find_nearest(&best, path, x, y);
        if (!(best.offset < limit)) {
            continue;
        }
        edge = best.offset - half;
        hit->roads += edge < 0.0f;
        if (edge < hit->edge) {
            hit->other = hit->edge;
            hit->edge = edge;
            second = first;
            first = best;
        } else if (edge < hit->other) {
            hit->other = edge;
            second = best;
        }
    }
    if (first.path != NULL) {
        take_road(hit, &first);
    }
    if (second.path != NULL) {
        take_other(hit, &first, &second);
    }
}
