/* Which blocks of the bake can be told from their corners. */
#include <math.h>

#include "bake_internal.h"

/* Farther inside a road than this, no curb or gutter is near. */
#define INSIDE 2.0f

static bool is_alike(const PC_SPOT *a, const PC_SPOT *b)
{
    return a->terrain == b->terrain && a->paved == b->paved &&
           a->median == b->median && a->shadow == b->shadow &&
           a->building == b->building;
}

/* True if the corner is inside the same single road, on the same side. */
static bool is_same_lane(const PC_ROAD_HIT *a, const PC_ROAD_HIT *b,
                         float reach)
{
    return b->roads == 1 && b->edge < -INSIDE - reach &&
           a->right == b->right && a->half == b->half && a->type == b->type &&
           a->lanes == b->lanes && a->parking == b->parking &&
           a->oneway == b->oneway && (a->end > 0.5f) == (b->end > 0.5f) &&
           fabsf(a->along - b->along) < 2.0f * reach + 2.0f; /* loop seam */
}

_PC_BLOCK _pc_classify_block(const PC_SPOT corners[4], float reach)
{
    bool alike = true, lane = true, junction = true, open = true;
    int i;

    for (i = 0; i < 4; i++) {
        const PC_SPOT *s = &corners[i];

        alike = alike && is_alike(&corners[0], s);
        lane = lane && is_same_lane(&corners[0].road, &s->road, reach);
        /* Deep enough for the edge line not to reach. */
        junction = junction && s->road.roads > 1 &&
                   s->road.edge < -PC_EDGE_MARGIN - reach;
        /* Nothing is painted off the roads, away from any edge. */
        open = open && s->road.edge >= _PC_CURB_REACH + reach &&
               s->border >= _PC_CURB_REACH + reach && s->building == NULL;
    }
    if (!alike) {
        return _PC_BLOCK_DETAILED;
    }
    if ((open || junction) && !corners[0].median) {
        return _PC_BLOCK_PLAIN;
    }
    return lane && !corners[0].median ? _PC_BLOCK_LANE : _PC_BLOCK_DETAILED;
}

static float mix(float a, float b, float c, float d, float tx, float ty)
{
    const float top = a + (b - a) * tx, bottom = c + (d - c) * tx;

    return top + (bottom - top) * ty;
}

void _pc_mix_road(PC_ROAD_HIT *road, const PC_SPOT corners[4], float tx,
                  float ty)
{
#define MIX(member)                                                           \
    road->member = mix(corners[0].road.member, corners[1].road.member,         \
                       corners[2].road.member, corners[3].road.member, tx, ty)
    *road = corners[0].road;
    MIX(edge);
    MIX(offset);
    MIX(along);
    MIX(end);
    MIX(other);
#undef MIX
}
