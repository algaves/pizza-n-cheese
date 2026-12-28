/* Pictures repeated over the world without a visible repetition. */
#include <math.h>

#include "bake_internal.h"

#define SLAB 32 /* texels; a paving piece has four */
#define HEX_SIDE 112.0f /* texels between the centers of two patches */

uint32_t _pc_hash_cell(int x, int y, uint32_t seed)
{
    uint32_t h = (uint32_t)x * 0x8da6b343u ^ (uint32_t)y * 0xd8163841u ^ seed;

    h = (h ^ (h >> 15)) * 0x2c1b3c6du;
    h = (h ^ (h >> 12)) * 0x297a2d39u;

    return h ^ (h >> 15);
}

/* Floors, also below zero. */
static int get_cell(int g)
{
    return (g - (g & (PC_PIECE_SIDE - 1))) / PC_PIECE_SIDE;
}

/*
 * Hex-tiling: three patches of the picture meet at each point, one per corner
 * of a triangle grid, each moved by its own random offset. Never rotated, as
 * the light in the pictures comes from the north west. A brighter texel weighs
 * more and the weights are sharpened, so the seams follow the grain and few
 * texels are a mix, which would look muddy.
 */
void _pc_sample_natural(float color[3], const PC_SOURCE *source, int gx,
                        int gy)
{
    const float v = (float)gy * (1.1547005f / HEX_SIDE);
    const float u = (float)gx * (1.0f / HEX_SIDE) - v * 0.5f;
    const int column = (int)floorf(u), row = (int)floorf(v);
    const float fu = u - (float)column, fv = v - (float)row;
    const int far = fu + fv > 1.0f;
    const float weights[3] = {far ? fu + fv - 1.0f : 1.0f - fu - fv,
                              far ? 1.0f - fv : fu, far ? 1.0f - fu : fv};
    const int corners[3][2] = {{far, far}, {1, 0}, {0, 1}};
    float total = 0.0f;
    int i;

    color[0] = color[1] = color[2] = 0.0f;
    for (i = 0; i < 3; i++) {
        const uint32_t h =
            _pc_hash_cell(column + corners[i][0], row + corners[i][1], 0x51u);
        const uint8_t *p = _pc_get_texel(source, PC_SOURCE_SIDE,
                                         gx + (int)(h & 0xffff),
                                         gy + (int)(h >> 16));
        float w = weights[i] * (float)(p[0] + 2 * p[1] + p[2] + 4096);

        w *= w;
        w *= w;
        w *= w;
        color[0] += w * p[0];
        color[1] += w * p[1];
        color[2] += w * p[2];
        total += w;
    }
    for (i = 0; i < 3; i++) {
        color[i] /= total;
    }
}

/* The piece whose edge colours are those hashed for the cell's four edges. */
static int choose_wang_piece(int column, int row)
{
    const uint32_t north = _pc_hash_cell(column, row, 0x4eu) & 1;
    const uint32_t south = _pc_hash_cell(column, row + 1, 0x4eu) & 1;
    const uint32_t west = _pc_hash_cell(column, row, 0x57u) & 1;
    const uint32_t east = _pc_hash_cell(column + 1, row, 0x57u) & 1;

    return (int)(north | east << 1 | south << 2 | west << 3);
}

/* A 40 px slab of the quay: a marked one is rare, each has its own shade. */
static void sample_cast(float color[3], const PC_SOURCE *source, int gx,
                        int gy)
{
    const uint32_t h = _pc_hash_cell(get_cell(gx), get_cell(gy), 0x51u);
    const int piece = (h >> 4 & 7) < 2 ? (int)(h & 3) : 0;
    const float tone = 0.955f + 0.07f * (float)(h >> 12 & 255) / 255.0f;
    const uint8_t *p =
        source->pixels + (gy & (PC_PIECE_SIDE - 1)) * source->pitch +
        (piece * PC_PIECE_SIDE + (gx & (PC_PIECE_SIDE - 1))) * 4;

    color[0] = p[0] * tone;
    color[1] = p[1] * tone;
    color[2] = p[2] * tone;
}

/*
 * Four slabs of a paving, or one of the large stone's. Each has a shade of its
 * own, and one in 32 is of a warmer stone, but for brick and stone, where that
 * showed as orange squares. Marked pieces are rare, or they would show the
 * repetition.
 */
void _pc_sample_paving(float color[3], const PC_GROUND_ART *art,
                       PC_PICTURE picture, int gx, int gy)
{
    const PC_SOURCE *source = &art->pictures[picture];
    const int side = picture == PC_PICTURE_PAVING_STONE ? PC_PIECE_SIDE : SLAB;
    const uint32_t h = _pc_hash_cell(get_cell(gx), get_cell(gy), 0x50u);
    const uint32_t slab =
        _pc_hash_cell((gx - (gx & (side - 1))) / side,
                      (gy - (gy & (side - 1))) / side, 0x53u);
    const float tone = 0.955f + 0.07f * (float)(slab & 255) / 255.0f;
    const bool warmed = picture != PC_PICTURE_PAVING_STONE &&
                        picture != PC_PICTURE_PAVING_BRICK;
    const float warm = warmed && (slab >> 8 & 31) == 0 ? 0.035f : 0.0f;
    const int piece = (h >> 4 & 7) < 2 ? (int)(h & 3) : 0;
    const uint8_t *p =
        source->pixels + (gy & (PC_PIECE_SIDE - 1)) * source->pitch +
        (piece * PC_PIECE_SIDE + (gx & (PC_PIECE_SIDE - 1))) * 4;

    color[0] = p[0] * (tone + warm);
    color[1] = p[1] * tone;
    color[2] = p[2] * (tone - warm);
}

void _pc_sample_ground(float color[3], const PC_GROUND_ART *art,
                       PC_SURFACE surface, int gx, int gy)
{
    const PC_PICTURE picture = pc_surfaces[surface].picture;
    const PC_SOURCE *source = &art->pictures[picture];
    const int column = get_cell(gx), row = get_cell(gy);
    const int x = gx & (PC_PIECE_SIDE - 1), y = gy & (PC_PIECE_SIDE - 1);
    const uint8_t *p;
    int piece;

    if (picture == PC_PICTURE_PAVING) {
        _pc_sample_paving(color, art, picture, gx, gy);
        return;
    }
    if (picture < PC_NATURAL_PICTURES) {
        _pc_sample_natural(color, source, gx, gy);
        return;
    }
    if (picture != PC_PICTURE_WANG) { /* boards are laid when painted */
        sample_cast(color, source, gx, gy);
        return;
    }
    piece = choose_wang_piece(column, row);
    p = source->pixels + (piece / 4 * PC_PIECE_SIDE + y) * source->pitch +
        (piece % 4 * PC_PIECE_SIDE + x) * 4;
    color[0] = p[0];
    color[1] = p[1];
    color[2] = p[2];
}
