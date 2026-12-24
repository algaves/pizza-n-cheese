/* The ground: the baked chunks in sight, as opaque squares. */
#include <math.h>

#include "pc/building_view.h"

#include "drive_scene_internal.h"

/*
 * The longest side a quad may have on screen: past about 1000 pixels the CPU
 * renderer draws nothing (see pc_create_opaque_texture).
 */
#define MAX_ON_SCREEN 900.0f

/* The part of a chunk between two of its parts x parts grid lines. */
static void draw_part(PC_GRAPHICS *g, const PC_TEXTURE *chunk, float x,
                      float y, int column, int row, int parts)
{
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    static const PC_COLOR white = {255, 255, 255, 255};
    const float near = (float)PC_CHUNK_BORDER / PC_CHUNK_IMAGE;
    const float inner = 1.0f - 2.0f * near;
    PC_VERTEX vertices[4];
    int i;

    for (i = 0; i < 4; i++) {
        PC_VERTEX *v = &vertices[i];
        const bool right = i == 1 || i == 2;
        const bool bottom = i >= 2;

        const float across = (float)(column + right) / parts;
        const float down = (float)(row + bottom) / parts;

        v->x = x + across * PC_CHUNK_PIXELS;
        v->y = y + down * PC_CHUNK_PIXELS;
        v->u = near + across * inner;
        v->v = near + down * inner;
        v->color = white;
    }
    pc_draw_geometry(g, chunk, vertices, 4, indices, 6);
}

/* Cells past the baked chunks show the outer one, so there is no edge. */
static void draw_chunk(PC_GRAPHICS *g, const PC_TEXTURE *chunk, float x,
                       float y, float scale)
{
    int parts = 1, column, row;

    /* Powers of two, so the cuts fall on whole texels. */
    while (PC_CHUNK_PIXELS * scale / parts > MAX_ON_SCREEN) {
        parts *= 2;
    }
    for (row = 0; row < parts; row++) {
        for (column = 0; column < parts; column++) {
            draw_part(g, chunk, x, y, column, row, parts);
        }
    }
}

void _pc_draw_terrain(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                      const PC_TRANSFORM *view, float cx, float cy,
                      float radius)
{
    const float side = PC_CHUNK_PIXELS;
    const float origin = _PC_GROUND_ORIGIN;
    const int left = (int)floorf((cx - radius - origin) / side);
    const int top = (int)floorf((cy - radius - origin) / side);
    const int right = (int)floorf((cx + radius - origin) / side);
    const int bottom = (int)floorf((cy + radius - origin) / side);
    /* A chunk's half diagonal on screen: the view only turns and scales. */
    const float scale = hypotf(view->a, view->b);
    const float margin = side * 0.75f * scale;
    int width, height, column, row;

    pc_get_graphics_size(g, &width, &height);
    for (row = top; row <= bottom; row++) {
        for (column = left; column <= right; column++) {
            const float x = origin + column * side;
            const float y = origin + row * side;
            const bool baked = column >= 0 && row >= 0 &&
                               column < PC_GROUND_CHUNKS &&
                               row < PC_GROUND_CHUNKS;
            float sx = x + side / 2.0f, sy = y + side / 2.0f;

            pc_transform_coordinates(view, &sx, &sy);
            if (sx > -margin && sy > -margin && sx < width + margin &&
                sy < height + margin) {
                draw_chunk(g,
                           scene->chunks[baked ? row * PC_GROUND_CHUNKS + column
                                               : _PC_OUTER_CHUNK],
                           x, y, scale);
            }
        }
    }
}

/*
 * The piece of one chunk under (left, top, right, bottom), drawn moved away
 * from center by k. scale: screen pixels per world pixel before k.
 */
static void draw_raised_piece(PC_GRAPHICS *g, const PC_TEXTURE *chunk,
                              const float area[4], float chunk_x,
                              float chunk_y, const PC_VEC2 center, float k,
                              float scale)
{
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    static const PC_COLOR white = {255, 255, 255, 255};
    const float side = fmaxf(area[2] - area[0], area[3] - area[1]);
    const float texel = PC_TEXELS_PER_PIXEL / PC_CHUNK_IMAGE;
    /*
     * Half a texel inside the footprint: the CPU renderer cuts coordinates
     * down to whole texels, and would take the paving's beside the roof.
     */
    const float inset = 0.5f / PC_TEXELS_PER_PIXEL;
    int parts = 1, column, row, i;

    while (side * scale * k / parts > MAX_ON_SCREEN) {
        parts *= 2;
    }
    for (row = 0; row < parts; row++) {
        for (column = 0; column < parts; column++) {
            PC_VERTEX vertices[4];

            for (i = 0; i < 4; i++) {
                const int right = i == 1 || i == 2, bottom = i >= 2;
                const PC_VEC2 ground = {
                    area[0] + (area[2] - area[0]) * (column + right) / parts,
                    area[1] + (area[3] - area[1]) * (row + bottom) / parts};
                PC_VEC2 raised;

                pc_project_point(raised, ground, center, k);
                vertices[i].x = raised[0];
                vertices[i].y = raised[1];
                vertices[i].u = (float)PC_CHUNK_BORDER / PC_CHUNK_IMAGE +
                                (fminf(fmaxf(ground[0], area[0] + inset),
                                       area[2] - inset) - chunk_x) * texel;
                vertices[i].v = (float)PC_CHUNK_BORDER / PC_CHUNK_IMAGE +
                                (fminf(fmaxf(ground[1], area[1] + inset),
                                       area[3] - inset) - chunk_y) * texel;
                vertices[i].color = white;
            }
            pc_draw_geometry(g, chunk, vertices, 4, indices, 6);
        }
    }
}

void _pc_draw_raised_ground(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                            const PC_BUILDING *b, const PC_VEC2 center,
                            float k, float scale)
{
    const float side = PC_CHUNK_PIXELS;
    const float origin = _PC_GROUND_ORIGIN;
    int column, row;

    for (row = 0; row < PC_GROUND_CHUNKS; row++) {
        for (column = 0; column < PC_GROUND_CHUNKS; column++) {
            const float x = origin + column * side;
            const float y = origin + row * side;
            const float area[4] = {
                fmaxf(b->left, x), fmaxf(b->top, y),
                fminf(b->left + b->width, x + side),
                fminf(b->top + b->height, y + side)};

            if (area[0] < area[2] && area[1] < area[3]) {
                draw_raised_piece(
                    g, scene->chunks[row * PC_GROUND_CHUNKS + column], area, x,
                    y, center, k, scale);
            }
        }
    }
}
