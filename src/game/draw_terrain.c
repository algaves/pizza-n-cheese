/* The ground: terrain tiles and the grid over them. */
#include <math.h>
#include <stddef.h>

#include "pc/shape.h"

#include "drive_scene_internal.h"

#define GRID_STEP 80.0f
#define MAX_TILES (PC_MAX_DRAW_VERTICES / 4) /* per draw call */

typedef struct TILE_BATCH {
    PC_VERTEX vertices[MAX_TILES * 4];
    int indices[MAX_TILES * 6];
    int count; /* tiles */
} TILE_BATCH;

static void flush_tiles(PC_GRAPHICS *g, TILE_BATCH *batch)
{
    pc_draw_geometry(g, NULL, batch->vertices, batch->count * 4,
                     batch->indices, batch->count * 6);
    batch->count = 0;
}

static void add_tile(PC_GRAPHICS *g, TILE_BATCH *batch, float x, float y,
                     float size, PC_COLOR color)
{
    static const int corners[6] = {0, 1, 2, 0, 2, 3};
    const int first = batch->count * 4;
    int i;

    for (i = 0; i < 4; i++) {
        PC_VERTEX *v = &batch->vertices[first + i];

        v->x = i == 1 || i == 2 ? x + size : x;
        v->y = i >= 2 ? y + size : y;
        v->u = 0.0f;
        v->v = 0.0f;
        v->color = color;
    }
    for (i = 0; i < 6; i++) {
        batch->indices[batch->count * 6 + i] = first + corners[i];
    }
    if (++batch->count == MAX_TILES) {
        flush_tiles(g, batch);
    }
}

/* Asphalt is the background. */
void _pc_draw_terrain(PC_GRAPHICS *g, const PC_WORLD *w, float cx, float cy,
                      float radius)
{
    static const PC_COLOR colors[PC_TERRAIN_COUNT] = {
        {150, 150, 150, 255}, /* ASPHALT */
        {168, 125, 80, 255},  /* DIRT */
        {190, 180, 160, 255}, /* GRAVEL */
        {105, 170, 80, 255},  /* GRASS */
        {235, 210, 130, 255}, /* SAND */
        {100, 75, 55, 255},   /* MUD */
        {80, 140, 215, 255},  /* WATER */
        {205, 240, 250, 255}, /* ICE */
    };
    const PC_TERRAIN_MAP map = pc_get_world_map(w);
    const float size = map.tile_size;
    int left = (int)floorf((cx - radius - map.origin_x) / size);
    int top = (int)floorf((cy - radius - map.origin_y) / size);
    int right = (int)floorf((cx + radius - map.origin_x) / size);
    int bottom = (int)floorf((cy + radius - map.origin_y) / size);
    TILE_BATCH batch;
    int column, row;

    pc_clear_graphics(g, colors[PC_TERRAIN_ASPHALT]);

    left = left > 0 ? left : 0;
    top = top > 0 ? top : 0;
    right = right < map.columns - 1 ? right : map.columns - 1;
    bottom = bottom < map.rows - 1 ? bottom : map.rows - 1;

    batch.count = 0;
    for (row = top; row <= bottom; row++) {
        for (column = left; column <= right; column++) {
            const int type = map.tiles[row * map.columns + column];

            if (type != PC_TERRAIN_ASPHALT) {
                add_tile(g, &batch, map.origin_x + column * size,
                         map.origin_y + row * size, size, colors[type]);
            }
        }
    }
    flush_tiles(g, &batch);
}

/* So that the camera's motion can be seen on plain ground. */
void _pc_draw_grid(PC_GRAPHICS *g, float cx, float cy, float radius,
                   float thickness)
{
    const PC_COLOR color = {0, 0, 0, 30};
    const float left = floorf((cx - radius) / GRID_STEP) * GRID_STEP;
    const float top = floorf((cy - radius) / GRID_STEP) * GRID_STEP;
    const int lines = (int)(2.0f * radius / GRID_STEP) + 2;
    int i;

    for (i = 0; i < lines; i++) {
        const float x = left + i * GRID_STEP;
        const float y = top + i * GRID_STEP;

        pc_draw_line(g, x, cy - radius, x, cy + radius, color, thickness);
        pc_draw_line(g, cx - radius, y, cx + radius, y, color, thickness);
    }
}
