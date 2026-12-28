/* The nearest road to a point. The ground's bake calls it per texel. */
#include <math.h>

#include "level_internal.h"

#define NO_ROAD 1e6f /* the edge distance with no road near */

/*
 * Samples are at most a step apart, so from one at distance d nothing nearer
 * than the best can come for (d - best) / step samples: those are skipped.
 */
void _pc_find_nearest(_PC_NEAREST *best, const _PC_POLYLINE *line, float x,
                      float y)
{
    int i = 0;

    while (i < line->count - 1) {
        const PC_ROAD_SAMPLE *s = &line->samples[i];
        const float *run = line->runs[i / PC_ROAD_RUN];
        const float px = x - s->x, py = y - s->y;
        float d, sx, sy, square, dot, t, dx, dy;
        int skip;

        if (x < run[0] - best->offset || x > run[2] + best->offset ||
            y < run[1] - best->offset || y > run[3] + best->offset) {
            i = (i / PC_ROAD_RUN + 1) * PC_ROAD_RUN;
            continue;
        }
        d = sqrtf(px * px + py * py);
        skip = (int)((d - best->offset) / line->step);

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
            best->segment = i;
        }
        i++;
    }
}

static float get_end(const _PC_NEAREST *best)
{
    const PC_ROAD_PATH *path = best->path;
    const float length = path->samples[path->count - 1].distance;

    return path->closed ? NO_ROAD : fminf(best->along, length - best->along);
}

static const PC_BRIDGE *get_bridge(const PC_ROAD_PATH *path, float along)
{
    int i;

    for (i = 0; i < path->bridge_count; i++) {
        if (along >= path->bridges[i].from && along <= path->bridges[i].to) {
            return &path->bridges[i];
        }
    }
    return NULL;
}

static float get_length(const PC_VEC2 v)
{
    return fmaxf(sqrtf(v[0] * v[0] + v[1] * v[1]), 1e-6f);
}

static void take_road(PC_ROAD_HIT *hit, const _PC_NEAREST *best)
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
    hit->bridge = get_bridge(path, best->along);
}

/* How the nearest road stands to the second one. */
static void take_other(PC_ROAD_HIT *hit, const _PC_NEAREST *best,
                       const _PC_NEAREST *other)
{
    const float dot = other->away[0] * best->forward[0] +
                      other->away[1] * best->forward[1];

    /* Its end is told from this road's centerline, the same across it. */
    _PC_NEAREST middle = *other;

    middle.along -= (best->away[0] * other->forward[0] +
                     best->away[1] * other->forward[1]) /
                    get_length(other->forward);
    hit->other_end = get_end(&middle);
    hit->ahead = -dot / (get_length(other->away) * get_length(best->forward));
}

void pc_find_road(PC_ROAD_HIT *hit, const PC_ROAD_NETWORK *network, float x,
                  float y)
{
    _PC_NEAREST first = {.path = NULL}, second = {.path = NULL};
    int r;

    *hit = (PC_ROAD_HIT){0};
    hit->edge = hit->other = NO_ROAD;
    hit->offset = hit->end = hit->other_end = NO_ROAD;
    for (r = 0; r < network->count; r++) {
        const PC_ROAD_PATH *path = &network->paths[r];
        const float half = path->width / 2.0f;
        const float limit = half + _PC_ROAD_NEAR;
        _PC_NEAREST best = {.offset = limit, .path = path};
        _PC_POLYLINE line;
        float edge;

        /* Most roads of a city are nowhere near. */
        if (x < path->min_x - limit || x > path->max_x + limit ||
            y < path->min_y - limit || y > path->max_y + limit) {
            continue;
        }
        line = (_PC_POLYLINE){path->samples, path->runs, path->count,
                          PC_ROAD_SAMPLE_STEP};
        _pc_find_nearest(&best, &line, x, y);
        if (!(best.offset < limit)) {
            continue;
        }
        edge = best.offset - half;
        hit->roads += edge < 0.0f;
        /* Past a T the edge is the other road's, but it is a junction. */
        if (edge < hit->edge && !_pc_is_past_tee(&best, x, y)) {
            if (hit->edge < hit->other) {
                hit->other = hit->edge;
                second = first;
            }
            hit->edge = edge;
            first = best;
        } else if (edge < hit->other) {
            hit->other = edge;
            second = best;
        }
    }
    if (hit->edge >= 0.0f) {
        hit->roads = 0;
    }
    if (first.path == NULL) {
        hit->other = NO_ROAD;
        return;
    }
    take_road(hit, &first);
    if (second.path != NULL) {
        take_other(hit, &first, &second);
    }
}
