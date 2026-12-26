/*
 * The ground in sight, with its heights (prototype). With the eye straight
 * down, a level plane below the land is its picture shrunk about the point
 * under the eye. Drawn from the bottom up: the sea, the walls, the ramp, the
 * land.
 */
#include <math.h>

#include "pc/building_view.h"

#include "relief_internal.h"

#define CELLS 8 /* of the heights, each way in a chunk */

typedef enum PASS { PASS_SEA, PASS_WALLS, PASS_LAND } PASS;

typedef enum KIND { ALL_SEA, MIXED, ALL_LAND } KIND;

typedef struct VIEW {
    PC_GRAPHICS *g;
    const PC_HEIGHTS *h;
    PC_TRANSFORM top, low; /* the land's and the sea's */
    float eye[2], k;       /* k: how much the sea shrinks */
    float scale;           /* screen pixels per world pixel of the land */
} VIEW;

static KIND get_kind(const VIEW *v, int column, int row)
{
    int land = 0, sea = 0, x, y, i;
    float s[4];

    for (y = 0; y < CELLS; y++) {
        for (x = 0; x < CELLS; x++) {
            pc_get_height_cell(v->h, column * CELLS + x, row * CELLS + y, s);
            for (i = 0; i < 4; i++) {
                land += s[i] > 0.0f;
                sea += s[i] <= 0.0f;
            }
        }
    }
    return sea == 0 ? ALL_LAND : land == 0 ? ALL_SEA : MIXED;
}

/* A polygon of the chunk's picture, at most 6 corners. */
static void draw_shape(const VIEW *v, const CELL *cell,
                       const float (*points)[2], int count)
{
    static const int indices[12] = {0, 1, 2, 0, 2, 3, 0, 3, 4, 0, 4, 5};
    static const PC_COLOR white = {255, 255, 255, 255};
    const float per_pixel = cell->size / PC_CHUNK_PIXELS;
    PC_VERTEX vertices[6];
    int i;

    if (count < 3) {
        return;
    }
    for (i = 0; i < count; i++) {
        vertices[i].x = points[i][0];
        vertices[i].y = points[i][1];
        vertices[i].u = cell->u + (points[i][0] - cell->x) * per_pixel;
        vertices[i].v = cell->v + (points[i][1] - cell->y) * per_pixel;
        vertices[i].color = white;
    }
    pc_draw_geometry(v->g, cell->texture, vertices, count, indices,
                     (count - 2) * 3);
}

/* A level quad in one colour, each corner at its own depth. */
static void draw_quad(const VIEW *v, const float (*points)[2],
                      const float *depths, PC_COLOR color)
{
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    PC_VERTEX vertices[4];
    int i;

    for (i = 0; i < 4; i++) {
        const float k = pc_get_height_scale(-depths[i]);

        vertices[i].x = v->eye[0] + (points[i][0] - v->eye[0]) * k;
        vertices[i].y = v->eye[1] + (points[i][1] - v->eye[1]) * k;
        vertices[i].u = vertices[i].v = 0.0f;
        vertices[i].color = color;
    }
    pc_draw_geometry(v->g, NULL, vertices, 4, indices, 6);
}

/* The face of a wall under the land's edge from a to b, down to the sea. */
static void draw_wall(const VIEW *v, const float a[2], const float b[2])
{
    static const PC_COLOR face = {140, 127, 110, 255},
                          foot = {70, 72, 80, 255};
    const float drop = v->h->drop;
    const float points[4][2] = {{a[0], a[1]}, {b[0], b[1]},
                                {b[0], b[1]}, {a[0], a[1]}};
    const float upper[4] = {0.0f, 0.0f, 0.7f * drop, 0.7f * drop};
    const float lower[4] = {0.7f * drop, 0.7f * drop, drop, drop};

    draw_quad(v, points, upper, face);
    draw_quad(v, points, lower, foot);
}

/* The land's part of one cell, and where it meets the sea. */
static void cut_cell(const VIEW *v, const CELL *cell, float x, float y,
                     const float s[4], PASS pass)
{
    const float corners[4][2] = {{x, y},
                                 {x + PC_HEIGHT_CELL, y},
                                 {x + PC_HEIGHT_CELL, y + PC_HEIGHT_CELL},
                                 {x, y + PC_HEIGHT_CELL}};
    float shape[8][2], edge[4][2];
    int i, count = 0, edges = 0;

    for (i = 0; i < 4; i++) {
        const int j = (i + 1) % 4;

        if (s[i] > 0.0f) {
            shape[count][0] = corners[i][0];
            shape[count][1] = corners[i][1];
            count++;
        }
        if ((s[i] > 0.0f) != (s[j] > 0.0f)) {
            const float t = s[i] / (s[i] - s[j]);

            shape[count][0] = corners[i][0] + (corners[j][0] - corners[i][0]) * t;
            shape[count][1] = corners[i][1] + (corners[j][1] - corners[i][1]) * t;
            edge[edges][0] = shape[count][0];
            edge[edges][1] = shape[count][1];
            edges++;
            count++;
        }
    }
    if (pass == PASS_WALLS) {
        for (i = 0; i + 1 < edges; i += 2) {
            draw_wall(v, edge[i], edge[i + 1]);
        }
    } else {
        draw_shape(v, cell, (const float (*)[2])shape, count < 6 ? count : 6);
    }
}

/* Runs of whole land cells are one rectangle each: far fewer triangles. */
static void draw_mixed(const VIEW *v, const CELL *cell, int column, int row,
                       PASS pass)
{
    int x, y;

    for (y = 0; y < CELLS; y++) {
        const float top = cell->y + y * PC_HEIGHT_CELL;
        int from = -1;

        for (x = 0; x <= CELLS; x++) {
            const float left = cell->x + x * PC_HEIGHT_CELL;
            float s[4];
            bool whole = false, cut = false;

            if (x < CELLS) {
                pc_get_height_cell(v->h, column * CELLS + x, row * CELLS + y,
                                   s);
                whole = s[0] > 0 && s[1] > 0 && s[2] > 0 && s[3] > 0;
                cut = !whole && (s[0] > 0 || s[1] > 0 || s[2] > 0 || s[3] > 0);
            }
            if (whole && from < 0) {
                from = x;
            } else if (!whole && from >= 0) {
                const float start = cell->x + from * PC_HEIGHT_CELL;
                const float run[4][2] = {{start, top},
                                         {left, top},
                                         {left, top + PC_HEIGHT_CELL},
                                         {start, top + PC_HEIGHT_CELL}};

                if (pass == PASS_LAND) {
                    draw_shape(v, cell, run, 4);
                }
                from = -1;
            }
            if (cut) {
                cut_cell(v, cell, left, top, s, pass);
            }
        }
    }
}

/* The slipway: its two sides, then its slope in strips. */
static void draw_ramp(const VIEW *v)
{
    static const PC_COLOR side = {110, 100, 90, 255},
                          light = {190, 184, 170, 255},
                          dark = {168, 162, 150, 255};
    const PC_RAMP *r = &v->h->ramp;
    const float ax = r->axis[0], ay = r->axis[1], w = r->half_width;
    int i, k;

    for (i = 0; i < 8; i++) {
        const float from = i / 8.0f, to = (i + 1) / 8.0f;
        float p[4][2], d[4];

        for (k = -1; k <= 1; k += 2) {
            for (int c = 0; c < 4; c++) {
                const float t = c == 1 || c == 2 ? to : from;

                p[c][0] = r->top[0] + ax * r->length * t - ay * w * k;
                p[c][1] = r->top[1] + ay * r->length * t + ax * w * k;
                d[c] = c < 2 ? v->h->drop * t : v->h->drop;
            }
            draw_quad(v, (const float (*)[2])p, d, side);
        }
        for (int c = 0; c < 4; c++) {
            const float t = c == 1 || c == 2 ? to : from;
            const float across = c < 2 ? w : -w;

            p[c][0] = r->top[0] + ax * r->length * t - ay * across;
            p[c][1] = r->top[1] + ay * r->length * t + ax * across;
            d[c] = v->h->drop * t;
        }
        draw_quad(v, (const float (*)[2])p, d, i % 2 ? dark : light);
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
            kind = v->h->drop > 0.0f ? get_kind(v, column, row) : ALL_LAND;
            if (pass == PASS_SEA ? kind != ALL_LAND : kind == ALL_LAND) {
                if (pass != PASS_WALLS) {
                    _pc_draw_ground_cell(v->g, &cell, scale);
                }
            } else if (kind == MIXED) {
                draw_mixed(v, &cell, column, row, pass);
            }
        }
    }
}

void _pc_draw_terrain(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                      const PC_TRANSFORM *view, float cx, float cy,
                      float radius, const float eye[2])
{
    VIEW v = {g,         &scene->world.heights, *view, *view,
              {eye[0], eye[1]}, 1.0f, hypotf(view->a, view->b)};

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
        pc_set_graphics_view(g, view);
        draw_pass(&v, scene, PASS_WALLS, view, cx, cy, radius);
        draw_ramp(&v);
    }
    draw_pass(&v, scene, PASS_LAND, view, cx, cy, radius);
}
