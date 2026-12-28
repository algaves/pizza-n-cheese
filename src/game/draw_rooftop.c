/* The blocks that stand on the roof of a building with a look. */
#include <math.h>

#include "pc/building_view.h"
#include "pc/shape.h"

#include "draw_building_internal.h"

#define OVERLAP 0.5f /* pixels, or cracks show under a block's top */
/* In screen pixels: what leans or stands out by less is left out. */
#define LEAST_LEAN 1.0f
#define LEAST_CORNER 0.5f

/*
 * A block without the corners that would not show at this size: hundreds of
 * triangles less for the CPU renderer, zoomed out.
 */
static void simplify(PC_BUILDING_BLOCK *out, const PC_BUILDING_BLOCK *block,
                     float zoom)
{
    int kept = 0, i, k;

    *out = *block;
    out->count = 1;
    for (i = 1; i < block->count; i++) {
        const float *a = block->outline[kept];
        const float *b = block->outline[(i + 1) % block->count];
        const float x = b[0] - a[0], y = b[1] - a[1];
        const float length = fmaxf(hypotf(x, y), 0.01f);
        bool shows = false;

        /* All that this straight side would leave out */
        for (k = kept + 1; k <= i && !shows; k++) {
            const float *p = block->outline[k];

            shows = fabsf(x * (p[1] - a[1]) - y * (p[0] - a[0])) * zoom >
                    LEAST_CORNER * length;
        }
        if (shows || out->count + block->count - i <= 3) {
            kept = i;
            out->outline[out->count][0] = block->outline[i][0];
            out->outline[out->count++][1] = block->outline[i][1];
        }
    }
}

/* From one outline up to the next one's, but for what is turned away. */
static void draw_slope(PC_GRAPHICS *g, const _PC_SOLID *solid,
                       const PC_TEXTURE *texture,
                       const PC_BUILDING_BLOCK *block,
                       const PC_BUILDING_BLOCK *next)
{
    int i, k;

    for (i = 0; i < block->count; i++) {
        const int j = (i + 1) % block->count;
        PC_VERTEX v[4];
        float area = 0.0f;

        _pc_place_on_roof(solid, &v[0], texture, block->outline[i][0],
              block->outline[i][1], block->low);
        _pc_place_on_roof(solid, &v[1], texture, block->outline[j][0],
              block->outline[j][1], block->low);
        _pc_place_on_roof(solid, &v[2], texture, next->outline[j][0], next->outline[j][1],
              block->high);
        _pc_place_on_roof(solid, &v[3], texture, next->outline[i][0], next->outline[i][1],
              block->high);
        for (k = 0; k < 4; k++) {
            const PC_VERTEX *a = &v[k], *b = &v[(k + 1) % 4];

            area += a->x * b->y - b->x * a->y;
        }
        if (area < 0.0f) {
            _pc_draw_quad(g, texture, v);
        }
    }
}

/* The sides that face the eye, in one colour, lit from the north west. */
static void draw_sides(PC_GRAPHICS *g, const _PC_SOLID *solid,
                       const PC_BUILDING_BLOCK *block)
{
    int i, k;

    for (i = 0; i < block->count; i++) {
        const float *a = block->outline[i];
        const float *b = block->outline[(i + 1) % block->count];
        const float out_x = a[1] - b[1], out_y = b[0] - a[0];
        /* Out of it in the world, where the sun is */
        const float across = out_x / solid->stretch[0];
        const float down = out_y / solid->stretch[1];
        const float east = across * solid->c - down * solid->s;
        const float south = across * solid->s + down * solid->c;
        const float light =
            0.68f - 0.22f * (east + south) / hypotf(east, south) / 1.41421356f;
        const PC_COLOR color = {(uint8_t)(block->side.r * light),
                                (uint8_t)(block->side.g * light),
                                (uint8_t)(block->side.b * light), 255};
        float x[4], y[4];

        if ((solid->eye[0] - a[0]) * out_x + (solid->eye[1] - a[1]) * out_y <=
            0.0f) {
            continue;
        }
        for (k = 0; k < 4; k++) {
            const float *p = k == 0 || k == 3 ? a : b;

            _pc_place_point(solid, p[0], p[1],
                            k < 2 ? block->low : block->high + OVERLAP, &x[k],
                            &y[k]);
        }
        pc_draw_filled_polygon(g, x, y, 4, color);
    }
}

static void draw_top(PC_GRAPHICS *g, const _PC_SOLID *solid,
                     const PC_TEXTURE *texture, const PC_BUILDING_BLOCK *block)
{
    PC_VERTEX v[24];
    int indices[3 * 22], i;

    for (i = 0; i < block->count; i++) {
        _pc_place_on_roof(solid, &v[i], texture, block->outline[i][0],
              block->outline[i][1], block->high);
    }
    for (i = 0; i < block->count - 2; i++) {
        indices[3 * i] = 0;
        indices[3 * i + 1] = i + 1;
        indices[3 * i + 2] = i + 2;
    }
    pc_draw_geometry(g, texture, v, block->count, indices,
                     3 * (block->count - 2));
}

/* True if its top is seen off its place on the roof, by enough to draw it. */
static bool is_leaning(const _PC_SOLID *solid, const PC_BUILDING_BLOCK *block)
{
    float most = 0.0f;
    int i;

    for (i = 0; i < block->count; i++) {
        const float *p = block->outline[i];

        most = fmaxf(most, hypotf((p[0] - solid->eye[0]) * solid->stretch[0],
                                  (p[1] - solid->eye[1]) * solid->stretch[1]));
    }
    return most * solid->zoom *
               (pc_get_height_scale(block->high * solid->stretch[2]) -
                pc_get_height_scale(solid->look->form->high * solid->stretch[2])) >=
           LEAST_LEAN;
}

void _pc_draw_blocks(PC_GRAPHICS *g, const _PC_SOLID *solid,
                     const PC_TEXTURE *texture)
{
    const int count = solid->look->form->block_count + solid->look->block_count;
    int i;

    for (i = 0; i < count; i++) {
        const PC_BUILDING_BLOCK *block = pc_get_building_block(solid->look, i);
        PC_BUILDING_BLOCK simple;

        if (!is_leaning(solid, block)) {
            continue; /* the roof's picture shows it from above */
        }
        if (block->slope) {
            draw_slope(g, solid, texture, block,
                       pc_get_building_block(solid->look, i + 1));
        } else {
            simplify(&simple, block, solid->zoom);
            draw_sides(g, solid, &simple);
            draw_top(g, solid, texture, &simple);
        }
    }
}
