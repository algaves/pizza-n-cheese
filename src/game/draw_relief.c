/*
 * The ground in sight, with its heights. With the eye straight
 * down, a level plane below the land is its picture shrunk about the point
 * under the eye. Drawn from the bottom up: the sea, the sand, the walls, the
 * ramps, the decks' posts, the land, its stone edge, the bridges and piers. The
 * land and the walls are cut where the coast is (land_cut.c), not at the cells'
 * corners.
 */
#include <math.h>

#include "pc/building_view.h"

#include "relief_internal.h"

#define CELLS 8 /* of the heights, each way in a chunk */

typedef enum PASS {
    PASS_SEA,
    PASS_SHADOWS, /* the decks', on the sea */
    PASS_SAND,
    PASS_WALLS,
    PASS_LAND,
    PASS_COPING, /* over the land of every cell it reaches into */
    PASS_DECKS
} PASS;

#define MAX_CORNERS 8

/* A corner of a cell's part. */
typedef struct POINT {
    float x, y;
    PC_COAST coast;
} POINT;

typedef enum KIND { ALL_SEA, MIXED, ALL_LAND } KIND;

typedef struct VIEW {
    PC_GRAPHICS *g;
    const PC_HEIGHTS *h;
    const PC_TEXTURE *overview; /* its bridges are on the ground's picture */
    _PC_COAST_VIEW coast;
    PC_TRANSFORM top, low; /* the land's and the sea's */
    float k;               /* how much the sea shrinks */
    float scale;           /* screen pixels per world pixel of the land */
} VIEW;

/* A chunk's cell of the heights: its corners, and its edge or NULL. */
static const PC_FINE_CELL *get_corners(const VIEW *v, const CELL *cell,
                                       int column, int row,
                                       PC_COAST corners[4])
{
    if (cell->texture == v->overview) {
        pc_get_height_cell(v->h, column, row, corners);
        if (corners[0].inland > 0.0f && corners[1].inland > 0.0f &&
            corners[2].inland > 0.0f && corners[3].inland > 0.0f) {
            return NULL; /* it may be a deck's, which is on the picture */
        }
    } else {
        pc_get_bare_cell(v->h, column, row, corners);
    }
    return pc_find_fine_cell(v->h, column, row);
}

static KIND get_kind(const VIEW *v, const CELL *cell, int column, int row)
{
    bool land = true, sea = true;
    int x, y, i;
    PC_COAST c[4];

    for (y = 0; y < CELLS; y++) {
        for (x = 0; x < CELLS; x++) {
            if (get_corners(v, cell, column * CELLS + x, row * CELLS + y,
                            c) != NULL) {
                return MIXED;
            }
            for (i = 0; i < 4; i++) {
                land = land && c[i].inland > 0.0f;
                sea = sea && c[i].shore <= 0.0f;
            }
        }
    }
    return land ? ALL_LAND : sea ? ALL_SEA : MIXED;
}

static void project(const VIEW *v, float x, float y, float height,
                    PC_VERTEX *out)
{
    const float k = pc_get_height_scale(height);

    out->x = v->coast.eye[0] + (x - v->coast.eye[0]) * k;
    out->y = v->coast.eye[1] + (y - v->coast.eye[1]) * k;
}

/* A part of the chunk's picture, each corner at its own height. */
static void draw_shape(const VIEW *v, const CELL *cell, const POINT *points,
                       int count, bool raised)
{
    static const PC_COLOR white = {255, 255, 255, 255};
    const float per_pixel = cell->size / PC_CHUNK_PIXELS;
    int indices[3 * MAX_CORNERS];
    PC_VERTEX vertices[MAX_CORNERS];
    int i;

    if (count < 3) {
        return;
    }
    for (i = 0; i < count; i++) {
        project(v, points[i].x, points[i].y,
                raised ? 0.0f : pc_get_coast_height(v->h, &points[i].coast),
                &vertices[i]);
        vertices[i].u = cell->u + (points[i].x - cell->x) * per_pixel;
        vertices[i].v = cell->v + (points[i].y - cell->y) * per_pixel;
        vertices[i].color = white;
    }
    for (i = 0; i < count - 2; i++) {
        indices[3 * i] = 0;
        indices[3 * i + 1] = i + 1;
        indices[3 * i + 2] = i + 2;
    }
    pc_draw_geometry(v->g, cell->texture, vertices, count, indices,
                     (count - 2) * 3);
}

/* Keeps the part of a cell that is inland of the waterline. */
static int clip(const POINT *in, int count, POINT *out)
{
    int i, kept = 0;

    for (i = 0; i < count && kept < MAX_CORNERS - 1; i++) {
        const POINT *a = &in[i], *b = &in[(i + 1) % count];
        const float va = a->coast.shore, vb = b->coast.shore;

        if (va > 0.0f) {
            out[kept++] = *a;
        }
        if ((va > 0.0f) != (vb > 0.0f)) {
            const float t = va / (va - vb);
            POINT p;

            p.x = a->x + (b->x - a->x) * t;
            p.y = a->y + (b->y - a->y) * t;
            p.coast.shore = p.coast.inland = 0.0f;
            p.coast.beach =
                a->coast.beach + (b->coast.beach - a->coast.beach) * t;
            out[kept++] = p;
        }
    }
    return kept;
}

/*
 * A cell's sand, also under the land in it: the walls and the land are drawn
 * over that, so it needs no edge of its own there.
 */
static void draw_sand(const VIEW *v, const CELL *cell, float x, float y,
                      const PC_COAST c[4])
{
    POINT square[4], shape[MAX_CORNERS];
    bool any = false;
    int i;

    for (i = 0; i < 4; i++) {
        square[i].x = x + (i == 1 || i == 2 ? PC_HEIGHT_CELL : 0.0f);
        square[i].y = y + (i >= 2 ? PC_HEIGHT_CELL : 0.0f);
        square[i].coast = c[i];
        square[i].coast.inland = fminf(c[i].inland, 0.0f);
        any = any || c[i].beach > 0.0f;
    }
    if (any) { /* else the sea is up to its wall */
        draw_shape(v, cell, shape, clip(square, 4, shape), false);
    }
}

/* What the pass has of a cell that the land's edge runs through. */
static void draw_edge_cell(const VIEW *v, const CELL *cell,
                           const PC_FINE_CELL *fine, int column, int row,
                           PASS pass)
{
    PC_LAND_CUT cut;
    int i, k;

    pc_cut_land(&cut, fine, column, row);
    if (pass != PASS_LAND) {
        _pc_draw_coast_edges(&v->coast, &cut, pass == PASS_COPING);
        return;
    }
    for (i = 0; i < cut.piece_count; i++) {
        const PC_LAND_PIECE *piece = &cut.pieces[i];
        POINT points[6];

        for (k = 0; k < piece->count; k++) {
            points[k] = (POINT){piece->points[k][0], piece->points[k][1],
                                {1.0f, 1.0f, 0.0f}};
        }
        draw_shape(v, cell, points, piece->count, true);
    }
}

/* Runs of whole land cells are one rectangle each: far fewer triangles. */
static void draw_mixed(const VIEW *v, const CELL *cell, int column, int row,
                       PASS pass)
{
    /* The CPU renderer leaves out a picture that is too large on screen. */
    const int parts =
        _pc_count_parts(cell->texture, PC_CHUNK_PIXELS * v->scale);
    const int most = parts < CELLS ? CELLS / parts : 1;
    int x, y, i;

    for (y = 0; y < CELLS; y++) {
        const float top = cell->y + y * PC_HEIGHT_CELL;
        int from = -1;

        for (x = 0; x <= CELLS; x++) {
            const float left = cell->x + x * PC_HEIGHT_CELL;
            PC_COAST c[4];
            const PC_FINE_CELL *fine = NULL;
            bool whole = false, sand = false;

            if (x < CELLS) {
                int land = 0, sea = 0;

                fine = get_corners(v, cell, column * CELLS + x,
                                   row * CELLS + y, c);
                for (i = 0; i < 4; i++) {
                    land += c[i].inland > 0.0f;
                    sea += c[i].shore <= 0.0f;
                }
                whole = land == 4 && fine == NULL;
                sand = !whole && sea < 4;
            }
            if (from >= 0 && (!whole || x - from >= most)) {
                const float start = cell->x + from * PC_HEIGHT_CELL;
                const PC_COAST up = {1.0f, 1.0f, 0.0f};
                const POINT run[4] = {{start, top, up},
                                      {left, top, up},
                                      {left, top + PC_HEIGHT_CELL, up},
                                      {start, top + PC_HEIGHT_CELL, up}};

                if (pass == PASS_LAND) {
                    draw_shape(v, cell, run, 4, true);
                }
                from = -1;
            }
            if (whole && from < 0) {
                from = x;
            }
            if (pass == PASS_SAND && sand) {
                draw_sand(v, cell, left, top, c);
            } else if (pass != PASS_SAND && fine != NULL) {
                draw_edge_cell(v, cell, fine, column * CELLS + x,
                               row * CELLS + y, pass);
            }
        }
    }
}

/* player: where he is drawn, for the deck over him. */
static void draw_pass(const VIEW *v, const PC_DRIVE_SCENE *scene, PASS pass,
                      const PC_TRANSFORM *view, float cx, float cy,
                      float radius, const PC_POSE *player)
{
    const float side = PC_CHUNK_PIXELS;
    const float origin = pc_get_ground_origin(&scene->ground.cache);
    const int left = (int)floorf((cx - radius - origin) / side);
    const int top = (int)floorf((cy - radius - origin) / side);
    const int right = (int)floorf((cx + radius - origin) / side);
    const int bottom = (int)floorf((cy + radius - origin) / side);
    /* A chunk's half diagonal on screen: the view only turns and scales. */
    const float scale = hypotf(view->a, view->b);
    const float margin = side * 0.75f * scale;
    int width, height, column, row;

    pc_get_graphics_size(v->g, &width, &height);
    for (row = top; row <= bottom; row++) {
        for (column = left; column <= right; column++) {
            const CELL cell = _pc_find_cell(&scene->ground, column, row);
            float sx = cell.x + side / 2.0f, sy = cell.y + side / 2.0f;
            KIND kind;

            pc_transform_coordinates(view, &sx, &sy);
            if (sx <= -margin || sy <= -margin || sx >= width + margin ||
                sy >= height + margin) {
                continue;
            }
            if (pass == PASS_SHADOWS || pass == PASS_DECKS) {
                _pc_draw_deck(v->g, scene, column, row, &cell, scale,
                              pass == PASS_SHADOWS, player);
                continue;
            }
            kind = v->h->drop > 0.0f ? get_kind(v, &cell, column, row)
                                     : ALL_LAND;
            if (pass == PASS_SEA ? kind != ALL_LAND : kind == ALL_LAND) {
                if (pass == PASS_SEA || pass == PASS_LAND) {
                    _pc_draw_ground_cell(v->g, &cell, scale);
                    /* Land level or lower, whatever sea it has moves. */
                    _pc_draw_deep(v->g, &scene->ground, column, row, &cell,
                                  scale);
                }
            } else if (kind == MIXED) {
                draw_mixed(v, &cell, column, row, pass);
            }
        }
    }
}

void _pc_draw_terrain(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                      const PC_TRANSFORM *view, float cx, float cy,
                      float radius, const float eye[2],
                      const _PC_SCOPE *scope)
{
    const PC_HEIGHTS *h = &scene->world.heights;
    VIEW v = {g,
              h,
              scene->ground.overview,
              {g, h, scene->wall_light, {eye[0], eye[1]}},
              *view,
              *view,
              1.0f,
              hypotf(view->a, view->b)};
    int i;

    if (v.h->drop > 0.0f) {
        const float ex = eye[0], ey = eye[1];
        float x = ex, y = ey;

        v.k = pc_get_height_scale(-v.h->drop);
        /* The same view after shrinking about the eye, a fixed point. */
        v.low.a *= v.k;
        v.low.b *= v.k;
        v.low.c *= v.k;
        v.low.d *= v.k;
        pc_transform_coordinates(view, &x, &y);
        v.low.tx = x - (v.low.a * ex + v.low.c * ey);
        v.low.ty = y - (v.low.b * ex + v.low.d * ey);
        pc_set_graphics_view(g, &v.low);
        draw_pass(&v, scene, PASS_SEA, &v.low, cx, cy, radius / v.k,
                  _pc_get_eye(scope));
        draw_pass(&v, scene, PASS_SHADOWS, &v.low, cx, cy, radius / v.k,
                  _pc_get_eye(scope));
        pc_set_graphics_view(g, view);
        draw_pass(&v, scene, PASS_SAND, view, cx, cy, radius, _pc_get_eye(scope));
        /* What is on the water or the beach: the walls hide it. */
        _pc_draw_effects(g, scene, _PC_LAYER_LOW, eye, scope);
        _pc_draw_towels(g, scene, scope);
        _pc_draw_people_shadows(g, scene, scope, true);
        _pc_draw_people(g, scene, scope, true);
        _pc_draw_customers(g, scene, scope, true);
        _pc_draw_boats(g, scene, eye, scope);
        _pc_draw_low_player(g, scene, scope);
        draw_pass(&v, scene, PASS_WALLS, view, cx, cy, radius, _pc_get_eye(scope));
        for (i = 0; i < v.h->ramp_count; i++) {
            const PC_RAMP *r = &v.h->ramps[i];

            if (hypotf(r->top[0] - cx, r->top[1] - cy) < radius + r->length) {
                if (!r->sand) {
                    _pc_draw_ramp(g, r, v.h->drop, v.coast.eye, v.coast.light);
                }
            }
        }
        _pc_draw_posts(g, scene, cx, cy, radius, eye, false);
    }
    draw_pass(&v, scene, PASS_LAND, view, cx, cy, radius, _pc_get_eye(scope));
    if (v.h->drop > 0.0f) {
        draw_pass(&v, scene, PASS_COPING, view, cx, cy, radius, _pc_get_eye(scope));
    }
    /* Over the land: a mound's sand spills onto it. */
    for (i = 0; v.h->drop > 0.0f && i < v.h->ramp_count; i++) {
        const PC_RAMP *r = &v.h->ramps[i];

        if (r->sand &&
            hypotf(r->top[0] - cx, r->top[1] - cy) < radius + r->length) {
            _pc_draw_mound(g, r, scene->sand_texture, v.coast.eye,
                           v.coast.light);
        }
    }

    if (v.h->drop <= 0.0f) {
        draw_pass(&v, scene, PASS_SHADOWS, view, cx, cy, radius, _pc_get_eye(scope));
        _pc_draw_posts(g, scene, cx, cy, radius, eye, false);
    }
    draw_pass(&v, scene, PASS_DECKS, view, cx, cy, radius, _pc_get_eye(scope));
    _pc_draw_posts(g, scene, cx, cy, radius, eye, true);
}
