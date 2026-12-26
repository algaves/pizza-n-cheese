/*
 * The walls of the coast are not part of the ground's picture, so the shadows
 * that are baked into it are looked up for them, once, at load.
 */
#include <math.h>
#include <string.h>

#include "pc/bake.h"

#include "bake_internal.h"
#include "relief_internal.h"

#define BLOCK 8 /* cells of the heights, each way in a chunk */
#define STEP (PC_HEIGHT_CELL / PC_WALL_LIGHT_STEPS)

/* Whether a wall runs through a cell. */
static bool has_wall(const PC_HEIGHTS *h, int column, int row)
{
    PC_COAST c[4];
    int i, land = 0;

    pc_get_height_cell(h, column, row, c);
    for (i = 0; i < 4; i++) {
        land += c[i].inland > 0.0f;
    }
    return land > 0 && land < 4;
}

/* A ramp runs out from its wall, over cells that have none. */
static bool is_near_ramp(const PC_HEIGHTS *h, int column, int row)
{
    const float x = PC_HEIGHT_ORIGIN + (column + 0.5f) * PC_HEIGHT_CELL;
    const float y = PC_HEIGHT_ORIGIN + (row + 0.5f) * PC_HEIGHT_CELL;
    int i;

    for (i = 0; i < h->ramp_count; i++) {
        const PC_RAMP *r = &h->ramps[i];
        const float dx = x - r->top[0], dy = y - r->top[1];
        const float down = dx * r->axis[0] + dy * r->axis[1];
        const float across = dy * r->axis[0] - dx * r->axis[1];

        if (down > -PC_HEIGHT_CELL && down < r->length + PC_HEIGHT_CELL &&
            fabsf(across) < r->half_width + PC_HEIGHT_CELL) {
            return true;
        }
    }
    return false;
}

/* Also the cells beside one: a wall's top reaches into them. */
static bool is_near_wall(const PC_HEIGHTS *h, int column, int row)
{
    int x, y;

    for (y = row - 1; y <= row + 1; y++) {
        for (x = column - 1; x <= column + 1; x++) {
            if (has_wall(h, x, y)) {
                return true;
            }
        }
    }
    return false;
}

static void fill_cell(uint8_t *light, const PC_NEARBY *nearby, int column,
                      int row)
{
    int x, y;

    for (y = 0; y <= PC_WALL_LIGHT_STEPS; y++) {
        for (x = 0; x <= PC_WALL_LIGHT_STEPS; x++) {
            const int i = column * PC_WALL_LIGHT_STEPS + x;
            const int j = row * PC_WALL_LIGHT_STEPS + y;
            const float wx = PC_HEIGHT_ORIGIN + i * STEP;
            const float wy = PC_HEIGHT_ORIGIN + j * STEP;
            PC_SPOT spot;
            float left;

            pc_get_level_spot(&spot, &nearby->level, &nearby->roads, wx, wy);
            left = (spot.shadow ? _PC_SHADE : 1.0f) *
                   (1.0f - 0.5f * _pc_get_shade(&nearby->level, wx, wy));
            light[j * PC_WALL_LIGHT_SIDE + i] = (uint8_t)(left * 255.0f + 0.5f);
        }
    }
}

void _pc_fill_wall_light(PC_DRIVE_SCENE *scene)
{
    static PC_NEARBY nearby;
    const PC_HEIGHTS *h = &scene->world.heights;
    int column, row, x, y;

    memset(scene->wall_light, 255, sizeof scene->wall_light);
    if (h->drop <= 0.0f) {
        return;
    }
    for (row = 0; row < PC_HEIGHT_SIDE; row += BLOCK) {
        for (column = 0; column < PC_HEIGHT_SIDE; column += BLOCK) {
            bool found = false;

            for (y = row; y < row + BLOCK; y++) {
                for (x = column; x < column + BLOCK; x++) {
                    if (!is_near_wall(h, x, y) && !is_near_ramp(h, x, y)) {
                        continue;
                    }
                    if (!found) {
                        pc_find_nearby(&nearby, &scene->level, &scene->roads,
                                       PC_HEIGHT_ORIGIN +
                                           column * PC_HEIGHT_CELL,
                                       PC_HEIGHT_ORIGIN +
                                           row * PC_HEIGHT_CELL);
                        found = true;
                    }
                    fill_cell(scene->wall_light, &nearby, x, y);
                }
            }
        }
    }
}

float _pc_get_wall_light(const uint8_t *light, float x, float y)
{
    const float u = fminf(fmaxf((x - PC_HEIGHT_ORIGIN) / STEP, 0.0f),
                          (float)(PC_WALL_LIGHT_SIDE - 2));
    const float v = fminf(fmaxf((y - PC_HEIGHT_ORIGIN) / STEP, 0.0f),
                          (float)(PC_WALL_LIGHT_SIDE - 2));
    const int i = (int)u, j = (int)v;
    const float fx = u - (float)i, fy = v - (float)j;
    const uint8_t *at = &light[j * PC_WALL_LIGHT_SIDE + i];
    const float north = at[0] + (at[1] - at[0]) * fx;
    const float south = at[PC_WALL_LIGHT_SIDE] +
                        (at[PC_WALL_LIGHT_SIDE + 1] - at[PC_WALL_LIGHT_SIDE]) * fx;

    return (north + (south - north) * fy) / 255.0f;
}
