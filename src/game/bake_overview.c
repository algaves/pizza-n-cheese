/* The whole ground, small: what is seen where no chunk is baked yet. */
#include <math.h>

#include "bake_internal.h"

#define STEP (PC_CHUNK_PIXELS / PC_OVERVIEW_TEXELS) /* world pixels a texel */

/* A row of a picture's mean colour, which is every row of the flat one. */
typedef struct FLAT {
    uint8_t row[PC_SOURCE_SIDE * 4];
} FLAT;

static PC_SOURCE flatten(FLAT *flat, const PC_SOURCE *source, int height)
{
    const PC_SOURCE result = {flat->row, 0};
    uint32_t sum[4] = {0, 0, 0, 0};
    int x, y;

    if (source->pixels == NULL) {
        return *source;
    }
    for (y = 0; y < height; y++) {
        for (x = 0; x < PC_SOURCE_SIDE * 4; x++) {
            sum[x % 4] += source->pixels[y * source->pitch + x];
        }
    }
    for (x = 0; x < PC_SOURCE_SIDE * 4; x++) {
        flat->row[x] = (uint8_t)(sum[x % 4] / (uint32_t)(height *
                                                         PC_SOURCE_SIDE));
    }
    return result;
}

static void bake_texel(uint8_t *out, const PC_NEARBY *nearby,
                       const PC_GROUND_ART *flat, float x, float y)
{
    const int gx = (int)floorf(x * PC_TEXELS_PER_PIXEL);
    const int gy = (int)floorf(y * PC_TEXELS_PER_PIXEL);
    float color[3];
    PC_SPOT spot;
    int i;

    pc_get_level_spot(&spot, &nearby->level, &nearby->roads, x, y);
    if (spot.building != NULL) {
        _pc_paint_roof(color, flat, &spot, gx, gy);
    } else {
        _pc_sample_ground(color, flat, spot.terrain, spot.paved, gx, gy);
    }
    for (i = 0; i < 3; i++) {
        out[i] = (uint8_t)fminf(color[i] * (spot.shadow ? _PC_SHADE : 1.0f),
                                255.0f);
    }
    out[3] = 255;
}

void pc_bake_overview(const PC_LEVEL *level, const PC_ROAD_NETWORK *network,
                      const PC_GROUND_ART *art, PC_NEARBY *nearby, float left,
                      float top, int cells, uint8_t *pixels, int pitch)
{
    FLAT rows[PC_TERRAIN_COUNT + 2];
    PC_GROUND_ART flat = *art;
    int cell, i;

    for (i = 0; i < PC_TERRAIN_COUNT; i++) {
        flat.terrain[i] = flatten(&rows[i], &art->terrain[i], PC_SOURCE_SIDE);
    }
    flat.wang = flatten(&rows[i], &art->wang, 4 * PC_PIECE_SIDE);
    flat.paving = flatten(&rows[i + 1], &art->paving, PC_PIECE_SIDE);

    for (cell = 0; cell < cells * cells; cell++) {
        const int column = cell % cells, row = cell / cells;
        const float x = left + column * PC_CHUNK_PIXELS;
        const float y = top + row * PC_CHUNK_PIXELS;
        uint8_t *out = pixels + (row * pitch + column * 4) * PC_OVERVIEW_TEXELS;

        pc_find_nearby(nearby, level, network, x, y);
        for (i = 0; i < PC_OVERVIEW_TEXELS * PC_OVERVIEW_TEXELS; i++) {
            const int across = i % PC_OVERVIEW_TEXELS;
            const int down = i / PC_OVERVIEW_TEXELS;

            bake_texel(out + down * pitch + across * 4, nearby, &flat,
                       x + (across + 0.5f) * STEP, y + (down + 0.5f) * STEP);
        }
    }
}
