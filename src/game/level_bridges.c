/* Where the roads go over the sea. Sizes in pixels. */
#include <math.h>

#include "level_internal.h"

#define STEP 4.0f
#define ISLET 40.0f  /* land no longer than this does not end a bridge */
#define GAP 24.0f    /* nor does this end the water at a rail's foot */
#define ANCHOR 8.0f  /* that a rail starts before the water */
#define ACROSS (PC_RAIL_WIDTH / 2.0f) /* the rail's middle, from the edge */

typedef struct SURVEY {
    const PC_LEVEL *level;
    const PC_ROAD_NETWORK *network;
    const PC_ROAD_PATH *path;
    float length;
} SURVEY;

/* Water beside the road's centerline, `right` pixels to its right. */
static bool is_wet(const SURVEY *s, float along, float right)
{
    PC_VEC2 at;

    _pc_get_road_place(s->path, along, right, at);

    return _pc_is_water(s->level, s->network, at[0], at[1]);
}

/*
 * Where a rail ends, near the bridge's end: as far by way, 1 or -1, as there is
 * water at its foot. It is sought the road's width each way.
 */
static float find_side_end(const SURVEY *s, float end, float way, float right)
{
    const float most = s->path->width;
    float last = -most, d;

    for (d = -most; d <= most && d <= last + GAP; d += STEP) {
        if (is_wet(s, end + d * way, right)) {
            last = d;
        }
    }
    return fminf(fmaxf(end + (last + ANCHOR) * way, 0.0f), s->length);
}

/* The whole bridge, from where its centerline is over the sea. */
static void set_bridge(PC_BRIDGE *bridge, const SURVEY *s, float from,
                       float to)
{
    int side;

    bridge->from = from;
    bridge->to = to;
    bridge->clear = false;
    for (side = 0; side < 2; side++) {
        const float right =
            (side == 0 ? -1.0f : 1.0f) * (s->path->width / 2.0f + ACROSS);
        float *rail = bridge->rails[side];

        rail[0] = find_side_end(s, from, -1.0f, right);
        rail[1] = find_side_end(s, to, 1.0f, right);
        bridge->from = fminf(bridge->from, rail[0]);
        bridge->to = fmaxf(bridge->to, rail[1]);
    }
}

static bool add_bridge(PC_ROAD_PATH *path, const SURVEY *s, float from,
                       float to)
{
    if (path->bridge_count == PC_MAX_BRIDGES) {
        return false;
    }
    set_bridge(&path->bridges[path->bridge_count++], s, from, to);

    return true;
}

/* False if the point is on no bridge. */
static bool clear_span(PC_ROAD_NETWORK *network, const PC_VEC2 at)
{
    PC_ROAD_HIT hit;
    int i, k;

    pc_find_road(&hit, network, at[0], at[1]);
    for (i = 0; hit.roads > 0 && i < network->count; i++) {
        PC_ROAD_PATH *path = &network->paths[i];

        for (k = 0; k < path->bridge_count; k++) {
            if (&path->bridges[k] == hit.bridge) {
                path->bridges[k].clear = true;
                return true;
            }
        }
    }
    return false;
}

void _pc_find_bridges(PC_ROAD_NETWORK *network, const PC_LEVEL *level)
{
    int i;

    for (i = 0; i < network->count; i++) {
        PC_ROAD_PATH *path = &network->paths[i];
        const SURVEY s = {level, network, path,
                          path->samples[path->count - 1].distance};
        float from = -1.0f, last = 0.0f, along; /* from < 0: on land */

        for (along = 0.0f; along <= s.length; along += STEP) {
            if (is_wet(&s, along, 0.0f)) {
                from = from < 0.0f ? along : from;
                last = along;
            } else if (from >= 0.0f && along > last + ISLET) {
                network->bridges_full |= !add_bridge(path, &s, from, last);
                from = -1.0f;
            }
        }
        if (from >= 0.0f) {
            network->bridges_full |= !add_bridge(path, &s, from, last);
        }
    }
    for (i = 0; i < level->span_count; i++) {
        network->span_lost |= !clear_span(network, level->spans[i]);
    }
}
