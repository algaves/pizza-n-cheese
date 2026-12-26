/*
 * The ground's picture: material, road markings, then wear and detail. Most
 * blocks of texels are told from their corners, without a search per texel.
 */
#include <math.h>
#include <string.h>

#include "bake_internal.h"

#define BLOCK PC_BAKE_BLOCK
#define BLOCKS PC_CHUNK_ROWS /* and as many columns */
#define BLOCK_REACH (0.7072f * (BLOCK - 1) / PC_TEXELS_PER_PIXEL)

typedef struct CHUNK {
    const PC_LEVEL *level;
    const PC_ROAD_NETWORK *network;
    const PC_GROUND_ART *art;
    int left, top; /* the picture's first texel in the world */
    uint8_t *pixels;
    int pitch;
    uint64_t *squares; /* the decks alone, and where they are; or NULL */
} CHUNK;

static int min_int(int a, int b)
{
    return a < b ? a : b;
}

static int max_int(int a, int b)
{
    return a > b ? a : b;
}

static uint8_t to_byte(float value)
{
    return value < 254.5f ? (uint8_t)(value + 0.5f) : 255;
}

static void bake_texel(const CHUNK *chunk, const PC_SPOT *spot, bool plain,
                       const _PC_WEATHER *w, float shade, uint8_t alpha,
                       int gx, int gy)
{
    const PC_GROUND_ART *art = chunk->art;
    uint8_t *out = chunk->pixels + (gy - chunk->top) * chunk->pitch +
                   (gx - chunk->left) * 4;
    /* Moved, so that it does not repeat in step with the pieces. */
    const uint8_t *detail =
        _pc_get_texel(&art->pictures[PC_PICTURE_DETAIL], PC_SOURCE_SIDE,
                      gx + 97, gy + 31);
    float scale = (float)detail[0] / 128.0f;
    float calm = 0.0f;
    float color[3];

    if (spot->building != NULL) {
        _pc_paint_roof(color, art, spot, gx, gy);
    } else {
        calm = _pc_paint_ground(color, art, spot, plain, w->wear, gx, gy);
        if (spot->shadow) {
            scale *= _PC_SHADE;
        }
        scale *= 1.0f - 0.5f * shade;
    }
    if (spot->building == NULL && spot->shore > 0.0f &&
        pc_surfaces[spot->surface].terrain == PC_TERRAIN_ASPHALT) {
        scale *= 1.0f - 0.05f * w->wear; /* grime */
    }
    out[0] = to_byte(color[0] * (w->red + (1.0f - w->red) * calm) * scale);
    out[1] = to_byte(color[1] * (w->green + (1.0f - w->green) * calm) * scale);
    out[2] = to_byte(color[2] * (w->blue + (1.0f - w->blue) * calm) * scale);
    out[3] = alpha;
}

/* The square of the chunk that a texel is in; the border is in the nearest. */
static uint64_t get_square(const CHUNK *chunk, int gx, int gy)
{
    const int side = PC_CHUNK_TEXELS / 8;
    const int x = (gx - chunk->left - PC_CHUNK_BORDER) / side;
    const int y = (gy - chunk->top - PC_CHUNK_BORDER) / side;

    return (uint64_t)1 << (min_int(y, 7) * 8 + min_int(x, 7));
}

static void clear_block(const CHUNK *chunk, int left, int top, int right,
                        int bottom)
{
    int y;

    for (y = max_int(top, chunk->top); y < bottom; y++) {
        const int from = max_int(left, chunk->left);

        if (from < right) {
            memset(chunk->pixels + (y - chunk->top) * chunk->pitch +
                       (from - chunk->left) * 4,
                   0, (size_t)(right - from) * 4);
        }
    }
}

#define EDGE_COST 8 /* slow blocks: a deck's edge looks around each texel */

/* The part of the block at (left, top) in the chunk; how slow it was. */
static int bake_block(const CHUNK *chunk, int left, int top,
                       const _PC_WEATHER *above, const _PC_WEATHER *below)
{
    const int right = min_int(left + BLOCK, chunk->left + PC_CHUNK_IMAGE);
    const int bottom = min_int(top + BLOCK, chunk->top + PC_CHUNK_IMAGE);
    PC_SPOT corners[4], spot;
    float places[4][2];
    _PC_DECK deck = _PC_DECK_ALL;
    float shades[4]; /* too soft to need more than the corners' */
    _PC_BLOCK kind;
    int i, gx, gy;

    for (i = 0; i < 4; i++) {
        const float x = _pc_to_world(left + (i & 1) * (BLOCK - 1));
        const float y = _pc_to_world(top + (i >> 1) * (BLOCK - 1));

        places[i][0] = x;
        places[i][1] = y;
        pc_get_level_spot(&corners[i], chunk->level, chunk->network, x, y);
        shades[i] = _pc_get_shade(chunk->level, x, y);
    }
    if (chunk->squares != NULL) {
        deck = _pc_find_deck(chunk->level, chunk->network, corners, places);
        if (deck == _PC_DECK_NONE) {
            clear_block(chunk, left, top, right, bottom);
            return 0;
        }
    }
    kind = deck == _PC_DECK_SOME ? _PC_BLOCK_DETAILED
                                 : _pc_classify_block(corners, BLOCK_REACH);
    spot = corners[0];
    for (gy = max_int(top, chunk->top); gy < bottom; gy++) {
        const float t = (float)(gy - top) / BLOCK;
        const _PC_WEATHER from = _pc_mix_weather(&above[0], &below[0], t);
        const _PC_WEATHER to = _pc_mix_weather(&above[1], &below[1], t);
        const float down = (float)(gy - top) / (BLOCK - 1);
        const float west = shades[0] + (shades[2] - shades[0]) * down;
        const float east = shades[1] + (shades[3] - shades[1]) * down;

        for (gx = max_int(left, chunk->left); gx < right; gx++) {
            const _PC_WEATHER w =
                _pc_mix_weather(&from, &to, (float)(gx - left) / BLOCK);
            uint8_t alpha = 255;

            if (kind == _PC_BLOCK_LANE) {
                _pc_mix_road(&spot.road, corners,
                             (float)(gx - left) / (BLOCK - 1),
                             (float)(gy - top) / (BLOCK - 1));
            } else if (kind == _PC_BLOCK_SMOOTH) {
                _pc_mix_shore(&spot, corners, (float)(gx - left) / (BLOCK - 1),
                              (float)(gy - top) / (BLOCK - 1));
            } else if (kind == _PC_BLOCK_DETAILED) {
                pc_get_level_spot(&spot, chunk->level, chunk->network,
                                  _pc_to_world(gx), _pc_to_world(gy));
            }
            if (deck == _PC_DECK_SOME) {
                alpha = _pc_cover_deck(&spot, chunk->level, chunk->network,
                                       _pc_to_world(gx), _pc_to_world(gy));
            }
            if (chunk->squares != NULL && alpha > 0) {
                *chunk->squares |= get_square(chunk, gx, gy);
            }
            bake_texel(chunk, &spot, kind == _PC_BLOCK_PLAIN, &w,
                       west + (east - west) * (float)(gx - left) / (BLOCK - 1),
                       alpha, gx, gy);
        }
    }
    if (deck == _PC_DECK_SOME) {
        return EDGE_COST;
    }
    return kind == _PC_BLOCK_DETAILED || kind == _PC_BLOCK_SMOOTH;
}

static int bake_rows(const PC_LEVEL *level, const PC_ROAD_NETWORK *network,
                     const PC_GROUND_ART *art, float left, float top,
                     uint8_t *pixels, int pitch, int first, int count,
                     uint64_t *squares)
{
    const CHUNK chunk = {
        level, network, art,
        (int)lroundf(left * PC_TEXELS_PER_PIXEL) - PC_CHUNK_BORDER,
        (int)lroundf(top * PC_TEXELS_PER_PIXEL) - PC_CHUNK_BORDER,
        pixels, pitch, squares};
    /* The world's block that holds the first texel */
    const int bx = chunk.left - (chunk.left & (BLOCK - 1));
    const int by = chunk.top - (chunk.top & (BLOCK - 1));
    const int end = min_int(first + count, BLOCKS);
    _PC_WEATHER corners[2][BLOCKS + 1];
    int slow = 0, row, i;

    for (i = 0; i <= BLOCKS; i++) {
        corners[first % 2][i] =
            _pc_get_weather(bx + i * BLOCK, by + first * BLOCK);
    }
    for (row = first; row < end; row++) {
        const _PC_WEATHER *above = corners[row % 2];
        _PC_WEATHER *below = corners[1 - row % 2];

        for (i = 0; i <= BLOCKS; i++) {
            below[i] = _pc_get_weather(bx + i * BLOCK, by + (row + 1) * BLOCK);
        }
        for (i = 0; i < BLOCKS; i++) {
            slow += bake_block(&chunk, bx + i * BLOCK, by + row * BLOCK,
                               &above[i], &below[i]);
        }
    }
    return slow;
}

int pc_bake_chunk_rows(const PC_LEVEL *level, const PC_ROAD_NETWORK *network,
                       const PC_GROUND_ART *art, float left, float top,
                       uint8_t *pixels, int pitch, int first, int count)
{
    return bake_rows(level, network, art, left, top, pixels, pitch, first,
                     count, NULL);
}

int pc_bake_deck_rows(const PC_LEVEL *level, const PC_ROAD_NETWORK *network,
                      const PC_GROUND_ART *art, float left, float top,
                      uint8_t *pixels, int pitch, int first, int count,
                      uint64_t *squares)
{
    return bake_rows(level, network, art, left, top, pixels, pitch, first,
                     count, squares);
}

void pc_bake_chunk(const PC_LEVEL *level, const PC_ROAD_NETWORK *network,
                   const PC_GROUND_ART *art, float left, float top,
                   uint8_t *pixels, int pitch)
{
    pc_bake_chunk_rows(level, network, art, left, top, pixels, pitch, 0,
                       PC_CHUNK_ROWS);
}
