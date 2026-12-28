/*
 * Bridges and piers, over the water and the sand, and their shadow. The
 * ground's own picture is what is under them, so that it lies at its own
 * height and moves.
 */
#include <math.h>

#include "relief_internal.h"

#define SHADOW 14.0f /* world pixels each way, on the water */
#define OPEN 34.0f  /* from the player's hull: a clear span is thinnest, */
#define WHOLE 90.0f /* and whole again */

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

/* Where a clear span is seen through: all along the player's hull. */
typedef struct HOLE {
    PC_VEC2 at, way;
    float half;
} HOLE;

static HOLE find_hole(const PC_WORLD *w, const PC_POSE *player)
{
    const PC_PLAYER *p = &w->players[0];
    const float turn = player->angle * 3.14159265f / 180.0f;
    HOLE hole = {{player->position[0], player->position[1]},
                 {cosf(turn), sinf(turn)},
                 pc_fleet[p->car_damage.kind].length / 2.0f};

    if (pc_is_aboard(p)) {
        const PC_BOAT *b = &w->boats.items[p->aboard - 1];

        hole.half = pc_boats[b->kind].length / 2.0f;
    }
    return hole;
}

static float get_opacity(const HOLE *hole, float x, float y)
{
    const float dx = x - hole->at[0], dy = y - hole->at[1];
    const float along = dx * hole->way[0] + dy * hole->way[1];
    const float nearest = fmaxf(fminf(along, hole->half), -hole->half);
    const float away =
        hypotf(dx - nearest * hole->way[0], dy - nearest * hole->way[1]);

    return _PC_FADED + (1.0f - _PC_FADED) *
                           fminf(fmaxf((away - OPEN) / (WHOLE - OPEN), 0.0f),
                                 1.0f);
}

/* Draws the squares of a chunk that are thinner there, and returns them. */
static uint64_t draw_thin(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                          const PC_TEXTURE *texture, const CELL *cell,
                          uint64_t squares, const PC_POSE *player)
{
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    const float side = (float)PC_CHUNK_PIXELS / PC_SEA_SQUARES;
    const float border = (float)PC_CHUNK_BORDER / PC_CHUNK_IMAGE;
    const HOLE hole = find_hole(&scene->world, player);
    uint64_t thin = 0;
    int i, k;

    for (i = 0; i < PC_SEA_SQUARES * PC_SEA_SQUARES; i++) {
        const int column = i % PC_SEA_SQUARES, row = i / PC_SEA_SQUARES;
        const float x = cell->x + (float)column * side;
        const float y = cell->y + (float)row * side;
        PC_VERTEX v[4];
        float least = 1.0f;

        if ((squares >> i & 1) == 0 ||
            !pc_has_span(&scene->world.heights, x + side / 2.0f,
                         y + side / 2.0f)) {
            continue;
        }
        for (k = 0; k < 4; k++) {
            const int right = k == 1 || k == 2, down = k >= 2;
            float opacity;

            v[k].x = x + (float)right * side;
            v[k].y = y + (float)down * side;
            v[k].u = border + (float)(column + right) / PC_SEA_SQUARES *
                                  (1.0f - 2.0f * border);
            v[k].v = border + (float)(row + down) / PC_SEA_SQUARES *
                                  (1.0f - 2.0f * border);
            opacity = get_opacity(&hole, v[k].x, v[k].y);
            v[k].color = (PC_COLOR){255, 255, 255,
                                    (uint8_t)(opacity * 255.0f + 0.5f)};
            least = fminf(least, opacity);
        }
        if (least < 1.0f) {
            pc_draw_geometry(g, texture, v, 4, indices, 6);
            thin |= (uint64_t)1 << i;
        }
    }
    return thin;
}

void _pc_draw_deck(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, int column,
                   int row, const CELL *cell, float scale, bool shadow,
                   const PC_POSE *player)
{
    static const PC_COLOR white = {255, 255, 255, 255},
                          shade = {0, 0, 0, 97}; /* leaves _PC_SHADE */
    const PC_GROUND_PICTURE *ground = &scene->ground;
    /*
     * The CPU renderer leaves pixels out between squares that are turned: they
     * overlap by half a screen pixel, or the texture's border if that is less.
     */
    const float border = PC_CHUNK_BORDER / PC_TEXELS_PER_PIXEL;
    const float lap = shadow ? 0.0f : fminf(0.5f / scale, border);
    const int slot = pc_get_ground_slot(&ground->cache, column, row);
    uint64_t squares;

    if (slot < 0 || ground->decks[slot] == NULL) {
        return;
    }
    squares = ground->deck_squares[slot];
    if (!shadow && pc_is_player_low(&scene->world, &scene->world.players[0])) {
        squares &= ~draw_thin(g, scene, ground->decks[slot], cell, squares,
                              player);
    }
    _pc_draw_squares(g, ground->decks[slot], cell, squares, scale,
                     shadow ? SHADOW : 0.0f, lap, shadow ? shade : white);
}
