/* The nearest road to a point. The ground's bake calls it per texel. */
#include <math.h>

#include "pc/level.h"

#define NO_ROAD 1e6f     /* the edge distance with no road near */
#define NEAR 48.0f       /* pixels: roads farther than this are not sought */

typedef struct NEAREST {
    float offset; /* only roads nearer than this count */
    float along;
    bool right;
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
        }
        i++;
    }
}

static void take_road(PC_ROAD_HIT *hit, const PC_ROAD_PATH *path,
                      const NEAREST *best)
{
    const float length = path->samples[path->count - 1].distance;

    hit->offset = best->offset;
    hit->along = best->along;
    hit->right = best->right;
    hit->half = path->width / 2.0f;
    hit->end = path->closed ? NO_ROAD
                            : fminf(best->along, length - best->along);
    hit->type = path->type;
    hit->parking = path->parking;
    hit->lanes = path->lanes;
    hit->oneway = path->oneway;
}

void pc_find_road(PC_ROAD_HIT *hit, const PC_ROAD_NETWORK *network, float x,
                  float y)
{
    int r;

    *hit = (PC_ROAD_HIT){0};
    hit->edge = hit->other = NO_ROAD;
    hit->offset = hit->end = NO_ROAD;
    for (r = 0; r < network->count; r++) {
        const PC_ROAD_PATH *path = &network->paths[r];
        const float half = path->width / 2.0f;
        const float limit = half + NEAR;
        NEAREST best = {limit, 0.0f, false};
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
            take_road(hit, path, &best);
        } else if (edge < hit->other) {
            hit->other = edge;
        }
    }
}
