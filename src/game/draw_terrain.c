/* The ground: one textured square per map cell in sight, from one atlas. */
#include <math.h>

#include "drive_scene_internal.h"

#define MAX_TILES (PC_MAX_DRAW_VERTICES / 4) /* per draw call */

typedef struct TILE_BATCH {
    PC_VERTEX vertices[MAX_TILES * 4];
    int indices[MAX_TILES * 6];
    int count; /* tiles */
} TILE_BATCH;

static void flush_tiles(PC_GRAPHICS *g, const PC_TEXTURE *atlas,
                        TILE_BATCH *batch)
{
    pc_draw_geometry(g, atlas, batch->vertices, batch->count * 4,
                     batch->indices, batch->count * 6);
    batch->count = 0;
}

static void add_tile(PC_GRAPHICS *g, const PC_TEXTURE *atlas,
                     TILE_BATCH *batch, float x, float y, float size, int tile)
{
    static const int corners[6] = {0, 1, 2, 0, 2, 3};
    static const PC_COLOR white = {255, 255, 255, 255};
    const float width = (float)pc_get_texture_width(atlas);
    const float height = (float)pc_get_texture_height(atlas);
    const float left = (float)(tile % _PC_ATLAS_COLUMNS * _PC_ATLAS_CELL +
                               _PC_ATLAS_BORDER);
    const float top = (float)(tile / _PC_ATLAS_COLUMNS * _PC_ATLAS_CELL +
                              _PC_ATLAS_BORDER);
    const int first = batch->count * 4;
    int i;

    for (i = 0; i < 4; i++) {
        PC_VERTEX *v = &batch->vertices[first + i];
        const bool right = i == 1 || i == 2;
        const bool bottom = i >= 2;

        v->x = right ? x + size : x;
        v->y = bottom ? y + size : y;
        v->u = (left + (right ? _PC_ATLAS_TILE : 0)) / width;
        v->v = (top + (bottom ? _PC_ATLAS_TILE : 0)) / height;
        v->color = white;
    }
    for (i = 0; i < 6; i++) {
        batch->indices[batch->count * 6 + i] = first + corners[i];
    }
    if (++batch->count == MAX_TILES) {
        flush_tiles(g, atlas, batch);
    }
}

/* Cells past the map are asphalt too, so the ground has no edge. */
void _pc_draw_terrain(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                      const PC_TRANSFORM *view, float cx, float cy,
                      float radius)
{
    const PC_TERRAIN_MAP map = pc_get_world_map(&scene->world);
    const float size = map.tile_size;
    const int left = (int)floorf((cx - radius - map.origin_x) / size);
    const int top = (int)floorf((cy - radius - map.origin_y) / size);
    const int right = (int)floorf((cx + radius - map.origin_x) / size);
    const int bottom = (int)floorf((cy + radius - map.origin_y) / size);
    /* A tile's half diagonal on screen: the view only turns and scales. */
    const float margin = size * 0.75f * hypotf(view->a, view->b);
    TILE_BATCH batch;
    int width, height, column, row;

    pc_get_graphics_size(g, &width, &height);
    batch.count = 0;
    for (row = top; row <= bottom; row++) {
        for (column = left; column <= right; column++) {
            const float x = map.origin_x + column * size;
            const float y = map.origin_y + row * size;
            float sx = x + size / 2.0f, sy = y + size / 2.0f;

            pc_transform_coordinates(view, &sx, &sy);
            if (sx > -margin && sy > -margin && sx < width + margin &&
                sy < height + margin) {
                add_tile(g, scene->tile_atlas, &batch, x, y, size,
                         _pc_get_ground_tile(&map, column, row));
            }
        }
    }
    flush_tiles(g, scene->tile_atlas, &batch);
}
