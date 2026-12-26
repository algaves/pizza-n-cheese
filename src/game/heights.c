#include "pc/heights.h"

#include <math.h>

#include "pc/bake.h"

#include "level_internal.h"

#define FAR 260.0f /* past the deepest beach */
#define BLOCK 8    /* cells each way looked at together: a chunk */
#define LEAST_BEACH 12.0f

static float limit(float value)
{
    return fminf(fmaxf(value, -FAR), FAR);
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

        pc_get_level_spot(&spot, &near->level, &near->roads,
                          PC_HEIGHT_ORIGIN + column * PC_HEIGHT_CELL +
                              (i % SAMPLES + 0.5f) * step,
                          PC_HEIGHT_ORIGIN + row * PC_HEIGHT_CELL +
                              (i / SAMPLES + 0.5f) * step);
        if (spot.bridge || spot.surface == PC_SURFACE_PLANKS) {
            h->flat[row * PC_HEIGHT_SIDE + column] = 1;
            return;
        }
    }
}

static void fill_block(PC_HEIGHTS *h, const PC_NEARBY *near, int column,
                       int row)
{
    int x, y;

    for (y = row; y <= row + BLOCK; y++) {
        for (x = column; x <= column + BLOCK; x++) {
            PC_COAST *node = &h->nodes[y * (PC_HEIGHT_SIDE + 1) + x];
            PC_SPOT spot;

            pc_get_level_spot(&spot, &near->level, &near->roads,
                              PC_HEIGHT_ORIGIN + x * PC_HEIGHT_CELL,
                              PC_HEIGHT_ORIGIN + y * PC_HEIGHT_CELL);
            if (spot.bridge || spot.surface == PC_SURFACE_PLANKS) {
                int i;

                for (i = 0; i < 4; i++) {
                    const int cx = x - i % 2, cy = y - i / 2;

                    if (cx >= 0 && cy >= 0 && cx < PC_HEIGHT_SIDE &&
                        cy < PC_HEIGHT_SIDE) {
                        h->flat[cy * PC_HEIGHT_SIDE + cx] = 1;
                    }
                }
                _pc_get_under(&spot, &near->level, &near->roads,
                              PC_HEIGHT_ORIGIN + x * PC_HEIGHT_CELL,
                              PC_HEIGHT_ORIGIN + y * PC_HEIGHT_CELL);
            }
            node->shore = limit(spot.shore);
            node->beach = spot.beach;
            node->inland = limit(spot.shore - spot.beach);
        }
    }
    for (y = row; y < row + BLOCK && y < PC_HEIGHT_SIDE; y++) {
        for (x = column; x < column + BLOCK && x < PC_HEIGHT_SIDE; x++) {
            find_piers(h, near, x, y);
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

static bool is_inside(int column, int row)
{
    return column >= 0 && row >= 0 && column < PC_HEIGHT_SIDE &&
           row < PC_HEIGHT_SIDE;
}

void pc_get_bare_cell(const PC_HEIGHTS *h, int column, int row,
                      PC_COAST corners[4])
{
    const bool inside = is_inside(column, row);
    int i;

    for (i = 0; i < 4; i++) {
        const int x = column + (i == 1 || i == 2), y = row + (i >= 2);

        if (!inside) {
            corners[i] = (PC_COAST){-FAR, -FAR, 0.0f}; /* the open sea */
        } else {
            corners[i] = h->nodes[y * (PC_HEIGHT_SIDE + 1) + x];
        }
    }
}

void pc_get_height_cell(const PC_HEIGHTS *h, int column, int row,
                        PC_COAST corners[4])
{
    int i;

    pc_get_bare_cell(h, column, row, corners);
    if (is_inside(column, row) && h->flat[row * PC_HEIGHT_SIDE + column]) {
        for (i = 0; i < 4; i++) {
            corners[i] = (PC_COAST){FAR, FAR, 0.0f};
        }
    }
}

/* How far a beach's sand falls from its wall to the water. */
static float get_sand_fall(float beach)
{
    return beach < LEAST_BEACH
               ? 0.0f
               : fminf(PC_SAND_SLOPE * beach, PC_SAND_FALL);
}

float pc_get_coast_height(const PC_HEIGHTS *h, const PC_COAST *coast)
{
    float up;

    if (h->drop <= 0.0f || coast->inland > 0.0f) {
        return 0.0f;
    }
    if (coast->shore <= 0.0f || coast->beach < LEAST_BEACH) {
        return -h->drop;
    }
    up = fminf(coast->shore / coast->beach, 1.0f);

    return -h->drop + get_sand_fall(coast->beach) * up;
}

/* The coast at a point, between its cell's corners. */
static PC_COAST get_coast(const PC_HEIGHTS *h, float x, float y,
                          PC_COAST corners[4])
{
    const float u = (x - PC_HEIGHT_ORIGIN) / PC_HEIGHT_CELL;
    const float v = (y - PC_HEIGHT_ORIGIN) / PC_HEIGHT_CELL;
    const int column = (int)floorf(u), row = (int)floorf(v);
    const float fx = u - (float)column, fy = v - (float)row;
    const float w[4] = {(1.0f - fx) * (1.0f - fy), fx * (1.0f - fy), fx * fy,
                        (1.0f - fx) * fy};
    PC_COAST c = {0.0f, 0.0f, 0.0f};
    int i;

    pc_get_height_cell(h, column, row, corners);
    for (i = 0; i < 4; i++) {
        c.shore += w[i] * corners[i].shore;
        c.inland += w[i] * corners[i].inland;
        c.beach += w[i] * corners[i].beach;
    }
    return c;
}

const PC_RAMP *pc_find_ramp(const PC_HEIGHTS *h, float x, float y,
                            float *along)
{
    int i;

    for (i = 0; h->drop > 0.0f && i < h->ramp_count; i++) {
        const PC_RAMP *r = &h->ramps[i];
        const float dx = x - r->top[0], dy = y - r->top[1];
        const float down = dx * r->axis[0] + dy * r->axis[1];
        const float across = dy * r->axis[0] - dx * r->axis[1];

        if (down >= 0.0f && down <= r->length &&
            fabsf(across) <= r->half_width) {
            *along = down / r->length;
            return r;
        }
    }
    return NULL;
}

/*
 * How much of a ramp's height is left at a point across it: a mound of sand
 * slopes off at its sides, over the outer half. outward is the way there.
 */
static float get_flank(const PC_RAMP *r, float x, float y, float *outward)
{
    const float across = (y - r->top[1]) * r->axis[0] -
                         (x - r->top[0]) * r->axis[1];

    *outward = across < 0.0f ? -1.0f : 1.0f;
    return r->sand ? fminf(2.0f - 2.0f * fabsf(across) / r->half_width, 1.0f)
                   : 1.0f;
}

float pc_get_height(const PC_HEIGHTS *h, float x, float y)
{
    PC_COAST corners[4], coast;
    const PC_RAMP *r;
    float along, ground, side;

    if (h->drop <= 0.0f) {
        return 0.0f;
    }
    coast = get_coast(h, x, y, corners);
    ground = pc_get_coast_height(h, &coast);
    r = pc_find_ramp(h, x, y, &along);

    if (r == NULL || -r->fall * along <= ground) {
        return ground;
    }
    return ground + (-r->fall * along - ground) * get_flank(r, x, y, &side);
}

void pc_get_slope(const PC_HEIGHTS *h, float x, float y, PC_VEC2 downhill)
{
    PC_COAST s[4], coast;
    const PC_RAMP *r;
    float along, gx, gy, length, slope;

    downhill[0] = downhill[1] = 0.0f;
    if (h->drop <= 0.0f) {
        return;
    }
    r = pc_find_ramp(h, x, y, &along);
    if (r != NULL) {
        float side;
        const float flank = get_flank(r, x, y, &side);
        float lateral = 0.0f;

        if (flank < 1.0f) {
            coast = get_coast(h, x, y, s);
            lateral = fmaxf(-r->fall * along -
                                pc_get_coast_height(h, &coast), 0.0f) *
                      2.0f / r->half_width * side;
        }
        downhill[0] = r->axis[0] * r->fall / r->length * flank -
                      r->axis[1] * lateral;
        downhill[1] = r->axis[1] * r->fall / r->length * flank +
                      r->axis[0] * lateral;
        return;
    }
    coast = get_coast(h, x, y, s);
    if (coast.inland > 0.0f || coast.shore <= 0.0f ||
        coast.beach < LEAST_BEACH) {
        return;
    }
    gx = s[1].shore + s[2].shore - s[0].shore - s[3].shore;
    gy = s[2].shore + s[3].shore - s[0].shore - s[1].shore;
    length = hypotf(gx, gy);
    if (length > 0.0f) {
        slope = get_sand_fall(coast.beach) / coast.beach;
        downhill[0] = -gx / length * slope;
        downhill[1] = -gy / length * slope;
    }
}
