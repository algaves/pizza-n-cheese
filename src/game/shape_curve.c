/* The islands, areas and paths of a level as polylines, in one pool. */
#include <math.h>

#include "bake_internal.h"
#include "level_internal.h"

#define ROOM 20.0f /* pixels past a path's side that are looked at */

/* As far as anything is told by the distance to its curve. */
static float get_reach(const PC_SHAPE *shape, bool island)
{
    float beach = 0.0f;
    int i;

    if (!island) {
        return shape->width > 0.0f ? shape->width / 2.0f + ROOM : ROOM;
    }
    for (i = 0; i < shape->count; i++) {
        beach = fmaxf(beach, shape->beach[i]);
    }
    return fmaxf(beach, _PC_OPEN_SEA) + _PC_SHORE_WANDER + ROOM;
}

/* The beach changes evenly along the samples from `from` on. */
static void set_beaches(PC_ROAD_NETWORK *network, const _PC_TRACE *trace,
                        int first, int from, float start, float end)
{
    const int last = trace->count - 1;
    const float low = trace->samples[from].distance;
    const float length = trace->samples[last].distance - low;
    int i;

    for (i = from; i <= last; i++) {
        const float t =
            length > 0.0f ? (trace->samples[i].distance - low) / length : 1.0f;

        network->beaches[first + i] = start + (end - start) * t;
    }
}

static bool build_shape(PC_ROAD_NETWORK *network, PC_SHAPE_CURVE *curve,
                        const PC_SHAPE *shape, bool island)
{
    const int first = network->sample_count;
    const int spans = shape->closed ? shape->count : shape->count - 1;
    _PC_TRACE trace = {shape->points,
                       shape->count,
                       shape->closed,
                       network->samples + first,
                       0,
                       PC_MAX_SHAPE_SAMPLES - first,
                       PC_SHAPE_SAMPLE_STEP};
    int i;

    for (i = 0; i < spans; i++) {
        const int from = trace.count > 0 ? trace.count - 1 : 0;

        if (!_pc_trace_span(&trace, i)) {
            return false;
        }
        if (island) {
            set_beaches(network, &trace, first, from, shape->beach[i],
                        shape->beach[(i + 1) % shape->count]);
        }
    }
    curve->surface = shape->surface;
    curve->half = shape->width / 2.0f;
    curve->closed = shape->closed;
    curve->stone = shape->stone;
    curve->exact = shape->stone || pc_surfaces[shape->surface].built ||
                   shape->surface == PC_SURFACE_ASPHALT;
    curve->order = shape->order;
    curve->reach = get_reach(shape, island);
    curve->first = first;
    curve->count = trace.count;
    _pc_set_bounds(trace.samples, trace.count, curve->box,
                   network->runs + first / PC_ROAD_RUN);
    /* The next one starts with a run of its own. */
    network->sample_count =
        (first + trace.count + PC_ROAD_RUN - 1) / PC_ROAD_RUN * PC_ROAD_RUN;

    return true;
}

bool _pc_build_shapes(PC_ROAD_NETWORK *network, const PC_LEVEL *level)
{
    int i;

    for (i = 0; i < level->island_count + level->cover_count; i++) {
        const bool island = i < level->island_count;
        const int k = island ? i : i - level->island_count;

        if (!build_shape(network,
                         island ? &network->islands[k] : &network->covers[k],
                         island ? &level->islands[k] : &level->covers[k],
                         island)) {
            network->sample_count = 0;
            return false;
        }
    }
    network->island_count = level->island_count;
    network->cover_count = level->cover_count;

    return true;
}
