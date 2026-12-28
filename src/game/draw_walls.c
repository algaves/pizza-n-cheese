/* The walls of a building with a look, from its pictures. */
#include <math.h>

#include "pc/building_view.h"

#include "draw_building_internal.h"

#define DENSITY 2.0f /* texels per pixel of a wall's picture, */
#define AWNING_DENSITY 4.0f
#define AWNING_BORDER 2.0f /* pixels at each end of the widest awning */
#define OVERLAP 1.0f       /* pixels, or cracks show between two bands */

/* The outline from low to high, only what faces the eye. */
static void draw_band(PC_GRAPHICS *g, const _PC_SOLID *solid, float grow,
                      float low, float high)
{
    const PC_BUILDING_LOOK *look = solid->look;
    const PC_BUILDING_FORM *form = look->form;
    const float zoom = solid->zoom;
    const float bay = PC_FLOOR_HEIGHT * fmaxf(1.0f, 1.6f / zoom);
    const int rows = (int)ceilf((high - low) * solid->stretch[2] / bay);
    const int level = _pc_choose_copy(DENSITY, zoom, PC_BUILDING_LEVELS);
    _PC_RING ring;
    int i, row, k;

    _pc_make_ring(&ring, solid, grow);
    for (i = 0; i < ring.count; i++) {
        const float *a = ring.points[i];
        const float *b = ring.points[(i + 1) % ring.count];
        const float out_x = a[1] - b[1], out_y = b[0] - a[0];
        const float away = ((solid->eye[0] - a[0]) * out_x +
                            (solid->eye[1] - a[1]) * out_y) /
                           hypotf(out_x, out_y);
        const int side = ring.sides[i];
        /* The side of the world that it is on in the pictures */
        PC_TEXTURE *const *copies =
            solid->art->walls[(side - solid->quarters) & 3][level];
        const float span =
            (side % 2 == 0 ? look->width : look->height) + 2.0f * form->overhang;

        if (away <= 0.0f) {
            continue;
        }
        for (row = 0; row < rows; row++) {
            const float from = low + (high - low) * row / rows;
            const float to = low + (high - low) * (row + 1) / rows;
            /* How much of its height is seen */
            const float lean =
                away * solid->stretch[1 - side % 2] *
                (pc_get_height_scale(to * solid->stretch[2]) -
                 pc_get_height_scale(from * solid->stretch[2])) / (to - from);
            const PC_TEXTURE *texture =
                copies[_pc_choose_copy(DENSITY, zoom * lean, PC_WALL_LEANS)];
            PC_VERTEX v[4];

            for (k = 0; k < 4; k++) {
                const float *p = k == 0 || k == 3 ? a : b;
                const float height = k < 2 ? from : to;
                const float along = p[0] * _pc_side_ways[side][0] +
                                    p[1] * _pc_side_ways[side][1];

                _pc_place_vertex(solid, &v[k], p[0], p[1], height, texture,
                                 along / span + 0.5f,
                                 1.0f - height / form->high);
            }
            _pc_draw_quad(g, texture, v);
        }
    }
}

/* Those of the walls that face the eye, or of the others. */
static void draw_awnings(PC_GRAPHICS *g, const _PC_SOLID *solid, bool facing)
{
    const PC_BUILDING_FORM *form = solid->look->form;
    const PC_TEXTURE *texture = solid->art->awnings[_pc_choose_copy(
        AWNING_DENSITY, solid->zoom, PC_BUILDING_LEVELS)];
    float widest = 0.0f;
    int i, k;

    for (i = 0; i < form->awning_count; i++) {
        widest = fmaxf(widest, form->awnings[i].width);
    }
    for (i = 0; i < form->awning_count; i++) {
        const PC_AWNING *a = &form->awnings[i];
        const float *way = _pc_side_ways[a->side];
        const float wall = (a->side % 2 == 0 ? solid->look->height
                                             : solid->look->width) / 2.0f;
        const float eye = solid->eye[1] * way[0] - solid->eye[0] * way[1];
        const float half = a->width / 2.0f + AWNING_BORDER / 2.0f;
        PC_VERTEX v[4];

        if ((eye > wall) != facing) {
            continue;
        }
        for (k = 0; k < 4; k++) {
            const float across = k == 0 || k == 3 ? -half : half;
            const float along = a->middle + across;
            const float out = wall + (k < 2 ? PC_AWNING_DEPTH : 0.0f);

            _pc_place_vertex(solid, &v[k], way[0] * along - way[1] * out,
                             way[1] * along + way[0] * out,
                             k < 2 ? a->low : a->high, texture,
                             across / (widest + 2.0f * AWNING_BORDER) + 0.5f,
                             (i + (k < 2 ? 0.98f : 0.01f)) / form->awning_count);
        }
        _pc_draw_quad(g, texture, v);
    }
}

void _pc_draw_walls(PC_GRAPHICS *g, const _PC_SOLID *solid)
{
    const PC_BUILDING_FORM *form = solid->look->form;

    draw_awnings(g, solid, false);
    draw_band(g, solid, 0.0f, 0.0f, form->low + OVERLAP);
    draw_awnings(g, solid, true);
    draw_band(g, solid, form->overhang, form->low, form->high + OVERLAP);
}
