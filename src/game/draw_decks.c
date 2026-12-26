/*
 * Bridges and piers, over the water and the sand, and their shadow. The
 * ground's own picture is what is under them, so that it lies at its own
 * height and moves.
 */
#include <math.h>

#include "relief_internal.h"

#define SHADOW 14.0f /* world pixels each way, on the water */

void _pc_draw_squares(PC_GRAPHICS *g, const PC_TEXTURE *texture,
                      const CELL *cell, uint64_t squares, float scale,
                      float off, float lap, PC_COLOR color)
{
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    const float border = (float)PC_CHUNK_BORDER / PC_CHUNK_IMAGE;
    const float size = 1.0f - 2.0f * border;
    /* The CPU renderer leaves out a picture that is too large on screen. */
    const int parts = _pc_count_parts(texture, PC_CHUNK_PIXELS * scale);
    const int most = parts < PC_SEA_SQUARES ? PC_SEA_SQUARES / parts : 1;
    int x, y;

    for (y = 0; squares != 0 && y < PC_SEA_SQUARES; y++) {
        for (x = 0; x < PC_SEA_SQUARES; x++) {
            PC_VERTEX vertices[4];
            int to = x, i;

            while (to < PC_SEA_SQUARES && to - x < most &&
                   (squares >> (y * PC_SEA_SQUARES + to) & 1) != 0) {
                to++;
            }
            if (to == x) {
                continue;
            }
            for (i = 0; i < 4; i++) {
                const bool right = i == 1 || i == 2, bottom = i >= 2;
                const float across = (float)(right ? to : x) / PC_SEA_SQUARES +
                                     (right ? lap : -lap) / PC_CHUNK_PIXELS;
                const float down = (float)(y + bottom) / PC_SEA_SQUARES +
                                   (bottom ? lap : -lap) / PC_CHUNK_PIXELS;

                vertices[i].x = cell->x + off + across * PC_CHUNK_PIXELS;
                vertices[i].y = cell->y + off + down * PC_CHUNK_PIXELS;
                vertices[i].u = border + across * size;
                vertices[i].v = border + down * size;
                vertices[i].color = color;
            }
            pc_draw_geometry(g, texture, vertices, 4, indices, 6);
            x = to - 1;
        }
    }
}

void _pc_draw_deck(PC_GRAPHICS *g, const PC_GROUND_PICTURE *ground,
                   int column, int row, const CELL *cell, float scale,
                   bool shadow)
{
    static const PC_COLOR white = {255, 255, 255, 255},
                          shade = {0, 0, 0, 97}; /* leaves _PC_SHADE */
    /*
     * The CPU renderer leaves pixels out between squares that are turned: they
     * overlap by half a screen pixel, or the texture's border if that is less.
     */
    const float border = PC_CHUNK_BORDER / PC_TEXELS_PER_PIXEL;
    const float lap = shadow ? 0.0f : fminf(0.5f / scale, border);
    const int slot = pc_get_ground_slot(&ground->cache, column, row);

    if (slot >= 0 && ground->decks[slot] != NULL) {
        _pc_draw_squares(g, ground->decks[slot], cell,
                         ground->deck_squares[slot], scale,
                         shadow ? SHADOW : 0.0f, lap, shadow ? shade : white);
    }
}
