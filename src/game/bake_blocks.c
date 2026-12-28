/* Which blocks of the bake can be told from their corners. */
#include <math.h>

#include "bake_internal.h"

/* Farther inside a road than this, no curb or gutter is near. */
#define INSIDE 2.0f
/* And farther outside than this, no curb or rail. */
#define OUTSIDE (PC_RAIL_WIDTH + 1.0f)

static bool is_alike(const PC_SPOT *a, const PC_SPOT *b)
{
    return a->surface == b->surface && a->strip.path == b->strip.path &&
           a->median == b->median && a->shadow == b->shadow &&
           a->building == b->building && a->bridge == b->bridge &&
           a->seawall == b->seawall && a->district == b->district &&
           a->sidewalk == b->sidewalk;
}

/* True if the corner is inside the same single road, on the same side. */
static bool is_same_lane(const PC_ROAD_HIT *a, const PC_ROAD_HIT *b,
                         float reach)
{
    return b->roads == 1 && b->edge < -INSIDE - reach &&
           a->right == b->right && a->half == b->half && a->type == b->type &&
           a->lanes == b->lanes && a->parking == b->parking &&
           a->oneway == b->oneway && a->bridge == b->bridge && (a->end > 0.5f) == (b->end > 0.5f) &&
           fabsf(a->along - b->along) < 2.0f * reach + 2.0f; /* loop seam */
}

/* Nothing of the shore, or of a quay's wall, comes near. */
static bool is_dry(const PC_SPOT *s, float reach)
{
    const float land =
        s->seawall ? _PC_PROMENADE : fmaxf(s->wet + 5.0f, _PC_FOAM);

    return s->shore > land + reach ||
           s->shore < -_PC_OPEN_SEA - reach;
}

static bool is_walled(const PC_SPOT *s, float reach)
{
    return s->wall > -_PC_WALL_OUT - reach && s->wall < _PC_WALL_IN + reach;
}

/* False if the path between them bends back, or closes. */
static bool is_same_stretch(const PC_STRIP *a, const PC_STRIP *b, float reach)
{
    const float limit = 2.0f * reach + 2.0f;

    return a->path == NULL || (fabsf(a->along - b->along) < limit &&
                               fabsf(a->across - b->across) < limit);
}

_PC_BLOCK _pc_classify_block(const PC_SPOT corners[4], float reach)
{
    bool alike = true, lane = true, junction = true, open = true;
    bool plain = !pc_surfaces[corners[0].surface].painted, smooth = true;
    int i;

    for (i = 0; i < 4; i++) {
        const PC_SPOT *s = &corners[i];

        alike = alike && is_alike(&corners[0], s);
        lane = lane && is_same_lane(&corners[0].road, &s->road, reach);
        /* Deep enough for the edge line not to reach. */
        junction = junction && s->road.roads > 1 &&
                   s->road.edge < -PC_EDGE_MARGIN - reach;
        /* Nothing is painted off the roads, away from any edge. */
        open = open && s->road.edge >= OUTSIDE + reach &&
               s->border >= _PC_CURB_REACH + reach && s->building == NULL &&
               /* The edging of a sidewalk is thinner than a block. */
               !(s->sidewalk &&
                 s->road.edge > PC_SIDEWALK - _PC_TRIM - reach);
        plain = plain && is_dry(s, reach);
        /* Not across the seam of a wall's stones, where their count ends. */
        smooth = smooth && !is_walled(s, reach) &&
                 (!s->seawall || is_dry(s, reach) ||
                  fabsf(s->shore_along - corners[0].shore_along) <
                      2.0f * reach + 2.0f) &&
                 is_same_stretch(&corners[0].strip, &s->strip, reach);
    }
    if (!alike) {
        return _PC_BLOCK_DETAILED;
    }
    if (junction && !corners[0].median) {
        return _PC_BLOCK_PLAIN;
    }
    if (open && smooth) {
        return plain ? _PC_BLOCK_PLAIN : _PC_BLOCK_SMOOTH;
    }
    return lane && !corners[0].median ? _PC_BLOCK_LANE : _PC_BLOCK_DETAILED;
}

static float mix(float a, float b, float c, float d, float tx, float ty)
{
    const float top = a + (b - a) * tx, bottom = c + (d - c) * tx;

    return top + (bottom - top) * ty;
}

void _pc_mix_shore(PC_SPOT *spot, const PC_SPOT corners[4], float tx,
                   float ty)
{
#define MIX(member)                                                           \
    spot->member = mix(corners[0].member, corners[1].member,                   \
                       corners[2].member, corners[3].member, tx, ty)
    MIX(shore);
    MIX(wet);
    MIX(shore_along);
    if (spot->strip.path != NULL) {
        MIX(strip.along);
        MIX(strip.across);
        MIX(strip.right[0]);
        MIX(strip.right[1]);
    }
#undef MIX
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
