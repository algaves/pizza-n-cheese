/* The height of a point, and which way it slopes. */
#include "pc/heights.h"

#include <math.h>

#define FAR 260.0f /* past the deepest beach */
#define LEAST_BEACH 12.0f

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

/* Whether all of the cell is at the land's height, for who is up or below. */
static bool is_flat(const PC_HEIGHTS *h, int column, int row, bool below)
{
    const int flat = is_inside(column, row)
                         ? h->flat[row * PC_HEIGHT_SIDE + column]
                         : 0;

    return below ? flat == PC_FLAT_SOLID : flat != 0;
}

bool pc_has_deck(const PC_HEIGHTS *h, float x, float y)
{
    const int column = (int)floorf((x - PC_HEIGHT_ORIGIN) / PC_HEIGHT_CELL);
    const int row = (int)floorf((y - PC_HEIGHT_ORIGIN) / PC_HEIGHT_CELL);

    return is_inside(column, row) &&
           h->flat[row * PC_HEIGHT_SIDE + column] != 0;
}

bool pc_has_span(const PC_HEIGHTS *h, float x, float y)
{
    const int column = (int)floorf((x - PC_HEIGHT_ORIGIN) / PC_HEIGHT_CELL);
    const int row = (int)floorf((y - PC_HEIGHT_ORIGIN) / PC_HEIGHT_CELL);

    return is_inside(column, row) &&
           h->flat[row * PC_HEIGHT_SIDE + column] == PC_FLAT_SPAN;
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

const PC_FINE_CELL *pc_find_fine_cell(const PC_HEIGHTS *h, int column,
                                      int row)
{
    const int i = is_inside(column, row)
                      ? h->fine_at[row * PC_HEIGHT_SIDE + column]
                      : 0;

    return i > 0 ? &h->fine[i - 1] : NULL;
}

/* How far inland a point of a cut cell is; u and v are 0 to 1 across it. */
static float get_fine_inland(const PC_FINE_CELL *f, float u, float v)
{
    const float x = u * PC_FINE, y = v * PC_FINE;
    const int i = (int)fminf(x, PC_FINE - 1.0f);
    const int j = (int)fminf(y, PC_FINE - 1.0f);
    const float fx = x - (float)i, fy = y - (float)j;
    const float *north = f->inland[j], *south = f->inland[j + 1];

    return (north[i] * (1.0f - fx) + north[i + 1] * fx) * (1.0f - fy) +
           (south[i] * (1.0f - fx) + south[i + 1] * fx) * fy;
}

/*
 * The coast at a point, between its cell's corners; but where the land ends in
 * the cell comes from the fine grid, as the picture has it.
 */
static PC_COAST get_coast(const PC_HEIGHTS *h, float x, float y, bool below,
                          PC_COAST corners[4])
{
    const float u = (x - PC_HEIGHT_ORIGIN) / PC_HEIGHT_CELL;
    const float v = (y - PC_HEIGHT_ORIGIN) / PC_HEIGHT_CELL;
    const int column = (int)floorf(u), row = (int)floorf(v);
    const float fx = u - (float)column, fy = v - (float)row;
    const float w[4] = {(1.0f - fx) * (1.0f - fy), fx * (1.0f - fy), fx * fy,
                        (1.0f - fx) * fy};
    const PC_FINE_CELL *fine = pc_find_fine_cell(h, column, row);
    PC_COAST c = {0.0f, 0.0f, 0.0f};
    int i;

    if (below && !is_flat(h, column, row, true)) {
        pc_get_bare_cell(h, column, row, corners);
    } else {
        pc_get_height_cell(h, column, row, corners);
    }
    for (i = 0; i < 4; i++) {
        c.shore += w[i] * corners[i].shore;
        c.inland += w[i] * corners[i].inland;
        c.beach += w[i] * corners[i].beach;
    }
    if (fine != NULL && !is_flat(h, column, row, below)) {
        c.inland = get_fine_inland(fine, fx, fy);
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

static float get_height(const PC_HEIGHTS *h, float x, float y, bool below)
{
    PC_COAST corners[4], coast;
    const PC_RAMP *r;
    float along, ground, side;

    if (h->drop <= 0.0f) {
        return 0.0f;
    }
    coast = get_coast(h, x, y, below, corners);
    ground = pc_get_coast_height(h, &coast);
    r = pc_find_ramp(h, x, y, &along);

    if (r == NULL || -r->fall * along <= ground) {
        return ground;
    }
    return ground + (-r->fall * along - ground) * get_flank(r, x, y, &side);
}

float pc_get_height(const PC_HEIGHTS *h, float x, float y)
{
    return get_height(h, x, y, false);
}

float pc_get_height_below(const PC_HEIGHTS *h, float x, float y)
{
    return get_height(h, x, y, true);
}

void pc_get_slope(const PC_HEIGHTS *h, float x, float y, bool below,
                  PC_VEC2 downhill)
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
            coast = get_coast(h, x, y, below, s);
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
    coast = get_coast(h, x, y, below, s);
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
