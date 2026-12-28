/*
 * The faces of the posts as solids (DESIGN.md "Posts as solids"): each is
 * turned, projected corner by corner at its own height, left out if turned
 * away, and gathered into as few draw calls as can be.
 */
#include <math.h>

#include "draw_prop_internal.h"

#define DEG_TO_RAD 0.017453293f
/* posts.png: 8 blocks, one for each light, 4 to a row. */
#define BLOCK_WIDTH 128.0f
#define BLOCK_HEIGHT 80.0f

void _pc_begin_faces(_PC_FACES *f, PC_GRAPHICS *g, const PC_TEXTURE *texture,
                     const PC_VEC2 foot, float degrees, const PC_VEC2 eye)
{
    f->g = g;
    f->texture = texture;
    f->foot[0] = foot[0];
    f->foot[1] = foot[1];
    f->eye[0] = eye[0];
    f->eye[1] = eye[1];
    f->degrees = degrees;
    f->vertex_count = f->index_count = 0;
}

void _pc_flush_faces(_PC_FACES *f)
{
    if (f->vertex_count > 0) {
        pc_draw_geometry(f->g, f->texture, f->vertices, f->vertex_count,
                         f->indices, f->index_count);
    }
    f->vertex_count = f->index_count = 0;
}

/* Twice the area: positive if they go round as seen from outside. */
static float get_winding(const PC_VERTEX *p, int count)
{
    float sum = 0.0f;
    int i;

    for (i = 1; i < count - 1; i++) {
        /* From the first one, not to lose the small area in far places. */
        sum += (p[i].x - p[0].x) * (p[i + 1].y - p[0].y) -
               (p[i + 1].x - p[0].x) * (p[i].y - p[0].y);
    }
    return sum;
}

void _pc_add_face(_PC_FACES *f, const _PC_CORNER *corners, int count,
                  float turn, float du, float dv)
{
    const PC_COLOR white = {255, 255, 255, 255};
    const float width = (float)pc_get_texture_width(f->texture);
    const float height = (float)pc_get_texture_height(f->texture);
    const float c = cosf(turn * DEG_TO_RAD), s = sinf(turn * DEG_TO_RAD);
    PC_VERTEX *out;
    int i, first;

    if (f->vertex_count + count > PC_MAX_DRAW_VERTICES) {
        _pc_flush_faces(f);
    }
    first = f->vertex_count;
    out = &f->vertices[first];
    for (i = 0; i < count; i++) {
        const _PC_CORNER *k = &corners[i];
        const _PC_PART part = {k->x * c - k->y * s, k->x * s + k->y * c,
                               k->up};
        PC_VEC2 seen;

        _pc_project_part(seen, f->foot, f->degrees, part, f->eye);
        out[i] = (PC_VERTEX){seen[0], seen[1], (k->u + du) / width,
                             (k->v + dv) / height, white};
    }
    if (get_winding(out, count) <= 0.0f) {
        return;
    }
    for (i = 1; i < count - 1; i++) {
        f->indices[f->index_count++] = first;
        f->indices[f->index_count++] = first + i;
        f->indices[f->index_count++] = first + i + 1;
    }
    f->vertex_count += count;
}

void _pc_add_side(_PC_FACES *f, const _PC_CORNER *corners, int count,
                  float turn, float side)
{
    const int block =
        (int)floorf((f->degrees - turn - side) / 45.0f + 0.5f) & 7;

    _pc_add_face(f, corners, count, turn,
                 (float)(block % 4) * BLOCK_WIDTH,
                 (float)(block / 4) * BLOCK_HEIGHT);
}
