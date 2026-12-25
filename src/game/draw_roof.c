/* The roof of a building with a look. */
#include <math.h>

#include "pc/building_view.h"

#include "draw_building_internal.h"

#define OVERLAP 1.0f /* pixels, or cracks show between two parts */

void _pc_place_on_roof(const _PC_SOLID *solid, PC_VERTEX *v,
                        const PC_TEXTURE *texture, float x, float y,
                        float height)
{
    const PC_BUILDING_LOOK *look = solid->look;
    const float u =
        x / (look->width + 2.0f * look->form->overhang);
    const float w =
        y / (look->height + 2.0f * look->form->overhang);
    const float turned[4][2] = {{u, w}, {-w, u}, {-u, -w}, {w, -u}};

    _pc_place_vertex(solid, v, x, y, height, texture,
                     turned[solid->quarters][0] + 0.5f,
                     turned[solid->quarters][1] + 0.5f);
}

/* A level rectangle, in parts if the CPU renderer needs them. */
static void draw_rectangle(PC_GRAPHICS *g, const _PC_SOLID *solid,
                           const PC_TEXTURE *texture, float left, float top,
                           float right, float bottom, float height)
{
    const float side = fmaxf((right - left) * solid->stretch[0],
                             (bottom - top) * solid->stretch[1]);
    const int parts = _pc_count_parts(
        texture, side * solid->zoom *
                     pc_get_height_scale(height * solid->stretch[2]));
    int part, k;

    for (part = 0; part < parts * parts; part++) {
        PC_VERTEX v[4];

        for (k = 0; k < 4; k++) {
            const int column = part % parts + (k == 1 || k == 2);
            const int row = part / parts + (k >= 2);

            _pc_place_on_roof(solid, &v[k], texture,
                  left + (right - left) * (float)column / parts,
                  top + (bottom - top) * (float)row / parts, height);
        }
        _pc_draw_quad(g, texture, v);
    }
}

/* Its cross of rectangles, then the round corners, each a bit into the next. */
static void draw_flat(PC_GRAPHICS *g, const _PC_SOLID *solid,
                      const PC_TEXTURE *texture, const _PC_RING *ring)
{
    const PC_BUILDING_FORM *form = solid->look->form;
    const float radius = form->radius + form->overhang;
    const float x = solid->look->width / 2.0f + form->overhang;
    const float y = solid->look->height / 2.0f + form->overhang;
    const float in_x = x - radius, in_y = y - radius;
    const float under_x = in_x - OVERLAP, under_y = in_y - OVERLAP;
    int i;

    draw_rectangle(g, solid, texture, -in_x, -y, in_x, -under_y, form->high);
    draw_rectangle(g, solid, texture, -x, -in_y, x, in_y, form->high);
    draw_rectangle(g, solid, texture, -in_x, under_y, in_x, y, form->high);
    for (i = 0; i < ring->count; i++) {
        const float *a = ring->points[i];
        const float *b = ring->points[(i + 1) % ring->count];
        PC_VERTEX v[3];

        if (fabsf(a[0] - b[0]) < 0.01f || fabsf(a[1] - b[1]) < 0.01f) {
            continue; /* a side, not a corner */
        }
        _pc_place_on_roof(solid, &v[0], texture, a[0] + b[0] < 0.0f ? -under_x : under_x,
              a[1] + b[1] < 0.0f ? -under_y : under_y, form->high);
        _pc_place_on_roof(solid, &v[1], texture, a[0], a[1], form->high);
        _pc_place_on_roof(solid, &v[2], texture, b[0], b[1], form->high);
        pc_draw_geometry(g, texture, v, 3, NULL, 0);
    }
}

/* Up to a ridge along the longer side. */
static void draw_hip(PC_GRAPHICS *g, const _PC_SOLID *solid,
                     const PC_TEXTURE *texture, const _PC_RING *ring)
{
    const PC_BUILDING_FORM *form = solid->look->form;
    const float shrink =
        form->half_ridge / (solid->look->width / 2.0f + form->overhang);
    int i;

    for (i = 0; i < ring->count; i++) {
        const float *a = ring->points[i];
        const float *b = ring->points[(i + 1) % ring->count];
        const float top = form->high + form->ridge;
        PC_VERTEX v[4];

        _pc_place_on_roof(solid, &v[0], texture, a[0], a[1], form->high);
        _pc_place_on_roof(solid, &v[1], texture, b[0], b[1], form->high);
        _pc_place_on_roof(solid, &v[2], texture, b[0] * shrink, 0.0f, top);
        _pc_place_on_roof(solid, &v[3], texture, a[0] * shrink, 0.0f, top);
        _pc_draw_quad(g, texture, v);
    }
}

void _pc_draw_roof(PC_GRAPHICS *g, const _PC_SOLID *solid)
{
    const PC_BUILDING_FORM *form = solid->look->form;
    const float scale =
        solid->zoom * pc_get_height_scale(form->high * solid->stretch[2]);
    const float density = pc_get_texture_width(solid->art->roof[0]) /
        ((solid->quarters % 2 ? solid->look->height : solid->look->width) +
         2.0f * form->overhang);
    const PC_TEXTURE *texture = solid->art->roof[_pc_choose_copy(
        density, scale * fmaxf(solid->stretch[0], solid->stretch[1]),
        PC_BUILDING_LEVELS)];
    _PC_RING ring;

    _pc_make_ring(&ring, solid, form->overhang);
    if (form->ridge > 0.0f) {
        draw_hip(g, solid, texture, &ring);
    } else {
        draw_flat(g, solid, texture, &ring);
    }
    _pc_draw_blocks(g, solid, texture);
}
