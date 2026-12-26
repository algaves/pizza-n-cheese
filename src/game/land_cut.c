/*
 * The land in a cell that its edge runs through, as polygons, and the edge
 * itself. Each part of the cell is cut by one line between the crossings found
 * at load: two parts share a crossing, so the edge has no gaps and no steps.
 */
#include "pc/heights.h"

typedef struct PART {
    PC_VEC2 corners[4], crossings[4]; /* clockwise from the north west */
    bool land[4];
} PART;

static float get_place(int cell, int i)
{
    return PC_HEIGHT_ORIGIN + (cell * PC_FINE + i) * PC_FINE_STEP;
}

static PART get_part(const PC_FINE_CELL *f, int column, int row, int x, int y)
{
    const float left = get_place(column, x), right = get_place(column, x + 1);
    const float top = get_place(row, y), bottom = get_place(row, y + 1);
    const float step = PC_FINE_STEP / 255.0f;
    const PART part = {{{left, top}, {right, top}, {right, bottom},
                        {left, bottom}},
                       {{left + f->across[y][x] * step, top},
                        {right, top + f->down[y][x + 1] * step},
                        {left + f->across[y + 1][x] * step, bottom},
                        {left, top + f->down[y][x] * step}},
                       {f->inland[y][x] > 0.0f, f->inland[y][x + 1] > 0.0f,
                        f->inland[y + 1][x + 1] > 0.0f,
                        f->inland[y + 1][x] > 0.0f}};

    return part;
}

static void add_point(PC_LAND_PIECE *piece, const PC_VEC2 at)
{
    piece->points[piece->count][0] = at[0];
    piece->points[piece->count][1] = at[1];
    piece->count++;
}

static void add_edge(PC_LAND_CUT *cut, const PC_VEC2 from, const PC_VEC2 to,
                     bool sand)
{
    PC_LAND_EDGE *e = &cut->edges[cut->edge_count++];

    e->from[0] = from[0];
    e->from[1] = from[1];
    e->to[0] = to[0];
    e->to[1] = to[1];
    e->sand = sand;
}

/* Around the part: the edge runs from where the land is left to where next. */
static void cut_part(PC_LAND_CUT *cut, const PART *p, bool sand)
{
    PC_LAND_PIECE *piece = &cut->pieces[cut->piece_count++];
    int i, k;

    piece->count = 0;
    for (i = 0; i < 4; i++) {
        const int next = (i + 1) % 4;

        if (p->land[i]) {
            add_point(piece, p->corners[i]);
        }
        if (p->land[i] == p->land[next]) {
            continue;
        }
        add_point(piece, p->crossings[i]);
        if (p->land[i]) {
            for (k = next; !p->land[(k + 1) % 4]; k = (k + 1) % 4) {
            }
            add_edge(cut, p->crossings[i], p->crossings[k], sand);
        }
    }
}

/* Whole parts in a row, from one to another, are one rectangle. */
static void add_run(PC_LAND_CUT *cut, int column, int row, int from, int to,
                    int y)
{
    const float left = get_place(column, from), right = get_place(column, to);
    const float top = get_place(row, y), bottom = get_place(row, y + 1);
    PC_LAND_PIECE *piece = &cut->pieces[cut->piece_count++];

    piece->count = 0;
    add_point(piece, (PC_VEC2){left, top});
    add_point(piece, (PC_VEC2){right, top});
    add_point(piece, (PC_VEC2){right, bottom});
    add_point(piece, (PC_VEC2){left, bottom});
}

void pc_cut_land(PC_LAND_CUT *cut, const PC_FINE_CELL *fine, int column,
                 int row)
{
    int x, y;

    cut->piece_count = cut->edge_count = 0;
    for (y = 0; y < PC_FINE; y++) {
        int from = 0; /* of the whole parts just before x */

        for (x = 0; x < PC_FINE; x++) {
            const PART p = get_part(fine, column, row, x, y);
            const int land = p.land[0] + p.land[1] + p.land[2] + p.land[3];

            if (land == 4) {
                continue;
            }
            if (from < x) {
                add_run(cut, column, row, from, x, y);
            }
            from = x + 1;
            if (land > 0) {
                cut_part(cut, &p,
                         (fine->sand >> (y * PC_FINE + x) & 1) != 0);
            }
        }
        if (from < PC_FINE) {
            add_run(cut, column, row, from, PC_FINE, y);
        }
    }
}
