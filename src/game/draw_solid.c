/* What the walls and the roof of a building are both drawn with. */
#include <math.h>

#include "pc/building_view.h"

#include "draw_building_internal.h"

#define QUARTER 1.57079633f
#define MOST_ARCS 8
#define BAY 34.0f /* world pixels of wall that two triangles bend no picture in */

const float _pc_side_ways[PC_BUILDING_SIDES][2] = {
    {1, 0}, {0, -1}, {-1, 0}, {0, 1}};

void _pc_place_point(const _PC_SOLID *solid, float x, float y, float height,
                     float *out_x, float *out_y)
{
    const float k = pc_get_height_scale(height * solid->stretch[2]);
    const float px = (solid->eye[0] + (x - solid->eye[0]) * k) *
                     solid->stretch[0];
    const float py = (solid->eye[1] + (y - solid->eye[1]) * k) *
                     solid->stretch[1];

    *out_x = solid->middle[0] + px * solid->c - py * solid->s;
    *out_y = solid->middle[1] + px * solid->s + py * solid->c;
}

void _pc_place_vertex(const _PC_SOLID *solid, PC_VERTEX *v, float x, float y,
                      float height, const PC_TEXTURE *texture, float u,
                      float w)
{
    const float in_u = 0.5f / pc_get_texture_width(texture);
    const float in_v = 0.5f / pc_get_texture_height(texture);
    const PC_COLOR white = {255, 255, 255, 255};

    _pc_place_point(solid, x, y, height, &v->x, &v->y);
    v->u = fminf(fmaxf(u, in_u), 1.0f - in_u);
    v->v = fminf(fmaxf(w, in_v), 1.0f - in_v);
    v->color = white;
}

void _pc_draw_quad(PC_GRAPHICS *g, const PC_TEXTURE *texture,
                   const PC_VERTEX v[4])
{
    static const int indices[6] = {0, 1, 2, 0, 2, 3};

    pc_draw_geometry(g, texture, v, 4, indices, 6);
}

int _pc_choose_copy(float density, float wanted, int count)
{
    int copy = 0;

    while (copy < count - 1 && density / 2.0f >= wanted * 0.8f) {
        density /= 2.0f;
        copy++;
    }
    return copy;
}

void _pc_make_ring(_PC_RING *ring, const _PC_SOLID *solid, float grow)
{
    const float radius = solid->look->form->radius + grow;
    const float straight[2] = {solid->look->width / 2.0f + grow - radius,
                               solid->look->height / 2.0f + grow - radius};
    /* So that no more than a third of a pixel is cut off a corner. */
    const int arcs = (int)fminf(
        fmaxf(ceilf(0.96f * sqrtf(radius * solid->zoom)), 2.0f), MOST_ARCS);
    int side, i;

    ring->count = 0;
    for (side = 0; side < PC_BUILDING_SIDES; side++) {
        const float *way = _pc_side_ways[side];
        const float out_x = -way[1], out_y = way[0];
        const float half = straight[side % 2], out = straight[1 - side % 2];
        const float bay = fmaxf(BAY, 1.6f * BAY / solid->zoom);
        const int bays = (int)ceilf(2.0f * half * solid->stretch[side % 2] / bay);

        for (i = 0; i < bays + arcs; i++) {
            const float along =
                i < bays ? -half + 2.0f * half * i / bays : half;
            const float turn = i < bays ? 0.0f : QUARTER * (i - bays) / arcs;
            const float c = radius * cosf(turn), s = radius * sinf(turn);

            ring->points[ring->count][0] =
                way[0] * (along + s) + out_x * (out + c);
            ring->points[ring->count][1] =
                way[1] * (along + s) + out_y * (out + c);
            ring->sides[ring->count++] = (PC_BUILDING_SIDE)(
                (side + (i - bays >= (arcs + 1) / 2)) % PC_BUILDING_SIDES);
        }
    }
}
