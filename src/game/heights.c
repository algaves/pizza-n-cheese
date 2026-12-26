#include "pc/heights.h"

#include <math.h>

#include "pc/bake.h"

#define SHORE_LIMIT 40.0f
#define BLOCK 8 /* cells each way looked at together: a chunk */

static float limit(float shore)
{
    return fminf(fmaxf(shore, -SHORE_LIMIT), SHORE_LIMIT);
}

static void fill_block(PC_HEIGHTS *h, const PC_NEARBY *near, int column,
                       int row)
{
    int x, y;

    for (y = row; y <= row + BLOCK; y++) {
        for (x = column; x <= column + BLOCK; x++) {
            PC_SPOT spot;

            pc_get_level_spot(&spot, &near->level, &near->roads,
                              PC_HEIGHT_ORIGIN + x * PC_HEIGHT_CELL,
                              PC_HEIGHT_ORIGIN + y * PC_HEIGHT_CELL);
            h->shore[y * (PC_HEIGHT_SIDE + 1) + x] = limit(spot.shore);
            if (spot.bridge || spot.surface == PC_SURFACE_PLANKS) {
                int i;

                for (i = 0; i < 4; i++) {
                    const int cx = x - i % 2, cy = y - i / 2;

                    if (cx >= 0 && cy >= 0 && cx < PC_HEIGHT_SIDE &&
                        cy < PC_HEIGHT_SIDE) {
                        h->flat[cy * PC_HEIGHT_SIDE + cx] = 1;
                    }
                }
            }
        }
    }
}

void pc_fill_heights(PC_HEIGHTS *h, const PC_LEVEL *level,
                     const PC_ROAD_NETWORK *network)
{
    static PC_NEARBY nearby;
    int column, row, i;

    for (i = 0; i < PC_HEIGHT_SIDE * PC_HEIGHT_SIDE; i++) {
        h->flat[i] = 0;
    }
    for (row = 0; row < PC_HEIGHT_SIDE; row += BLOCK) {
        for (column = 0; column < PC_HEIGHT_SIDE; column += BLOCK) {
            pc_find_nearby(&nearby, level, network,
                           PC_HEIGHT_ORIGIN + column * PC_HEIGHT_CELL,
                           PC_HEIGHT_ORIGIN + row * PC_HEIGHT_CELL);
            fill_block(h, &nearby, column, row);
        }
    }
}

void pc_get_height_cell(const PC_HEIGHTS *h, int column, int row,
                        float shore[4])
{
    const bool inside = column >= 0 && row >= 0 && column < PC_HEIGHT_SIDE &&
                        row < PC_HEIGHT_SIDE;
    int i;

    for (i = 0; i < 4; i++) {
        const int x = column + (i == 1 || i == 2), y = row + (i >= 2);

        if (!inside) {
            shore[i] = -SHORE_LIMIT; /* the open sea */
        } else if (h->flat[row * PC_HEIGHT_SIDE + column]) {
            shore[i] = SHORE_LIMIT;
        } else {
            shore[i] = h->shore[y * (PC_HEIGHT_SIDE + 1) + x];
        }
    }
}

float pc_get_ramp_place(const PC_HEIGHTS *h, float x, float y)
{
    const PC_RAMP *r = &h->ramp;
    const float dx = x - r->top[0], dy = y - r->top[1];
    const float along = dx * r->axis[0] + dy * r->axis[1];
    const float across = dy * r->axis[0] - dx * r->axis[1];

    if (h->drop <= 0.0f || r->length <= 0.0f || along < 0.0f ||
        along > r->length || fabsf(across) > r->half_width) {
        return -1.0f;
    }
    return along / r->length;
}

float pc_get_height(const PC_HEIGHTS *h, float x, float y)
{
    const float u = (x - PC_HEIGHT_ORIGIN) / PC_HEIGHT_CELL;
    const float v = (y - PC_HEIGHT_ORIGIN) / PC_HEIGHT_CELL;
    const int column = (int)floorf(u), row = (int)floorf(v);
    const float fx = u - (float)column, fy = v - (float)row;
    const float down = pc_get_ramp_place(h, x, y);
    float s[4], shore;

    if (h->drop <= 0.0f) {
        return 0.0f;
    }
    if (down >= 0.0f) {
        return -h->drop * down;
    }
    pc_get_height_cell(h, column, row, s);
    shore = (s[0] + (s[1] - s[0]) * fx) * (1.0f - fy) +
            (s[3] + (s[2] - s[3]) * fx) * fy;

    return shore > 0.0f ? 0.0f : -h->drop;
}
