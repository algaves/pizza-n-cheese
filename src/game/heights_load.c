/* The heights read from the level, once, at load. */
#include "pc/heights.h"

#include <math.h>

#include "pc/bake.h"

#include "heights_internal.h"
#include "level_internal.h"

#define FAR 260.0f /* past the deepest beach */
#define BLOCK 8    /* cells each way looked at together: a chunk */
static float limit(float value)
{
    return fminf(fmaxf(value, -FAR), FAR);
}

/* What is of a pier or a bridge on supports in any part of it is solid. */
static void flatten(PC_HEIGHTS *h, int column, int row, const PC_SPOT *spot)
{
    uint8_t *flat = &h->flat[row * PC_HEIGHT_SIDE + column];

    if (*flat != PC_FLAT_SOLID) {
        *flat = spot->bridge && spot->road.bridge->clear ? PC_FLAT_SPAN
                                                         : PC_FLAT_SOLID;
    }
}

#define SAMPLES 5 /* each way in a cell: narrower than any pier */

/*
 * A pier may pass between a cell's corners, so the cells by the shore are
 * looked into too.
 */
static void find_piers(PC_HEIGHTS *h, const PC_NEARBY *near, int column,
                       int row)
{
    const PC_COAST *node = &h->nodes[row * (PC_HEIGHT_SIDE + 1) + column];
    const float step = PC_HEIGHT_CELL / SAMPLES;
    int i;

    if (node->shore > PC_HEIGHT_CELL * 2.0f) {
        return; /* well inland */
    }
    for (i = 0; i < SAMPLES * SAMPLES; i++) {
        PC_SPOT spot;

        if (h->flat[row * PC_HEIGHT_SIDE + column] == PC_FLAT_SOLID) {
            return;
        }
        pc_get_level_spot(&spot, &near->level, &near->roads,
                          PC_HEIGHT_ORIGIN + column * PC_HEIGHT_CELL +
                              (i % SAMPLES + 0.5f) * step,
                          PC_HEIGHT_ORIGIN + row * PC_HEIGHT_CELL +
                              (i / SAMPLES + 0.5f) * step);
        if (spot.bridge || spot.surface == PC_SURFACE_PLANKS) {
            flatten(h, column, row, &spot);
        }
    }
}

static bool fill_block(PC_HEIGHTS *h, const PC_NEARBY *near, int column,
                       int row)
{
    int x, y;

    for (y = row; y <= row + BLOCK; y++) {
        for (x = column; x <= column + BLOCK; x++) {
            PC_COAST *node = &h->nodes[y * (PC_HEIGHT_SIDE + 1) + x];
            const float px = PC_HEIGHT_ORIGIN + x * PC_HEIGHT_CELL;
            const float py = PC_HEIGHT_ORIGIN + y * PC_HEIGHT_CELL;
            PC_SPOT spot, coast;

            pc_get_level_spot(&spot, &near->level, &near->roads, px, py);
            if (spot.bridge || spot.surface == PC_SURFACE_PLANKS) {
                int i;

                for (i = 0; i < 4; i++) {
                    const int cx = x - i % 2, cy = y - i / 2;

                    if (cx >= 0 && cy >= 0 && cx < PC_HEIGHT_SIDE &&
                        cy < PC_HEIGHT_SIDE) {
                        flatten(h, cx, cy, &spot);
                    }
                }
            }
            /* The coast alone: a road or a zone says nothing of the sea. */
            _pc_get_coast(&coast, &near->roads, px, py);
            node->shore = limit(coast.shore);
            node->beach = coast.beach;
            node->inland = limit(coast.shore - coast.beach);
        }
    }
    for (y = row; y < row + BLOCK && y < PC_HEIGHT_SIDE; y++) {
        for (x = column; x < column + BLOCK && x < PC_HEIGHT_SIDE; x++) {
            find_piers(h, near, x, y);
            if (!_pc_refine_heights(h, near, x, y)) {
                return false;
            }
        }
    }
    return true;
}

static void place_ramps(PC_HEIGHTS *h, const PC_LEVEL *level)
{
    int i;

    h->ramp_count = level->ramp_count;
    for (i = 0; i < level->ramp_count; i++) {
        const PC_RAMP_LINE *line = &level->ramps[i];
        const float turn = line->angle * 3.14159265358979323846f / 180.0f;
        PC_RAMP *r = &h->ramps[i];

        r->top[0] = line->x;
        r->top[1] = line->y;
        r->axis[0] = cosf(turn);
        r->axis[1] = sinf(turn);
        r->length = line->length;
        r->half_width = line->width / 2.0f;
        r->sand = line->sand;
        /* Down to what is there, found before the ramp is. */
        r->fall = 0.0f;
    }
    for (i = 0; i < h->ramp_count; i++) {
        PC_RAMP *r = &h->ramps[i];
        const int count = h->ramp_count;

        h->ramp_count = 0;
        r->fall = -pc_get_height(h, r->top[0] + r->axis[0] * r->length,
                                 r->top[1] + r->axis[1] * r->length);
        h->ramp_count = count;
    }
}

bool pc_fill_heights(PC_HEIGHTS *h, const PC_LEVEL *level,
                     const PC_ROAD_NETWORK *network)
{
    static PC_NEARBY nearby;
    int column, row, i;

    for (i = 0; i < PC_HEIGHT_SIDE * PC_HEIGHT_SIDE; i++) {
        h->flat[i] = 0;
        h->fine_at[i] = 0;
    }
    h->fine_count = h->ramp_count = 0;
    for (row = 0; row < PC_HEIGHT_SIDE; row += BLOCK) {
        for (column = 0; column < PC_HEIGHT_SIDE; column += BLOCK) {
            pc_find_nearby(&nearby, level, network,
                           PC_HEIGHT_ORIGIN + column * PC_HEIGHT_CELL,
                           PC_HEIGHT_ORIGIN + row * PC_HEIGHT_CELL);
            if (!fill_block(h, &nearby, column, row)) {
                return false;
            }
        }
    }
    place_ramps(h, level);

    return true;
}
