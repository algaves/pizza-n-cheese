/* The ground: the chunks in sight, as opaque squares. */
#include <limits.h>
#include <math.h>

#include "pc/building_view.h"

#include "relief_internal.h"

/* Cells past the map show the outer chunk, so there is no edge. */
CELL _pc_find_cell(const PC_GROUND_PICTURE *ground, int column, int row)
{
    const float border = (float)PC_CHUNK_BORDER / PC_CHUNK_IMAGE;
    const float origin = pc_get_ground_origin(&ground->cache);
    const int slot = pc_get_ground_slot(&ground->cache, column, row);
    const int side = ground->cache.side;
    CELL cell = {ground->outer,
                 origin + column * PC_CHUNK_PIXELS,
                 origin + row * PC_CHUNK_PIXELS,
                 border,
                 border,
                 1.0f - 2.0f * border,
                 1.0f / PC_TEXELS_PER_PIXEL};

    if (slot >= 0 && ground->chunks[slot] != NULL) {
        cell.texture = ground->chunks[slot];
    } else if (column >= 0 && row >= 0 && column < side && row < side) {
        cell.texture = ground->overview;
        cell.size = 1.0f / side;
        cell.u = column * cell.size;
        cell.v = row * cell.size;
        cell.texel = PC_CHUNK_PIXELS / PC_OVERVIEW_TEXELS;
    }
    if (cell.texture == ground->outer && ground->sea[ground->frame] != NULL) {
        cell.texture = ground->sea[ground->frame];
    }
    return cell;
}

int _pc_count_parts(const PC_TEXTURE *texture, float on_screen)
{
    const float longest =
        0.88f * sqrtf((float)INT_MAX / 4.0f / pc_get_texture_width(texture));
    int parts = 1;

    while (on_screen / parts > longest) {
        parts *= 2;
    }
    return parts;
}

/* The part of a cell between two of its parts x parts grid lines. */
static void draw_part(PC_GRAPHICS *g, const CELL *cell, int column, int row,
                      int parts)
{
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    static const PC_COLOR white = {255, 255, 255, 255};
    PC_VERTEX vertices[4];
    int i;

    for (i = 0; i < 4; i++) {
        PC_VERTEX *v = &vertices[i];
        const bool right = i == 1 || i == 2;
        const bool bottom = i >= 2;

        const float across = (float)(column + right) / parts;
        const float down = (float)(row + bottom) / parts;

        v->x = cell->x + across * PC_CHUNK_PIXELS;
        v->y = cell->y + down * PC_CHUNK_PIXELS;
        v->u = cell->u + across * cell->size;
        v->v = cell->v + down * cell->size;
        v->color = white;
    }
    pc_draw_geometry(g, cell->texture, vertices, 4, indices, 6);
}

void _pc_draw_ground_cell(PC_GRAPHICS *g, const CELL *cell, float scale)
{
    const int parts = _pc_count_parts(cell->texture, PC_CHUNK_PIXELS * scale);
    int column, row;

    for (row = 0; row < parts; row++) {
        for (column = 0; column < parts; column++) {
            draw_part(g, cell, column, row, parts);
        }
    }
}

void _pc_draw_deep(PC_GRAPHICS *g, const PC_GROUND_PICTURE *ground,
                   int column, int row, const CELL *cell, float scale)
{
    const int slot = pc_get_ground_slot(&ground->cache, column, row);
    const PC_TEXTURE *sea = ground->sea[ground->frame];
    const float border = (float)PC_CHUNK_BORDER / PC_CHUNK_IMAGE;
    CELL over = *cell;
    int x, y, parts, most;
    uint64_t deep;

    if (ground->frame == 0 || sea == NULL || slot < 0 ||
        ground->chunks[slot] == NULL || cell->texture != ground->chunks[slot]) {
        return;
    }
    deep = ground->deep[slot];
    over.texture = sea;
    over.u = over.v = border;
    over.size = 1.0f - 2.0f * border;
    /* The CPU renderer leaves out a picture that is too large on screen. */
    parts = _pc_count_parts(sea, PC_CHUNK_PIXELS * scale);
    most = parts < PC_SEA_SQUARES ? PC_SEA_SQUARES / parts : 1;
    for (y = 0; deep != 0 && y < PC_SEA_SQUARES; y++) {
        for (x = 0; x < PC_SEA_SQUARES; x++) {
            static const int indices[6] = {0, 1, 2, 0, 2, 3};
            static const PC_COLOR white = {255, 255, 255, 255};
            PC_VERTEX vertices[4];
            int to = x, i;

            while (to < PC_SEA_SQUARES && to - x < most &&
                   (deep >> (y * PC_SEA_SQUARES + to) & 1) != 0) {
                to++;
            }
            if (to == x) {
                continue;
            }
            for (i = 0; i < 4; i++) {
                const float across =
                    (float)(i == 1 || i == 2 ? to : x) / PC_SEA_SQUARES;
                const float down = (float)(y + (i >= 2)) / PC_SEA_SQUARES;

                vertices[i].x = over.x + across * PC_CHUNK_PIXELS;
                vertices[i].y = over.y + down * PC_CHUNK_PIXELS;
                vertices[i].u = over.u + across * over.size;
                vertices[i].v = over.v + down * over.size;
                vertices[i].color = white;
            }
            pc_draw_geometry(g, sea, vertices, 4, indices, 6);
            x = to - 1;
        }
    }
}

/*
 * The piece of one cell under (left, top, right, bottom), drawn moved away
 * from center by k. scale: screen pixels per world pixel before k.
 */
static void draw_raised_piece(PC_GRAPHICS *g, const CELL *cell,
                              const float area[4], const PC_VEC2 center,
                              float k, float scale)
{
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    static const PC_COLOR white = {255, 255, 255, 255};
    const float side = fmaxf(area[2] - area[0], area[3] - area[1]);
    const float per_pixel = cell->size / PC_CHUNK_PIXELS;
    /*
     * Half a texel inside the footprint: the CPU renderer cuts coordinates
     * down to whole texels, and would take the paving's beside the roof.
     */
    const float inset = 0.5f * cell->texel;
    const int parts = _pc_count_parts(cell->texture, side * scale * k);
    int column, row, i;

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
                vertices[i].u =
                    cell->u + (fminf(fmaxf(ground[0], area[0] + inset),
                                     area[2] - inset) - cell->x) * per_pixel;
                vertices[i].v =
                    cell->v + (fminf(fmaxf(ground[1], area[1] + inset),
                                     area[3] - inset) - cell->y) * per_pixel;
                vertices[i].color = white;
            }
            pc_draw_geometry(g, cell->texture, vertices, 4, indices, 6);
        }
    }
}

void _pc_draw_raised_ground(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                            const PC_BUILDING *b, const PC_VEC2 center,
                            float k, float scale)
{
    const float side = PC_CHUNK_PIXELS;
    const float origin = pc_get_ground_origin(&scene->ground.cache);
    const int left = (int)floorf((b->left - origin) / side);
    const int top = (int)floorf((b->top - origin) / side);
    const int right = (int)floorf((b->left + b->width - origin) / side);
    const int bottom = (int)floorf((b->top + b->height - origin) / side);
    int column, row;

    for (row = top; row <= bottom; row++) {
        for (column = left; column <= right; column++) {
            const CELL cell = _pc_find_cell(&scene->ground, column, row);
            const float area[4] = {fmaxf(b->left, cell.x),
                                   fmaxf(b->top, cell.y),
                                   fminf(b->left + b->width, cell.x + side),
                                   fminf(b->top + b->height, cell.y + side)};

            if (area[0] < area[2] && area[1] < area[3]) {
                draw_raised_piece(g, &cell, area, center, k, scale);
            }
        }
    }
}
