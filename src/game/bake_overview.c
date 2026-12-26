/* The whole ground, small: what is seen where no chunk is baked yet. */
#include <math.h>

#include "bake_internal.h"

const int pc_picture_sizes[PC_PICTURES][2] = {
    /* The first are PC_SOURCE_SIDE square. */
#define SQUARE {PC_SOURCE_SIDE, PC_SOURCE_SIDE}
    SQUARE, SQUARE, SQUARE, SQUARE, SQUARE, SQUARE, SQUARE, SQUARE, SQUARE,
    SQUARE, SQUARE, SQUARE, SQUARE, SQUARE, SQUARE, SQUARE,
    [PC_PICTURE_DETAIL] = SQUARE,
    [PC_PICTURE_FOAM] = SQUARE,
#undef SQUARE
    [PC_PICTURE_SEA] = {PC_SEA_SIDE, PC_SEA_SIDE},
    [PC_PICTURE_WANG] = {4 * PC_PIECE_SIDE, 4 * PC_PIECE_SIDE},
    [PC_PICTURE_PAVING] = {4 * PC_PIECE_SIDE, PC_PIECE_SIDE},
    [PC_PICTURE_PAVING_PROMENADE] = {4 * PC_PIECE_SIDE, PC_PIECE_SIDE},
    [PC_PICTURE_PAVING_BRICK] = {4 * PC_PIECE_SIDE, PC_PIECE_SIDE},
    [PC_PICTURE_PAVING_STONE] = {4 * PC_PIECE_SIDE, PC_PIECE_SIDE},
    [PC_PICTURE_QUAY] = {4 * PC_PIECE_SIDE, PC_PIECE_SIDE},
    [PC_PICTURE_PLANKS] = {4 * PC_PIECE_SIDE, PC_PIECE_SIDE},
    [PC_PICTURE_MARKS] = {PC_MARKS * PC_MARK_WIDTH, PC_MARK_HEIGHT},
    [PC_PICTURE_JOINT] = {PC_JOINT_WIDTH, PC_JOINT_HEIGHT},
    [PC_PICTURE_RAILING] = {PC_RAILING_WIDTH, PC_RAILING_HEIGHT},
};

#define STEP (PC_CHUNK_PIXELS / PC_OVERVIEW_TEXELS) /* world pixels a texel */

/* A row of a picture's mean colour, which is every row of the flat one. */
typedef struct FLAT {
    uint8_t row[PC_SEA_SIDE * 4];
} FLAT;

static PC_SOURCE flatten(FLAT *flat, const PC_SOURCE *source, int width,
                         int height)
{
    const PC_SOURCE result = {flat->row, 0};
    uint32_t sum[4] = {0, 0, 0, 0};
    int x, y;

    if (source->pixels == NULL) {
        return *source;
    }
    for (y = 0; y < height; y++) {
        for (x = 0; x < width * 4; x++) {
            sum[x % 4] += source->pixels[y * source->pitch + x];
        }
    }
    for (x = 0; x < PC_SEA_SIDE * 4; x++) {
        flat->row[x] = (uint8_t)(sum[x % 4] / (uint32_t)(height * width));
    }
    return result;
}

static void bake_texel(uint8_t *out, const PC_NEARBY *nearby,
                       const PC_GROUND_ART *flat, float x, float y)
{
    const int gx = (int)floorf(x * PC_TEXELS_PER_PIXEL);
    const int gy = (int)floorf(y * PC_TEXELS_PER_PIXEL);
    const float light = 1.0f - 0.5f * _pc_get_shade(&nearby->level, x, y);
    float color[3];
    PC_SPOT spot;
    int i;

    pc_get_level_spot(&spot, &nearby->level, &nearby->roads, x, y);
    if (spot.building != NULL) {
        _pc_paint_roof(color, flat, &spot, gx, gy);
    } else {
        _pc_sample_ground(color, flat, spot.surface, gx, gy);
        _pc_paint_shore(color, flat, &spot, gx, gy);
    }
    for (i = 0; i < 3; i++) {
        out[i] = (uint8_t)fminf(
            color[i] * (spot.shadow ? _PC_SHADE : 1.0f) * light, 255.0f);
    }
    out[3] = 255;
}

void pc_bake_overview(const PC_LEVEL *level, const PC_ROAD_NETWORK *network,
                      const PC_GROUND_ART *art, PC_NEARBY *nearby, float left,
                      float top, int cells, uint8_t *pixels, int pitch)
{
    FLAT rows[PC_PICTURES];
    PC_GROUND_ART flat = *art;
    int cell, i;

    for (i = 0; i < PC_PICTURES; i++) {
        flat.pictures[i] =
            flatten(&rows[i], &art->pictures[i], pc_picture_sizes[i][0],
                    pc_picture_sizes[i][1]);
    }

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
