/*
 * What stands along the land's edge, piece by piece: the face of the wall with
 * the shade at its foot, and a beach wall's stone top.
 */
#include <math.h>

#include "pc/building_view.h"

#include "bake_internal.h"
#include "relief_internal.h"

#define PIECE 8.0f /* pixels, where a shadow crosses a wall */
#define MAX_PIECES 8

/*
 * A level quad in one colour, each corner at its own depth and under its own
 * light.
 */
static void draw_quad(const _PC_COAST_VIEW *v, const float (*points)[2],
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
static int count_pieces(const _PC_COAST_VIEW *v, float ax, float ay,
                        float bx, float by, float sx, float sy)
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

/* The coast at a point, from the corners of its cell. */
static PC_COAST get_coast(const PC_HEIGHTS *h, float x, float y)
{
    const float u = (x - PC_HEIGHT_ORIGIN) / PC_HEIGHT_CELL;
    const float v = (y - PC_HEIGHT_ORIGIN) / PC_HEIGHT_CELL;
    const int column = (int)floorf(u), row = (int)floorf(v);
    const float fx = u - (float)column, fy = v - (float)row;
    const float w[4] = {(1.0f - fx) * (1.0f - fy), fx * (1.0f - fy), fx * fy,
                        (1.0f - fx) * fy};
    PC_COAST c[4], at = {0.0f, 0.0f, 0.0f};
    int i;

    pc_get_bare_cell(h, column, row, c);
    for (i = 0; i < 4; i++) {
        at.shore += w[i] * c[i].shore;
        at.beach += w[i] * c[i].beach;
    }
    return at;
}

/* How far down the foot of a wall is, on the sand or in the water. */
static float get_depth(const PC_HEIGHTS *h, const PC_VEC2 p)
{
    const PC_COAST at = get_coast(h, p[0], p[1]);

    return -pc_get_coast_height(h, &at);
}

/*
 * Seaward of a point of a wall. It comes from the point alone, so that the two
 * pieces that meet there agree, and their shades neither overlap nor part.
 */
static void find_seaward(const _PC_COAST_VIEW *v, const PC_VEC2 p,
                         float out[2])
{
    const float step = PC_HEIGHT_CELL / 2.0f;
    const float gx = get_coast(v->h, p[0] + step, p[1]).shore -
                     get_coast(v->h, p[0] - step, p[1]).shore;
    const float gy = get_coast(v->h, p[0], p[1] + step).shore -
                     get_coast(v->h, p[0], p[1] - step).shore;
    const float length = hypotf(gx, gy);

    out[0] = length > 0.0f ? -gx / length : 0.0f;
    out[1] = length > 0.0f ? -gy / length : 0.0f;
}

static void project(const float eye[2], float x, float y, float height,
                    PC_VERTEX *out)
{
    const float k = pc_get_height_scale(height);

    out->x = eye[0] + (x - eye[0]) * k;
    out->y = eye[1] + (y - eye[1]) * k;
}

/* Soft shade on the sand along the foot of a beach's wall. */
static void draw_foot_shade(const _PC_COAST_VIEW *v, const PC_LAND_EDGE *e,
                            float deep_a, float deep_b)
{
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    static const PC_COLOR dark = {30, 20, 10, 95}, none = {30, 20, 10, 0};
    const float *a = e->from, *b = e->to;
    float na[2], nb[2];
    PC_VERTEX p[4];
    int i;

    find_seaward(v, a, na);
    find_seaward(v, b, nb);
    project(v->eye, a[0], a[1], -deep_a, &p[0]);
    project(v->eye, b[0], b[1], -deep_b, &p[1]);
    project(v->eye, b[0] + nb[0] * 13.0f, b[1] + nb[1] * 13.0f, -deep_b, &p[2]);
    project(v->eye, a[0] + na[0] * 13.0f, a[1] + na[1] * 13.0f, -deep_a, &p[3]);
    for (i = 0; i < 4; i++) {
        p[i].u = p[i].v = 0.0f;
        p[i].color = i < 2 ? dark : none;
    }
    pc_draw_geometry(v->g, NULL, p, 4, indices, 6);
}

/* The face of a wall under the land's edge from a to b. */
static void draw_wall(const _PC_COAST_VIEW *v, const PC_LAND_EDGE *e)
{
    static const PC_COLOR face = {140, 127, 110, 255},
                          foot = {70, 72, 80, 255};
    const float *a = e->from, *b = e->to;
    const float deep_a = get_depth(v->h, a), deep_b = get_depth(v->h, b);
    const int n = count_pieces(v, a[0], a[1], b[0], b[1], 0.0f, 0.0f);
    int i;

    for (i = 0; i < n; i++) {
        const float t = (float)i / n, u = (float)(i + 1) / n;
        const float x = a[0] + (b[0] - a[0]) * t,
                    y = a[1] + (b[1] - a[1]) * t;
        const float z = a[0] + (b[0] - a[0]) * u,
                    w = a[1] + (b[1] - a[1]) * u;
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
    if (e->sand) {
        draw_foot_shade(v, e, deep_a, deep_b);
    }
}

#define COPING 7.0f
#define JOINT 1.0f /* the dark line at a sea wall's top, as baked */
/* As wide as a sea wall's beside one, until the sand is this deep, */
#define WIDE 16.0f
#define TAPER 64.0f /* and COPING where it is so much deeper */
#define CURB 9.0f /* as draw_ramps.c's: the coping stops at them */
#define BURIED 0.62f /* of a mound: past it its sand is too thin to hide it */
#define SPILL 8.0f /* and inland of this from its top */

/* Where a ramp leaves the land: nothing may stand across its way down. */
static bool is_way_down(const PC_HEIGHTS *h, float x, float y)
{
    int i;

    for (i = 0; i < h->ramp_count; i++) {
        const PC_RAMP *r = &h->ramps[i];
        const float dx = x - r->top[0], dy = y - r->top[1];
        const float down = dx * r->axis[0] + dy * r->axis[1];
        const float across = dy * r->axis[0] - dx * r->axis[1];
        const float inland = r->sand ? SPILL : PC_HEIGHT_CELL;
        const float half =
            r->sand ? BURIED * r->half_width : r->half_width - CURB;

        if (down < PC_HEIGHT_CELL && down > -inland && fabsf(across) < half) {
            return true;
        }
    }
    return false;
}

/* 1 where a beach's wall leaves a sea wall, and 0 away from there. */
static float get_joint(const PC_HEIGHTS *h, const PC_VEC2 p)
{
    const float deep = get_coast(h, p[0], p[1]).beach - WIDE;

    return 1.0f - fminf(fmaxf(deep / TAPER, 0.0f), 1.0f);
}

/*
 * The stone top of a beach's wall; a sea wall's is in the ground's picture.
 * Each end is turned by its own point, so that the pieces join on bends.
 */
static void draw_coping(const _PC_COAST_VIEW *v, const PC_LAND_EDGE *e)
{
    static const PC_COLOR stone = {226, 216, 194, 255};
    static const float level[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    const float *a = e->from, *b = e->to;
    const float length = hypotf(b[0] - a[0], b[1] - a[1]);
    const float wider = _PC_SEAWALL_IN - COPING;
    float na[2], nb[2], ja, jb;
    int i, n;

    if (!e->sand || length <= 0.0f) {
        return;
    }
    ja = get_joint(v->h, a);
    jb = get_joint(v->h, b);
    find_seaward(v, a, na);
    find_seaward(v, b, nb);
    for (i = 0; i < 2; i++) {
        na[i] *= -(COPING + wider * ja);
        nb[i] *= -(COPING + wider * jb);
    }
    /* Short pieces, so that a ramp takes out no more than its width. */
    n = v->h->ramp_count > 0 &&
                (is_way_down(v->h, a[0], a[1]) ||
                 is_way_down(v->h, b[0], b[1]))
            ? (int)(length / 3.0f) + 1
            : count_pieces(v, a[0], a[1], b[0], b[1], na[0], na[1]);
    for (i = 0; i < n; i++) {
        const float t = (float)i / n, u = (float)(i + 1) / n;
        const float x = a[0] + (b[0] - a[0]) * t, y = a[1] + (b[1] - a[1]) * t;
        const float z = a[0] + (b[0] - a[0]) * u, w = a[1] + (b[1] - a[1]) * u;
        const float xi = na[0] + (nb[0] - na[0]) * t,
                    yi = na[1] + (nb[1] - na[1]) * t;
        const float zi = na[0] + (nb[0] - na[0]) * u,
                    wi = na[1] + (nb[1] - na[1]) * u;
        const float joint = ja + (jb - ja) * (t + u) / 2.0f;
        const float points[4][2] = {
            {x, y}, {z, w}, {z + zi, w + wi}, {x + xi, y + yi}};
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
        if (joint > 0.0f) { /* the sea wall's dark line fades out */
            const float in = 1.0f - JOINT / fmaxf(hypotf(xi, yi), JOINT);
            const float line[4][2] = {{x + xi * in, y + yi * in},
                                      {z + zi * in, w + wi * in},
                                      {z + zi, w + wi},
                                      {x + xi, y + yi}};

            draw_quad(v, line, level,
                      (PC_COLOR){84, 82, 84, (uint8_t)(178.0f * joint)}, light);
        }
    }
}

void _pc_draw_coast_edges(const _PC_COAST_VIEW *v, const PC_LAND_CUT *cut,
                          bool tops)
{
    int i;

    for (i = 0; i < cut->edge_count; i++) {
        if (tops) {
            draw_coping(v, &cut->edges[i]);
        } else {
            draw_wall(v, &cut->edges[i]);
        }
    }
}
