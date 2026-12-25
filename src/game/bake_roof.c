/* Flat roofs, seen from above, lit from the north west. Sizes in pixels. */
#include <math.h>

#include "bake_internal.h"

#define PARAPET 5.0f
#define UNIT_WIDTH 22.0f
#define UNIT_HEIGHT 16.0f

static bool is_inside(float x, float y, float left, float top)
{
    return x >= left && x < left + UNIT_WIDTH && y >= top &&
           y < top + UNIT_HEIGHT;
}

void _pc_paint_roof(float color[3], const PC_GROUND_ART *art,
                    const PC_SPOT *spot, int gx, int gy)
{
    static const struct {
        PC_TERRAIN_TYPE terrain;
        float tint[3];
    } roofs[] = {
        {PC_TERRAIN_GRAVEL, {0.95f, 0.95f, 1.0f}},
        {PC_TERRAIN_DIRT, {1.25f, 0.8f, 0.7f}},
        {PC_TERRAIN_SAND, {0.6f, 0.7f, 0.85f}},
        {PC_TERRAIN_GRAVEL, {0.75f, 1.0f, 0.85f}},
    };
    static const struct {
        PC_TERRAIN_TYPE terrain;
        float tint[3];
    } kinds[PC_BUILDING_KINDS] = {
        [PC_BUILDING_HOME] = {PC_TERRAIN_DIRT, {1.5f, 0.85f, 0.65f}},
        [PC_BUILDING_SHOP] = {PC_TERRAIN_GRAVEL, {0.8f, 0.95f, 1.2f}},
        [PC_BUILDING_OFFICE] = {PC_TERRAIN_GRAVEL, {0.95f, 0.95f, 1.0f}},
        [PC_BUILDING_WAREHOUSE] = {PC_TERRAIN_GRAVEL, {1.15f, 1.2f, 1.25f}},
        [PC_BUILDING_CLOCK] = {PC_TERRAIN_SAND, {0.95f, 0.8f, 0.6f}},
        [PC_BUILDING_MARKET] = {PC_TERRAIN_DIRT, {1.3f, 0.65f, 0.55f}},
    };
    static const float stone[3] = {196.0f, 188.0f, 170.0f};
    static const float metal[3] = {150.0f, 158.0f, 168.0f};
    static const float dark[3] = {30.0f, 28.0f, 30.0f};
    const PC_BUILDING *b = spot->building;
    /* For plain ones: by place, as a chunk's bake has only what is near. */
    const int any = ((int)floorf(b->left / 8.0f) +
                     (int)floorf(b->top / 8.0f)) & 3;
    const PC_TERRAIN_TYPE terrain = b->kind == PC_BUILDING_PLAIN
                                        ? roofs[any].terrain
                                        : kinds[b->kind].terrain;
    const float *tint = b->kind == PC_BUILDING_PLAIN ? roofs[any].tint
                                                     : kinds[b->kind].tint;
    const float x = _pc_to_world(gx), y = _pc_to_world(gy);
    const float left = b->left + b->width * 0.25f;
    const float top = b->top + b->height * 0.25f;
    int i;

    _pc_sample_ground(color, art, terrain, false, gx, gy);
    for (i = 0; i < 3; i++) {
        color[i] = fminf(color[i] * tint[i], 255.0f);
    }
    if (b->width > 2.0f * UNIT_WIDTH && b->height > 2.0f * UNIT_HEIGHT) {
        if (is_inside(x, y, left, top)) {
            _pc_mix_color(color, metal, 1.0f);
        } else if (is_inside(x, y, left + 6.0f, top + 6.0f)) {
            _pc_mix_color(color, dark, 0.55f); /* the unit's shadow */
        }
    }
    /* The parapet and the line its shade leaves inside it */
    _pc_mix_color(color, dark, 0.5f * _pc_cover(spot->border, PARAPET, 7.5f));
    _pc_mix_color(color, stone, _pc_cover(spot->border, 0.8f, PARAPET));
    _pc_mix_color(color, dark, _pc_cover(spot->border, -1.0f, 0.8f));
}
