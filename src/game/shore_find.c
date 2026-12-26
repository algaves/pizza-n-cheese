/*
 * Which side of a closed curve a point is on, and how far from the shore. The
 * ground's bake calls these per texel.
 */
#include <math.h>

#include "bake_internal.h"
#include "level_internal.h"

#define SAND_WET 28.0f      /* pixels, on a wide beach */
#define SAND_WET_PART 0.15f /* of a narrow one: about 10 at a cove */
#define LEAST_BEACH 12.0f   /* under it the coast is a sea wall */

static _PC_POLYLINE get_line(const PC_ROAD_NETWORK *network,
                             const PC_SHAPE_CURVE *c)
{
    const _PC_POLYLINE line = {
        network->samples + c->first,
        (const float (*)[4])(network->runs + c->first / PC_ROAD_RUN), c->count,
        PC_SHAPE_SAMPLE_STEP};

    return line;
}

static bool is_in_box(const PC_SHAPE_CURVE *c, float x, float y, float reach)
{
    return x >= c->box[0] - reach && x <= c->box[2] + reach &&
           y >= c->box[1] - reach && y <= c->box[3] + reach;
}

bool _pc_find_side(_PC_NEAREST *best, const PC_ROAD_NETWORK *network,
                   const PC_SHAPE_CURVE *c, float x, float y, float limit)
{
    const _PC_POLYLINE line = get_line(network, c);

    if (c->count == 0 || !is_in_box(c, x, y, limit)) {
        return false;
    }
    best->offset = limit;
    _pc_find_nearest(best, &line, x, y);

    return best->offset < limit;
}

/*
 * Counts how often the curve crosses the line from the point to the right. A
 * run that is all to the right does so an odd number of times if its ends are
 * on both sides of the line: only the few that hold the point are walked.
 */
bool _pc_is_inside(const PC_ROAD_NETWORK *network, const PC_SHAPE_CURVE *c,
                   float x, float y)
{
    const _PC_POLYLINE line = get_line(network, c);
    bool inside = false;
    int i, k;

    if (c->count == 0) {
        return true;
    }
    if (!is_in_box(c, x, y, 0.0f)) {
        return false;
    }
    for (i = 0; i < c->count - 1; i += PC_ROAD_RUN) {
        const float *run = line.runs[i / PC_ROAD_RUN];
        const int end = i + PC_ROAD_RUN < c->count - 1 ? i + PC_ROAD_RUN
                                                       : c->count - 1;

        if (y < run[1] || y > run[3] || x > run[2]) {
            continue;
        }
        if (x < run[0]) {
            inside ^= (line.samples[i].y > y) != (line.samples[end].y > y);
            continue;
        }
        for (k = i; k < end; k++) {
            const PC_ROAD_SAMPLE *a = &line.samples[k], *b = a + 1;

            inside ^= (a->y > y) != (b->y > y) &&
                      x < (b->x - a->x) * (y - a->y) / (b->y - a->y) + a->x;
        }
    }
    return inside;
}

/* How far inland the point is, without the wandering, and the beach there. */
static float get_inland(const PC_ROAD_NETWORK *network,
                        const PC_SHAPE_CURVE *island, float x, float y,
                        float *beach, float *along)
{
    const float side =
        _pc_is_inside(network, island, x, y) ? 1.0f : -1.0f;
    _PC_NEAREST best;
    const PC_ROAD_SAMPLE *s;
    const float *beaches;
    float length;

    *beach = *along = 0.0f;
    if (!_pc_find_side(&best, network, island, x, y, island->reach)) {
        return side * _PC_FAR;
    }
    s = network->samples + island->first + best.segment;
    beaches = network->beaches + island->first + best.segment;
    length = fmaxf(s[1].distance - s->distance, 1e-6f);
    *beach = beaches[0] + (beaches[1] - beaches[0]) *
                              (best.along - s->distance) / length;

    *along = best.along;

    return side * best.offset;
}

void _pc_find_shore(PC_SPOT *spot, const PC_ROAD_NETWORK *network, float x,
                    float y)
{
    float beach = 0.0f, straight;
    int i;

    spot->shore = -_PC_FAR;
    spot->surface = PC_SURFACE_SAND;
    for (i = 0; i < network->island_count; i++) {
        float here, along;
        const float inland =
            get_inland(network, &network->islands[i], x, y, &here, &along);

        if (inland > spot->shore) {
            spot->shore = inland;
            spot->surface = network->islands[i].surface;
            beach = here;
            spot->shore_along = along;
            spot->district = i;
        }
    }
    /* A beach's line strays; a wall is built straight. */
    straight = fminf(beach / LEAST_BEACH, 1.0f);
    if (fabsf(spot->shore) < _PC_FAR) {
        spot->seawall = beach < LEAST_BEACH;
        spot->shore +=
            straight *
            ((pc_get_noise(x / 46.0f, y / 46.0f) - 0.5f) * 13.0f +
             (pc_get_noise(x / 11.0f + 40.0f, y / 11.0f) - 0.5f) * 4.0f);
    }
    spot->beach = spot->seawall ? 0.0f : beach;
    if (!spot->seawall && beach > 0.0f && spot->shore < beach) {
        spot->surface = PC_SURFACE_SAND;
        spot->wet = fminf(beach * SAND_WET_PART, SAND_WET);
    }
    spot->terrain = spot->shore > 0.0f ? pc_surfaces[spot->surface].terrain
                    : spot->shore > -PC_SHALLOWS ? PC_TERRAIN_WATER
                                                 : PC_TERRAIN_SEA;
}
