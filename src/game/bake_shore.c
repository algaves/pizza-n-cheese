/* Where the land meets the water: beaches, waves and quays. Sizes in pixels. */
#include <math.h>

#include "bake_internal.h"

#define FILM 16.0f       /* of water through which the land shows */
#define TYRE_PERIOD 60.0f
#define COPING 6.0f
#define COPING_STONE 24.0f /* along the quay */

static const float foam_white[3] = {240.0f, 246.0f, 240.0f};

/* 0 at a, 1 at b, smooth between them; a may be the larger. */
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

static void paint_natural(float color[3], const PC_GROUND_ART *art,
                          PC_PICTURE picture, float amount, int gx, int gy)
{
    float over[3];

    if (amount > 0.0f) {
        _pc_sample_natural(over, &art->pictures[picture], gx, gy);
        _pc_mix_color(color, over, amount);
    }
}

/* The swash, thick at the line, and a thinner and broken wave behind it. */
static void paint_foam(float color[3], const PC_GROUND_ART *art, float d,
                       int gx, int gy)
{
    const float swash =
        d > -1.0f ? ramp(_PC_FOAM, -1.0f, d) : ramp(-11.0f, -1.0f, d);
    const float wave = ramp(5.0f, 0.0f, fabsf(d + 21.0f));
    float lace;

    if (swash <= 0.0f && wave <= 0.0f) {
        return;
    }
    lace = (float)_pc_get_texel(&art->pictures[PC_PICTURE_FOAM],
                                PC_SOURCE_SIDE, gx, gy)[0] / 255.0f;
    _pc_mix_color(color, foam_white,
                  0.88f * swash *
                      ramp(0.50f, 0.95f, lace * 0.55f + swash * 0.62f));
    _pc_mix_color(color, foam_white,
                  0.55f * wave *
                      ramp(0.55f, 0.95f, lace * 0.62f + wave * 0.42f));
}

/*
 * A coast with no beach: a stone coping, the face of the wall below it and its
 * shade on the water. The face is on the land's side of the waterline, so that
 * what is seen to be water is what grips as water.
 */
static void paint_seawall(float color[3], const PC_SPOT *spot)
{
    static const float stone[3] = {216.0f, 205.0f, 182.0f};
    static const float lit[3] = {240.0f, 233.0f, 214.0f};
    static const float face[3] = {128.0f, 117.0f, 104.0f};
    static const float foot[3] = {66.0f, 68.0f, 74.0f};
    static const float joint[3] = {84.0f, 82.0f, 84.0f};
    static const float shade[3] = {10.0f, 34.0f, 58.0f};
    const float d = spot->shore;
    const float cut =
        spot->shore_along -
        COPING_STONE * roundf(spot->shore_along / COPING_STONE);
    const float gap = _pc_fill(fabsf(cut) - 0.6f);

    if (d < 0.0f) {
        _pc_mix_color(color, shade, 0.55f * ramp(-16.0f, 0.0f, d));
    }
    _pc_mix_color(color, face, _pc_cover(d, 0.0f, _PC_SEAWALL_FACE));
    _pc_mix_color(color, foot, ramp(4.0f, 1.0f, d) * _pc_cover(d, 0.0f, 4.0f));
    _pc_mix_color(color, joint,
                  0.5f * gap * _pc_cover(d, 0.0f, _PC_SEAWALL_FACE));
    _pc_mix_color(color, stone,
                  _pc_cover(d, _PC_SEAWALL_FACE, _PC_SEAWALL_IN - 1.0f));
    _pc_mix_color(color, lit,
                  _pc_cover(d, _PC_SEAWALL_FACE, _PC_SEAWALL_FACE + 2.0f));
    _pc_mix_color(color, joint,
                  0.45f * gap *
                      _pc_cover(d, _PC_SEAWALL_FACE, _PC_SEAWALL_IN - 1.0f));
    _pc_mix_color(color, joint,
                  0.7f * _pc_cover(d, _PC_SEAWALL_IN - 1.0f, _PC_SEAWALL_IN));
}

float _pc_paint_shore(float color[3], const PC_GROUND_ART *art,
                      const PC_SPOT *spot, int gx, int gy)
{
    const float d = spot->shore, wet = spot->wet;
    /* About where vehicles start to sink */
    const float deep = ramp(-PC_SHALLOWS + 5.0f, -_PC_OPEN_SEA, d);

    if (d > (spot->seawall ? _PC_SEAWALL_IN : fmaxf(wet + 5.0f, _PC_FOAM))) {
        return 0.0f;
    }
    if (wet > 0.0f && d > -FILM) {
        paint_natural(color, art, PC_PICTURE_SAND_WET,
                      ramp(wet + 5.0f, wet - 5.0f, d), gx, gy);
        scale(color, 1.0f - 0.14f * ramp(wet * 0.6f, 0.0f, d));
    }
    if (d < 0.0f) {
        const uint8_t *sea = _pc_get_texel(&art->pictures[PC_PICTURE_SEA],
                                           PC_SEA_SIDE, gx, gy);
        const float under[3] = {sea[0], sea[1], sea[2]};

        if (deep < 1.0f) {
            paint_natural(color, art, PC_PICTURE_SHALLOWS,
                          0.45f + 0.55f * ramp(0.0f, -FILM, d), gx, gy);
        }
        _pc_mix_color(color, under, 0.30f * ramp(-22.0f, -PC_SHALLOWS, d));
        _pc_mix_color(color, under, deep);
    }
    paint_foam(color, art, d, gx, gy);
    if (spot->seawall) {
        paint_seawall(color, spot);
    }

    return d < 0.0f ? 0.35f + 0.65f * deep : 0.0f;
}

void _pc_paint_wall(float color[3], const PC_SPOT *spot)
{
    static const float stone[3] = {216.0f, 205.0f, 182.0f};
    static const float joint[3] = {84.0f, 82.0f, 84.0f};
    static const float rubber[3] = {60.0f, 60.0f, 66.0f};
    static const float side[3] = {66.0f, 82.0f, 92.0f};
    const float d = spot->wall;
    const float along =
        spot->wall_along - TYRE_PERIOD * roundf(spot->wall_along / TYRE_PERIOD);
    const float tyre = hypotf(along, d + 2.2f);

    if (d < -_PC_WALL_OUT || d > _PC_WALL_IN) {
        return;
    }
    if (d >= -1.0f) {
        const float cut = spot->wall_along -
                          COPING_STONE * roundf(spot->wall_along / COPING_STONE);

        _pc_mix_color(color, stone, _pc_cover(d, -1.0f, COPING));
        _pc_mix_color(color, joint, 0.6f * _pc_cover(d, COPING, COPING + 1.0f));
        _pc_mix_color(color, joint,
                      0.45f * _pc_cover(d, -1.0f, COPING) *
                          _pc_fill(fabsf(cut) - 0.5f));
    } else {
        _pc_mix_color(color, side, 0.85f * _pc_cover(d, -4.5f, 0.0f));
    }
    _pc_mix_color(color, rubber, _pc_fill(tyre - 4.6f));
    _pc_mix_color(color, side, 0.8f * _pc_fill(tyre - 1.7f));
}

/*
 * A walk by a sea wall has its own paving, and the islands take turns with
 * three for the rest.
 */
static PC_PICTURE choose_paving(const PC_GROUND_ART *art,
                                        const PC_SPOT *spot)
{
    static const PC_PICTURE districts[3] = {
        PC_PICTURE_PAVING, PC_PICTURE_PAVING_BRICK, PC_PICTURE_PAVING_STONE};
    const PC_PICTURE chosen =
        spot->seawall && spot->shore < _PC_PROMENADE
            ? PC_PICTURE_PAVING_PROMENADE
            : districts[spot->district % 3];

    return art->pictures[chosen].pixels != NULL ? chosen : PC_PICTURE_PAVING;
}

void _pc_sample_spot(float color[3], const PC_GROUND_ART *art,
                     const PC_SPOT *spot, int gx, int gy)
{
    if (pc_surfaces[spot->surface].picture == PC_PICTURE_PAVING) {
        _pc_sample_paving(color, art, choose_paving(art, spot), gx, gy);
    } else {
        _pc_sample_ground(color, art, spot->surface, gx, gy);
    }
}

float _pc_paint_ground(float color[3], const PC_GROUND_ART *art,
                       const PC_SPOT *spot, bool plain, float wear, int gx,
                       int gy)
{
    float calm = 0.0f;

    color[0] = color[1] = color[2] = 0.0f;
    if (spot->shore > -FILM) { /* else none of the land shows */
        _pc_sample_spot(color, art, spot, gx, gy);
        if (!plain && !spot->bridge && pc_surfaces[spot->surface].painted) {
            _pc_paint_surface(color, art, spot, wear, gx, gy);
        }
    }
    if (!plain || spot->shore < 0.0f) {
        calm = _pc_paint_shore(color, art, spot, gx, gy);
    }
    if (!plain) {
        _pc_paint_wall(color, spot);
        _pc_paint_road(color, spot, wear);
        if (spot->bridge) {
            _pc_paint_bridge(color, art, &spot->road);
        }
    }
    return calm;
}
