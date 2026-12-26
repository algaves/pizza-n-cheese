/*
 * The ground in sight, with its heights (prototype). With the eye straight
 * down, a level plane below the land is its picture shrunk about the point
 * under the eye. Drawn from the bottom up: the sea, the sand, the walls, the
 * ramps, the land, the bridges and piers.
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
    const uint8_t *light; /* on the walls */
    PC_TRANSFORM top, low; /* the land's and the sea's */
    float eye[2], k;       /* k: how much the sea shrinks */
    float scale;           /* screen pixels per world pixel of the land */
} VIEW;

/* The corners of a chunk's cell of the heights. */
static void get_corners(const VIEW *v, const CELL *cell, int column, int row,
                        PC_COAST corners[4])
{
    if (cell->texture == v->overview) {
        pc_get_height_cell(v->h, column, row, corners);
    } else {
        pc_get_bare_cell(v->h, column, row, corners);
    }
}

static KIND get_kind(const VIEW *v, const CELL *cell, int column, int row)
{
    bool land = true, sea = true;
    int x, y, i;
    PC_COAST c[4];

    for (y = 0; y < CELLS; y++) {
        for (x = 0; x < CELLS; x++) {
            get_corners(v, cell, column * CELLS + x, row * CELLS + y, c);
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

    out->x = v->eye[0] + (x - v->eye[0]) * k;
    out->y = v->eye[1] + (y - v->eye[1]) * k;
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

static float get_value(const POINT *p, bool inland)
{
    return inland ? p->coast.inland : p->coast.shore;
}

/*
 * Keeps the part of a polygon where the shore, or the inland, is over 0 (or is
 * not). Where the cut runs goes into edge, if given.
 */
static int clip(const POINT *in, int count, bool inland, bool over,
                POINT *out, POINT *edge, int *edges)
{
    int i, kept = 0;

    for (i = 0; i < count && kept < MAX_CORNERS - 1; i++) {
        const POINT *a = &in[i], *b = &in[(i + 1) % count];
        const float va = get_value(a, inland), vb = get_value(b, inland);

        if ((va > 0.0f) == over) {
            out[kept++] = *a;
        }
        if ((va > 0.0f) != (vb > 0.0f)) {
            const float t = va / (va - vb);
            POINT p;

            p.x = a->x + (b->x - a->x) * t;
            p.y = a->y + (b->y - a->y) * t;
            p.coast.shore = a->coast.shore + (b->coast.shore - a->coast.shore) * t;
            p.coast.inland =
                a->coast.inland + (b->coast.inland - a->coast.inland) * t;
            p.coast.beach = a->coast.beach + (b->coast.beach - a->coast.beach) * t;
            out[kept++] = p;
            if (edge != NULL && *edges < 4) {
                edge[(*edges)++] = p;
            }
        }
    }
    return kept;
}

#define PIECE 8.0f /* pixels, where a shadow crosses a wall */
#define MAX_PIECES 8

/*
 * A level quad in one colour, each corner at its own depth and under its own
 * light.
 */
static void draw_quad(const VIEW *v, const float (*points)[2],
                      const float *depths, PC_COLOR color, const float *light)
{
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    PC_VERTEX vertices[4];
    int i;

    for (i = 0; i < 4; i++) {
        const float k = pc_get_height_scale(-depths[i]);

        vertices[i].x = v->eye[0] + (points[i][0] - v->eye[0]) * k;
        vertices[i].y = v->eye[1] + (points[i][1] - v->eye[1]) * k;
        vertices[i].u = vertices[i].v = 0.0f;
        vertices[i].color =
            (PC_COLOR){(uint8_t)(color.r * light[i]),
                       (uint8_t)(color.g * light[i]),
                       (uint8_t)(color.b * light[i]), color.a};
    }
    pc_draw_geometry(v->g, NULL, vertices, 4, indices, 6);
}

/*
 * How many pieces a strip from a to b, side away, is drawn in: one where the
 * light is the same all along.
 */
static int count_pieces(const VIEW *v, float ax, float ay, float bx, float by,
                        float sx, float sy)
{
    int n = (int)ceilf(hypotf(bx - ax, by - ay) / PIECE);
    const float first = _pc_get_wall_light(v->light, ax, ay);
    int i;

    n = n < 1 ? 1 : n > MAX_PIECES ? MAX_PIECES : n;
    for (i = 0; i <= n; i++) {
        const float x = ax + (bx - ax) * i / n, y = ay + (by - ay) * i / n;

        if (_pc_get_wall_light(v->light, x, y) != first ||
            _pc_get_wall_light(v->light, x + sx, y + sy) != first) {
            return n;
        }
    }
    return 1;
}

/* How far inland of the waterline a point is, from the cells' corners. */
static float get_shore(const PC_HEIGHTS *h, float x, float y)
{
    const float u = (x - PC_HEIGHT_ORIGIN) / PC_HEIGHT_CELL;
    const float v = (y - PC_HEIGHT_ORIGIN) / PC_HEIGHT_CELL;
    const int column = (int)floorf(u), row = (int)floorf(v);
    const float fx = u - (float)column, fy = v - (float)row;
    PC_COAST c[4];

    pc_get_bare_cell(h, column, row, c);
    return (c[0].shore * (1.0f - fx) + c[1].shore * fx) * (1.0f - fy) +
           (c[3].shore * (1.0f - fx) + c[2].shore * fx) * fy;
}

/*
 * Seaward of a point of a wall. It comes from the point alone, so that the two
 * pieces that meet there agree, and their shades neither overlap nor part.
 */
static void find_seaward(const VIEW *v, const POINT *p, float out[2])
{
    const float step = PC_HEIGHT_CELL / 2.0f;
    const float gx = get_shore(v->h, p->x + step, p->y) -
                     get_shore(v->h, p->x - step, p->y);
    const float gy = get_shore(v->h, p->x, p->y + step) -
                     get_shore(v->h, p->x, p->y - step);
    const float length = hypotf(gx, gy);

    out[0] = length > 0.0f ? -gx / length : 0.0f;
    out[1] = length > 0.0f ? -gy / length : 0.0f;
}

/* Soft shade on the sand along the foot of a beach's wall. */
static void draw_foot_shade(const VIEW *v, const POINT *a, const POINT *b,
                            float deep_a, float deep_b)
{
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    static const PC_COLOR dark = {30, 20, 10, 95}, none = {30, 20, 10, 0};
    float na[2], nb[2];
    PC_VERTEX p[4];
    int i;

    find_seaward(v, a, na);
    find_seaward(v, b, nb);
    project(v, a->x, a->y, -deep_a, &p[0]);
    project(v, b->x, b->y, -deep_b, &p[1]);
    project(v, b->x + nb[0] * 13.0f, b->y + nb[1] * 13.0f, -deep_b, &p[2]);
    project(v, a->x + na[0] * 13.0f, a->y + na[1] * 13.0f, -deep_a, &p[3]);
    for (i = 0; i < 4; i++) {
        p[i].u = p[i].v = 0.0f;
        p[i].color = i < 2 ? dark : none;
    }
    pc_draw_geometry(v->g, NULL, p, 4, indices, 6);
}

/* The face of a wall under the land's edge from a to b. */
static void draw_wall(const VIEW *v, const POINT *a, const POINT *b)
{
    static const PC_COLOR face = {140, 127, 110, 255},
                          foot = {70, 72, 80, 255};
    PC_COAST at_a = a->coast, at_b = b->coast;
    float deep_a, deep_b;
    int i, n;

    at_a.inland = at_b.inland = 0.0f; /* what is at its foot */
    deep_a = -pc_get_coast_height(v->h, &at_a);
    deep_b = -pc_get_coast_height(v->h, &at_b);
    n = count_pieces(v, a->x, a->y, b->x, b->y, 0.0f, 0.0f);
    for (i = 0; i < n; i++) {
        const float t = (float)i / n, u = (float)(i + 1) / n;
        const float x = a->x + (b->x - a->x) * t,
                    y = a->y + (b->y - a->y) * t;
        const float z = a->x + (b->x - a->x) * u,
                    w = a->y + (b->y - a->y) * u;
        const float from = deep_a + (deep_b - deep_a) * t;
        const float to = deep_a + (deep_b - deep_a) * u;
        const float points[4][2] = {{x, y}, {z, w}, {z, w}, {x, y}};
        const float upper[4] = {0.0f, 0.0f, 0.7f * to, 0.7f * from};
        const float lower[4] = {0.7f * from, 0.7f * to, to, from};
        const float at_x = _pc_get_wall_light(v->light, x, y);
        const float at_z = _pc_get_wall_light(v->light, z, w);
        const float light[4] = {at_x, at_z, at_z, at_x};

        draw_quad(v, points, upper, face, light);
        draw_quad(v, points, lower, foot, light);
    }
    if (a->coast.beach >= 12.0f) {
        draw_foot_shade(v, a, b, deep_a, deep_b);
    }
}

#define COPING 7.0f
#define CURB 9.0f /* as draw_ramps.c's: the coping stops at them */

/* Where a ramp leaves the land: nothing may stand across its way down. */
static bool is_way_down(const PC_HEIGHTS *h, float x, float y)
{
    int i;

    for (i = 0; i < h->ramp_count; i++) {
        const PC_RAMP *r = &h->ramps[i];
        const float dx = x - r->top[0], dy = y - r->top[1];
        const float down = dx * r->axis[0] + dy * r->axis[1];
        const float across = dy * r->axis[0] - dx * r->axis[1];

        if (fabsf(down) < PC_HEIGHT_CELL &&
            fabsf(across) < r->half_width - (r->sand ? 0.0f : CURB)) {
            return true;
        }
    }
    return false;
}

/*
 * The stone top of a beach's wall; a sea wall's is in the ground's picture.
 * Each end is turned by its own point, so that the pieces join on bends.
 */
static void draw_coping(const VIEW *v, const POINT *a, const POINT *b)
{
    static const PC_COLOR stone = {226, 216, 194, 255};
    static const float level[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    const float length = hypotf(b->x - a->x, b->y - a->y);
    float na[2], nb[2];
    int i, n;

    if (a->coast.beach < 12.0f || length <= 0.0f) {
        return;
    }
    find_seaward(v, a, na);
    find_seaward(v, b, nb);
    na[0] *= -COPING;
    na[1] *= -COPING;
    nb[0] *= -COPING;
    nb[1] *= -COPING;
    /* Short pieces, so that a ramp takes out no more than its width. */
    n = v->h->ramp_count > 0 &&
                (is_way_down(v->h, a->x, a->y) ||
                 is_way_down(v->h, b->x, b->y))
            ? (int)(length / 3.0f) + 1
            : count_pieces(v, a->x, a->y, b->x, b->y, na[0], na[1]);
    for (i = 0; i < n; i++) {
        const float t = (float)i / n, u = (float)(i + 1) / n;
        const float x = a->x + (b->x - a->x) * t, y = a->y + (b->y - a->y) * t;
        const float z = a->x + (b->x - a->x) * u, w = a->y + (b->y - a->y) * u;
        const float points[4][2] = {
            {x, y},
            {z, w},
            {z + na[0] + (nb[0] - na[0]) * u, w + na[1] + (nb[1] - na[1]) * u},
            {x + na[0] + (nb[0] - na[0]) * t, y + na[1] + (nb[1] - na[1]) * t}};
        float light[4];
        int k;

        if (is_way_down(v->h, (x + z) / 2.0f, (y + w) / 2.0f)) {
            continue;
        }
        for (k = 0; k < 4; k++) {
            light[k] = _pc_get_wall_light(v->light, points[k][0],
                                          points[k][1]);
        }
        draw_quad(v, points, level, stone, light);
    }
}

/* One cell's part of a pass: its sand, its walls or its land. */
static void cut_cell(const VIEW *v, const CELL *cell, float x, float y,
                     const PC_COAST c[4], PASS pass)
{
    const POINT square[4] = {{x, y, c[0]},
                             {x + PC_HEIGHT_CELL, y, c[1]},
                             {x + PC_HEIGHT_CELL, y + PC_HEIGHT_CELL, c[2]},
                             {x, y + PC_HEIGHT_CELL, c[3]}};
    POINT first[MAX_CORNERS], second[MAX_CORNERS], edge[4];
    int count, edges = 0, i;

    if (pass == PASS_SAND) {
        count = clip(square, 4, true, false, first, NULL, NULL);
        count = clip(first, count, false, true, second, NULL, NULL);
        draw_shape(v, cell, second, count, false);
        return;
    }
    count = clip(square, 4, true, true, first, edge, &edges);
    if (pass == PASS_LAND) {
        draw_shape(v, cell, first, count, true);
        for (i = 0; i + 1 < edges; i += 2) {
            draw_coping(v, &edge[i], &edge[i + 1]);
        }
        return;
    }
    for (i = 0; i + 1 < edges; i += 2) {
        draw_wall(v, &edge[i], &edge[i + 1]);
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
            bool whole = false, cut = false;

            if (x < CELLS) {
                int land = 0, sea = 0;

                get_corners(v, cell, column * CELLS + x, row * CELLS + y, c);
                for (i = 0; i < 4; i++) {
                    land += c[i].inland > 0.0f;
                    sea += c[i].shore <= 0.0f;
                }
                whole = land == 4;
                cut = !whole && sea < 4;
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
            if (cut) {
                cut_cell(v, cell, left, top, c, pass);
            }
        }
    }
}

static void draw_pass(const VIEW *v, const PC_DRIVE_SCENE *scene, PASS pass,
                      const PC_TRANSFORM *view, float cx, float cy,
                      float radius)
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
                _pc_draw_deck(v->g, &scene->ground, column, row, &cell, scale,
                              pass == PASS_SHADOWS);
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
    VIEW v = {g,         &scene->world.heights, scene->ground.overview,
              scene->wall_light,
              *view,     *view,
              {eye[0], eye[1]}, 1.0f, hypotf(view->a, view->b)};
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
        draw_pass(&v, scene, PASS_SEA, &v.low, cx, cy, radius / v.k);
        draw_pass(&v, scene, PASS_SHADOWS, &v.low, cx, cy, radius / v.k);
        pc_set_graphics_view(g, view);
        draw_pass(&v, scene, PASS_SAND, view, cx, cy, radius);
        /* What is on the water or the beach: the walls hide it. */
        _pc_draw_effects(g, scene, _PC_LAYER_LOW, eye, scope);
        draw_pass(&v, scene, PASS_WALLS, view, cx, cy, radius);
        for (i = 0; i < v.h->ramp_count; i++) {
            const PC_RAMP *r = &v.h->ramps[i];

            if (hypotf(r->top[0] - cx, r->top[1] - cy) < radius + r->length) {
                if (!r->sand) {
                    _pc_draw_ramp(g, r, v.h->drop, v.eye, v.light);
                }
            }
        }
    }
    draw_pass(&v, scene, PASS_LAND, view, cx, cy, radius);
    /* Over the land: a mound's sand spills onto it. */
    for (i = 0; v.h->drop > 0.0f && i < v.h->ramp_count; i++) {
        const PC_RAMP *r = &v.h->ramps[i];

        if (r->sand &&
            hypotf(r->top[0] - cx, r->top[1] - cy) < radius + r->length) {
            _pc_draw_mound(g, r, scene->sand_texture, v.eye, v.light);
        }
    }

    if (v.h->drop <= 0.0f) {
        draw_pass(&v, scene, PASS_SHADOWS, view, cx, cy, radius);
    }
    _pc_draw_posts(g, scene, cx, cy, radius, eye, false);
    draw_pass(&v, scene, PASS_DECKS, view, cx, cy, radius);
    _pc_draw_posts(g, scene, cx, cy, radius, eye, true);
}
