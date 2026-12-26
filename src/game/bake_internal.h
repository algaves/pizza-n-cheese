/* What the ground's bake shares between its files. */
#ifndef PC_BAKE_INTERNAL_H
#define PC_BAKE_INTERNAL_H

#include "pc/bake.h"

/* World pixels the curb reaches outside a road, and a border inside a zone. */
#define _PC_CURB_REACH 5.0f
/* The darker edging of a sidewalk, where the grass begins. */
#define _PC_TRIM 2.0f

#define _PC_SHADE 0.62f /* what a building's shadow leaves of the light */

#define _PC_OPEN_SEA 67.0f    /* from the shore: only the sea's picture on */
#define _PC_SHORE_WANDER 8.5f /* pixels the shore strays, at most */
#define _PC_FOAM 3.0f         /* how far on land the foam comes */
#define _PC_SEAWALL_FACE 8.0f /* seen of a sea wall, from the water inland, */
#define _PC_SEAWALL_IN 19.0f  /* and as far as its coping's joint */
#define _PC_PROMENADE 90.0f   /* inland from a sea wall, its own paving */
#define _PC_WALL_IN 9.0f      /* what is painted on a quay's edge, */
#define _PC_WALL_OUT 7.5f     /* and below it */

/* No bays, arrows or drains this near a junction or an open end. */
#define _PC_CLEAR 40.0f

/*
 * Positions in the bake are whole texels of the world (gx, gy), so every chunk
 * computes the same colour for the same texel. Colours are 0 to 255.
 */

/* Wraps negative positions too, as side is a power of two. */
static inline const uint8_t *_pc_get_texel(const PC_SOURCE *source, int side,
                                           int x, int y)
{
    return source->pixels + (y & (side - 1)) * source->pitch +
           (x & (side - 1)) * 4;
}

/* The world position of a texel's center. */
static inline float _pc_to_world(int g)
{
    return ((float)g + 0.5f) / PC_TEXELS_PER_PIXEL;
}

/*
 * How dark the soft shadows of the buildings with a look leave a point, 0 to 1:
 * at 1 it has half the light.
 */
float _pc_get_shade(const PC_LEVEL *level, float x, float y);
/* How far one's goes from its footprint, which is as if it were not turned. */
float _pc_get_shade_reach(const PC_BUILDING *b);

/* World-space noise at a point; the bake interpolates it over a block. */
typedef struct _PC_WEATHER {
    float red, green, blue; /* scale the colour: large, soft stains */
    float wear;             /* 0 to 1 */
} _PC_WEATHER;

_PC_WEATHER _pc_get_weather(int gx, int gy);

static inline _PC_WEATHER _pc_mix_weather(const _PC_WEATHER *a,
                                          const _PC_WEATHER *b, float t)
{
    const _PC_WEATHER w = {a->red + (b->red - a->red) * t,
                       a->green + (b->green - a->green) * t,
                       a->blue + (b->blue - a->blue) * t,
                       a->wear + (b->wear - a->wear) * t};

    return w;
}

/* A paving's picture at a texel. */
void _pc_sample_paving(float color[3], const PC_GROUND_ART *art,
                       PC_PICTURE picture, int gx, int gy);
/* As _pc_sample_ground, with the paving of the spot's walk or island. */
void _pc_sample_spot(float color[3], const PC_GROUND_ART *art,
                     const PC_SPOT *spot, int gx, int gy);

/* A surface's own colour, before paint, wear and detail. */
void _pc_sample_ground(float color[3], const PC_GROUND_ART *art,
                       PC_SURFACE surface, int gx, int gy);
/* One of the first PC_NATURAL_PICTURES. */
void _pc_sample_natural(float color[3], const PC_SOURCE *source, int gx,
                        int gy);
/* Low and high bits are both well mixed. */
uint32_t _pc_hash_cell(int x, int y, uint32_t seed);

/*
 * What a painted surface has over its picture, along its path, or in the
 * world's own directions.
 */
void _pc_paint_surface(float color[3], const PC_GROUND_ART *art,
                       const PC_SPOT *spot, float wear, int gx, int gy);
/* paint: 0 to 1, how much of it is left. */
void _pc_paint_runway(float color[3], const PC_GROUND_ART *art,
                      const PC_STRIP *strip, float paint);
/*
 * The picture at (x, y), in texels from the corner of its part at (left, top)
 * of width x height, between texels; it stops at the part's sides.
 */
void _pc_sample_part(float color[3], const PC_SOURCE *source, int left,
                     int top, int width, int height, float x, float y);
/*
 * Wet sand, foam, the shallows and the sea over the land's colour. Returns how
 * far the weather leaves the place alone, 0 to 1: the open sea has no stains.
 */
float _pc_paint_shore(float color[3], const PC_GROUND_ART *art,
                      const PC_SPOT *spot, int gx, int gy);
/* A bridge's joints, over the road's paint, and its rail with its shadow. */
void _pc_paint_bridge(float color[3], const PC_GROUND_ART *art,
                      const PC_ROAD_HIT *road);
/* A quay's coping and tyres, near its wall. */
void _pc_paint_wall(float color[3], const PC_SPOT *spot);
/*
 * All of the ground's colour where there is no building, but for shadows; plain
 * if nothing is painted there. Returns what _pc_paint_shore does.
 */
float _pc_paint_ground(float color[3], const PC_GROUND_ART *art,
                       const PC_SPOT *spot, bool plain, float wear, int gx,
                       int gy);

/* A building's roof: a tinted material, a parapet and a unit on top. */
void _pc_paint_roof(float color[3], const PC_GROUND_ART *art,
                    const PC_SPOT *spot, int gx, int gy);

/* How a block of texels is baked, told from the spots at its corners. */
typedef enum _PC_BLOCK {
    _PC_BLOCK_PLAIN,   /* one material, nothing painted */
    _PC_BLOCK_LANE,    /* inside one road: only its distances vary */
    _PC_BLOCK_SMOOTH,  /* on the shore or a path: the same */
    _PC_BLOCK_DETAILED /* each texel needs its own spot */
} _PC_BLOCK;

/* reach: pixels from a corner that the block's texels may be. */
_PC_BLOCK _pc_classify_block(const PC_SPOT corners[4], float reach);

/* What of a block is a deck over the water or the sand, or near them. */
typedef enum _PC_DECK { _PC_DECK_NONE, _PC_DECK_SOME, _PC_DECK_ALL } _PC_DECK;

/* places: the corners', in the world. */
_PC_DECK _pc_find_deck(const PC_LEVEL *level, const PC_ROAD_NETWORK *network,
                       const PC_SPOT corners[4], float places[4][2]);
/*
 * How much of the texel at (x, y) a deck covers, 0 to 255; its spot is then one
 * of the deck, as it is if the deck is only near.
 */
uint8_t _pc_cover_deck(PC_SPOT *spot, const PC_LEVEL *level,
                       const PC_ROAD_NETWORK *network, float x, float y);

/*
 * The road hit at (tx, ty), 0 to 1 across the block, from the corners': top
 * left, top right, bottom left, bottom right.
 */
void _pc_mix_road(PC_ROAD_HIT *road, const PC_SPOT corners[4], float tx,
                  float ty);

/* The same for the shore, and for the place on a path. */
void _pc_mix_shore(PC_SPOT *spot, const PC_SPOT corners[4], float tx,
                   float ty);

/* The line along the curb, junctions too; paint is 0 to 1. */
void _pc_paint_edge(float color[3], const PC_ROAD_HIT *road, float paint);

/* A road's lane lines, bays and arrows, outside junctions. */
void _pc_paint_lanes(float color[3], const PC_ROAD_HIT *road, float paint);

extern const float _pc_paint_white[3];

/* An arrow pointing forward, from its foot. */
void _pc_paint_arrow(float color[3], float paint, float across, float along);

/*
 * True just before a junction where the road has a zebra and a stop line, and
 * in its corners where the road is the nearest.
 */
bool _pc_is_crossing(const PC_ROAD_HIT *road);
void _pc_paint_crossing(float color[3], const PC_ROAD_HIT *road, float paint);

/* Manholes and mended pieces; across is from the middle of the lane. */
void _pc_paint_covers(float color[3], const PC_ROAD_HIT *road, int lane,
                      float across);
void _pc_paint_drain(float color[3], const PC_ROAD_HIT *road);

/* How much of a texel at x lies between low and high, 0 to 1. */
float _pc_cover(float x, float low, float high);
void _pc_mix_color(float color[3], const float paint[3], float amount);

/* 0 to 1 for a signed distance to a shape, negative inside, in pixels. */
static inline float _pc_fill(float distance)
{
    const float inside = 0.5f - distance * PC_TEXELS_PER_PIXEL;

    return inside < 0.0f ? 0.0f : inside > 1.0f ? 1.0f : inside;
}

/* Signed distance to a rectangle of half sizes a, b with round corners. */
float _pc_get_box(float x, float y, float a, float b, float radius);

/* Curbs, borders and lines over the ground; wear, 0 to 1, fades the paint. */
void _pc_paint_road(float color[3], const PC_SPOT *spot, float wear);

#endif
