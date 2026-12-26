/*
 * The areas and paths over a point, and the walls of the quays. The ground's
 * bake calls these per texel.
 */
#include <math.h>

#include "bake_internal.h"
#include "level_internal.h"

/* How near a wall is told: as far as it is painted, and a block more. */
#define WALL_REACH (_PC_WALL_IN + 5.0f)
#define BEYOND 4.0f /* past a quay's edge, to see if it is water */

/* False if the path is too far away. */
static bool find_strip(PC_STRIP *strip, const PC_ROAD_NETWORK *network,
                       const PC_SHAPE_CURVE *path, float x, float y)
{
    const PC_ROAD_SAMPLE *last =
        network->samples + path->first + path->count - 1;
    _PC_NEAREST best;
    float length, past;

    if (!_pc_find_side(&best, network, path, x, y, path->reach)) {
        return false;
    }
    length = fmaxf(hypotf(best.forward[0], best.forward[1]), 1e-6f);
    strip->path = path;
    strip->right[0] = -best.forward[1] / length;
    strip->right[1] = best.forward[0] / length;
    strip->along = best.along;
    strip->across = best.right ? best.offset : -best.offset;
    strip->length = path->closed ? _PC_FAR : last->distance;
    if (!path->closed &&
        (best.along <= 0.0f || best.along >= last->distance)) {
        /* Off its ends, which are square: straight on. */
        past = (best.away[0] * best.forward[0] +
                best.away[1] * best.forward[1]) / length;
        strip->along += past;
        strip->across = best.away[0] * strip->right[0] +
                        best.away[1] * strip->right[1];
    }
    return true;
}

/* Signed distance to the strip's outline: > 0 on it. */
static float get_edge(const PC_STRIP *strip)
{
    const float side = strip->path->half - fabsf(strip->across);
    const float end = strip->path->closed
                          ? _PC_FAR
                          : fminf(strip->along, strip->length - strip->along);

    return side > 0.0f && end > 0.0f
               ? fminf(side, end)
               : -hypotf(fminf(side, 0.0f), fminf(end, 0.0f));
}

/* The last path over the point, or NULL; planks: also of piers. */
static const PC_SHAPE_CURVE *find_path(const PC_ROAD_NETWORK *network, float x,
                                       float y, bool planks)
{
    PC_STRIP strip;
    int i;

    for (i = network->cover_count - 1; i >= 0; i--) {
        const PC_SHAPE_CURVE *c = &network->covers[i];

        if (c->half > 0.0f && (planks || c->surface != PC_SURFACE_PLANKS) &&
            find_strip(&strip, network, c, x, y) &&
            get_edge(&strip) > 0.0f) {
            return c;
        }
    }
    return NULL;
}

static void set_border(PC_SPOT *spot, const PC_ROAD_NETWORK *network,
                       const PC_SHAPE_CURVE *area, float x, float y)
{
    _PC_NEAREST best;

    if (_pc_find_side(&best, network, area, x, y, area->reach)) {
        const float length = fmaxf(best.offset, 1e-6f);

        spot->border = best.offset;
        spot->inward[0] = best.away[0] / length;
        spot->inward[1] = best.away[1] / length;
    }
}

const PC_SHAPE_CURVE *_pc_find_cover(PC_SPOT *spot,
                                     const PC_ROAD_NETWORK *network, float x,
                                     float y, float rx, float ry, int order,
                                     bool planks)
{
    int i;

    for (i = network->cover_count - 1; i >= 0; i--) {
        const PC_SHAPE_CURVE *c = &network->covers[i];
        const float px = c->exact ? x : rx, py = c->exact ? y : ry;
        PC_STRIP strip;

        if (c->order < order) {
            break;
        }
        if (!planks && c->surface == PC_SURFACE_PLANKS) {
            continue;
        }
        if (c->half > 0.0f) {
            if (find_strip(&strip, network, c, px, py) &&
                get_edge(&strip) > 0.0f) {
                spot->strip = strip;
                return c;
            }
        } else if (spot->shore > 0.0f && _pc_is_inside(network, c, px, py)) {
            if (c->stone) {
                set_border(spot, network, c, x, y);
            }
            return c;
        }
    }
    return NULL;
}

/* True if past the quay's nearest edge there is water, and nothing over it. */
static bool is_over_water(const PC_STRIP *strip,
                          const PC_ROAD_NETWORK *network, float edge, float x,
                          float y, float *along)
{
    const float side = strip->path->half - fabsf(strip->across);
    const float out = edge + BEYOND;
    PC_VEC2 way = {strip->right[0], strip->right[1]};
    PC_ROAD_HIT road;
    PC_SPOT past = {0};
    float sign = strip->across < 0.0f ? -1.0f : 1.0f;

    *along = strip->along;
    if (side > edge) { /* an end is nearer */
        way[0] = strip->right[1];
        way[1] = -strip->right[0];
        sign = strip->along < strip->length / 2.0f ? -1.0f : 1.0f;
        *along = strip->across;
    }
    x += way[0] * sign * out;
    y += way[1] * sign * out;
    _pc_find_shore(&past, network, x, y);
    if (past.shore > 0.0f || find_path(network, x, y, true) != NULL) {
        return false;
    }
    pc_find_road(&road, network, x, y);

    return road.roads == 0;
}

void _pc_find_wall(PC_SPOT *spot, const PC_ROAD_NETWORK *network, float x,
                   float y)
{
    int i;

    if (spot->strip.path != NULL) {
        const float edge = get_edge(&spot->strip);

        if (spot->surface == PC_SURFACE_QUAY && edge < WALL_REACH &&
            is_over_water(&spot->strip, network, edge, x, y,
                          &spot->wall_along)) {
            spot->wall = edge;
        }
        return;
    }
    if (spot->shore > 0.0f) {
        return;
    }
    for (i = 0; i < network->cover_count; i++) {
        const PC_SHAPE_CURVE *c = &network->covers[i];
        PC_STRIP strip;

        if (c->surface == PC_SURFACE_QUAY && c->half > 0.0f &&
            find_strip(&strip, network, c, x, y)) {
            const float edge = get_edge(&strip);

            if (edge > -WALL_REACH && edge > spot->wall) {
                spot->wall = edge;
                spot->wall_along = c->half < fabsf(strip.across)
                                       ? strip.along
                                       : strip.across;
            }
        }
    }
    spot->shadow = spot->shadow ||
                   find_path(network, x - PC_SHADOW, y - PC_SHADOW,
                             !network->bare) != NULL;
}
