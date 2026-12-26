/*
 * Where the land ends inside a cell of the heights: found in the level once, at
 * load, so that what is drawn and what stops a vehicle follow the picture.
 */
#include <math.h>

#include "heights_internal.h"
#include "level_internal.h"

/* A coast this near a cell's corner may run through the cell. */
#define NEAR 80.0f
#define HALVINGS 8 /* of 10 pixels, to find where the coast crosses */

/*
 * No corner of a part that the edge crosses is this far from it, but where the
 * distance jumps: then the edge would be too far to one side between corners.
 */
#define FARTHEST (1.5f * PC_FINE_STEP)

/* A corner of the fine grid, the same from each cell that shares it. */
static float get_place(int cell, int i)
{
    return PC_HEIGHT_ORIGIN + (cell * PC_FINE + i) * PC_FINE_STEP;
}

static float find_inland(const PC_NEARBY *near, float x, float y, bool *sand)
{
    PC_SPOT coast;

    _pc_get_coast(&coast, &near->roads, x, y);
    if (sand != NULL) {
        *sand = !coast.seawall;
    }
    return fminf(fmaxf(coast.shore - coast.beach, -FARTHEST), FARTHEST);
}

/* Where the coast crosses from (x, y), one step east or south. */
static uint8_t find_crossing(const PC_NEARBY *near, float x, float y,
                             bool east, float first)
{
    float from = 0.0f, to = PC_FINE_STEP;
    int i;

    for (i = 0; i < HALVINGS; i++) {
        const float at = (from + to) / 2.0f;
        const float here = find_inland(near, east ? x + at : x,
                                       east ? y : y + at, NULL);

        if ((here > 0.0f) == (first > 0.0f)) {
            from = at;
        } else {
            to = at;
        }
    }
    return (uint8_t)((from + to) / 2.0f / PC_FINE_STEP * 255.0f + 0.5f);
}

bool _pc_refine_heights(PC_HEIGHTS *h, const PC_NEARBY *near, int column,
                        int row)
{
    const PC_COAST *node = &h->nodes[row * (PC_HEIGHT_SIDE + 1) + column];
    const float corners[4] = {node[0].inland, node[1].inland,
                              node[PC_HEIGHT_SIDE + 1].inland,
                              node[PC_HEIGHT_SIDE + 2].inland};
    bool sand[PC_FINE + 1][PC_FINE + 1];
    PC_FINE_CELL f = {0};
    int land = 0, i, x, y;
    float nearest = NEAR + 1.0f;

    for (i = 0; i < 4; i++) {
        nearest = fminf(nearest, fabsf(corners[i]));
        land += corners[i] > 0.0f;
    }
    if (nearest > NEAR && (land == 0 || land == 4)) {
        return true;
    }
    land = 0;
    for (y = 0; y <= PC_FINE; y++) {
        for (x = 0; x <= PC_FINE; x++) {
            f.inland[y][x] = find_inland(near, get_place(column, x),
                                         get_place(row, y), &sand[y][x]);
            land += f.inland[y][x] > 0.0f;
        }
    }
    if (land == 0 || land == (PC_FINE + 1) * (PC_FINE + 1)) {
        return true;
    }
    for (y = 0; y <= PC_FINE; y++) {
        for (x = 0; x <= PC_FINE; x++) {
            const float *at = &f.inland[y][x];
            const float px = get_place(column, x), py = get_place(row, y);

            if (x < PC_FINE && (at[0] > 0.0f) != (at[1] > 0.0f)) {
                f.across[y][x] = find_crossing(near, px, py, true, at[0]);
            }
            if (y < PC_FINE &&
                (at[0] > 0.0f) != (at[PC_FINE + 1] > 0.0f)) {
                f.down[y][x] = find_crossing(near, px, py, false, at[0]);
            }
            if (x < PC_FINE && y < PC_FINE &&
                (sand[y][x] || sand[y][x + 1] || sand[y + 1][x] ||
                 sand[y + 1][x + 1])) {
                f.sand |= (uint16_t)(1u << (y * PC_FINE + x));
            }
        }
    }
    if (h->fine_count == PC_MAX_FINE_CELLS) {
        return false;
    }
    h->fine[h->fine_count++] = f;
    h->fine_at[row * PC_HEIGHT_SIDE + column] = (uint16_t)h->fine_count;

    return true;
}
