/*
 * What is drawn over the picture of a surface: mown stripes, rows of crops,
 * slabs, boards and parking bays. Sizes in pixels.
 */
#include <math.h>

#include "bake_internal.h"
#include "level_internal.h"

#define PI 3.14159265f
#define SUN 0.7071f /* the light comes from (-SUN, -SUN) */
#define SLAB 40.0f
#define BOARD_LENGTH 40.0f
#define BOARD_WIDTH 10.0f
#define BEAM 3.4f /* along a pier's sides */
#define BAY_DEPTH 44.0f
#define BAY_WIDTH 24.0f

/* The place on the path, or in the world where there is none. */
typedef struct FRAME {
    float along, across;
    PC_VEC2 right;
} FRAME;

static float ramp(float a, float b, float v)
{
    const float t = fminf(fmaxf((v - a) / (b - a), 0.0f), 1.0f);

    return t * t * (3.0f - 2.0f * t);
}

static void scale(float color[3], float k)
{
    color[0] *= k;
    color[1] *= k;
    color[2] *= k;
}

static FRAME get_frame(const PC_SPOT *spot, float x, float y)
{
    static const PC_VEC2 right = {0.9664f, 0.2571f}; /* no axis of the map */
    const PC_STRIP *strip = &spot->strip;
    FRAME f;

    if (strip->path != NULL) {
        f.along = strip->along;
        f.across = strip->across;
        f.right[0] = strip->right[0];
        f.right[1] = strip->right[1];
    } else {
        const bool rows = spot->surface == PC_SURFACE_WHEAT ||
                          spot->surface == PC_SURFACE_CROP;

        f.right[0] = rows ? right[0] : 1.0f;
        f.right[1] = rows ? right[1] : 0.0f;
        f.across = x * f.right[0] + y * f.right[1];
        f.along = y * f.right[0] - x * f.right[1];
    }
    return f;
}

static void paint_mown(float color[3], float across, float width,
                       float strength)
{
    const float k =
        strength * fminf(fmaxf(sinf(across * PI / width) * 6.0f, -1.0f), 1.0f);

    color[0] *= 1.0f + k * 1.15f;
    color[1] *= 1.0f + k;
    color[2] *= 1.0f + k * 0.7f;
}

/* The side of a row that faces the sun is lit, at any angle. */
static void paint_rows(float color[3], const PC_GROUND_ART *art,
                       const FRAME *f, float period, float gap, float x,
                       float y, int gx, int gy)
{
    const float a = f->across * 2.0f * PI / period;
    const float rough = pc_get_noise(x / 3.0f, y / 3.0f) - 0.5f;
    const float facing = -(f->right[0] + f->right[1]) * SUN;

    if (gap > 0.0f) {
        float soil[3];

        _pc_sample_natural(soil, &art->pictures[PC_PICTURE_DIRT], gx, gy);
        _pc_mix_color(color, soil, gap * ramp(-0.2f, -0.75f, cosf(a) + rough));
    }
    scale(color, 1.0f + 0.20f * sinf(a) * facing + 0.07f * cosf(a));
}

static void paint_slabs(float color[3], const FRAME *f)
{
    static const float joint[3] = {84.0f, 82.0f, 84.0f};
    const float a = fabsf(f->along - SLAB * roundf(f->along / SLAB));
    const float b = fabsf(f->across - SLAB * roundf(f->across / SLAB));

    _pc_mix_color(color, joint, 0.55f * _pc_fill(fminf(a, b) - 0.45f));
}

/*
 * Boards across the path. Each row takes any of the 16 in the picture and
 * starts where it likes, so that no nails line up.
 */
static void paint_boards(float color[3], const PC_GROUND_ART *art,
                         const PC_SPOT *spot, const FRAME *f)
{
    static const float beam[3] = {142.0f, 102.0f, 70.0f};
    const int row = (int)floorf(f->along / BOARD_WIDTH);
    const float at = f->across / BOARD_LENGTH + 0.5f +
                     (float)(_pc_hash_cell(row, 7, 0x42u) >> 5 & 7) / 8.0f;
    const int column = (int)floorf(at);
    const uint32_t h = _pc_hash_cell(row, column, 0x42u);
    const PC_STRIP *strip = &spot->strip;
    float edge;

    _pc_sample_part(color, &art->pictures[PC_PICTURE_PLANKS],
                (int)(h & 3) * PC_PIECE_SIDE, (int)(h >> 2 & 3) * 16,
                PC_PIECE_SIDE, 16, (at - (float)column) * PC_PIECE_SIDE,
                (f->along / BOARD_WIDTH - (float)row) * 16.0f);
    if (strip->path == NULL) {
        return;
    }
    edge = strip->path->half - fabsf(strip->across);
    _pc_mix_color(color, beam, _pc_fill(edge - BEAM));
    scale(color, 1.0f - 0.5f * _pc_cover(edge, BEAM, BEAM + 1.0f));
}

/* Bays on both sides, square to the path. */
static void paint_bays(float color[3], const PC_STRIP *strip, float paint)
{
    const float depth = strip->path->half - fabsf(strip->across);
    const float at =
        strip->along - BAY_WIDTH * roundf(strip->along / BAY_WIDTH);

    _pc_mix_color(color, _pc_paint_white,
                  paint * _pc_fill(fabsf(at) - 1.2f) *
                      _pc_cover(depth, 3.0f, BAY_DEPTH));
}

void _pc_paint_surface(float color[3], const PC_GROUND_ART *art,
                       const PC_SPOT *spot, float wear, int gx, int gy)
{
    const float x = _pc_to_world(gx), y = _pc_to_world(gy);
    const FRAME f = get_frame(spot, x, y);
    uint32_t h;

    switch (spot->surface) {
    case PC_SURFACE_FAIRWAY:
        paint_mown(color, x * 0.94f + y * 0.34f, 21.0f, 0.06f);
        break;
    case PC_SURFACE_GREEN:
        paint_mown(color, x * 0.5f - y * 0.86f, 9.0f, 0.035f);
        break;
    case PC_SURFACE_WHEAT:
        paint_rows(color, art, &f, 6.0f, 0.0f, x, y, gx, gy);
        break;
    case PC_SURFACE_CROP:
        paint_rows(color, art, &f, 12.0f, 0.95f, x, y, gx, gy);
        break;
    case PC_SURFACE_PLANKS:
        paint_boards(color, art, spot, &f);
        break;
    case PC_SURFACE_LOT:
        if (spot->strip.path != NULL) {
            paint_bays(color, &spot->strip, 1.0f - 0.22f * wear);
        }
        break;
    case PC_SURFACE_RUNWAY:
        h = _pc_hash_cell((int)floorf(f.along / SLAB),
                          (int)floorf(f.across / SLAB), 0x52u);
        scale(color, 0.80f * (0.965f + 0.07f * (float)(h & 255) / 255.0f));
        paint_slabs(color, &f);
        if (spot->strip.path != NULL && !spot->strip.path->closed) {
            _pc_paint_runway(color, art, &spot->strip, 0.92f - 0.5f * wear);
        }
        break;
    case PC_SURFACE_CONCRETE:
        paint_slabs(color, &f);
        break;
    default:
        break;
    }
}
