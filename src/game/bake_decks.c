/* Which blocks and texels of the bake are of a deck: a bridge or a pier. */
#include "bake_internal.h"
#include "level_internal.h"

#define SAMPLES 4 /* in a texel: how much of it the deck covers */
/*
 * Inland of the sea and the sand, so that the deck covers the land's edge,
 * which is not drawn quite where the bake has it.
 */
#define INLAND 48.0f

bool pc_has_decks(const PC_ROAD_NETWORK *network)
{
    int i;

    for (i = 0; i < network->count; i++) {
        if (network->paths[i].bridge_count > 0) {
            return true;
        }
    }
    for (i = 0; i < network->cover_count; i++) {
        if (network->covers[i].surface == PC_SURFACE_PLANKS) {
            return true;
        }
    }
    return false;
}

_PC_DECK _pc_find_deck(const PC_LEVEL *level, const PC_ROAD_NETWORK *network,
                       const PC_SPOT corners[4], float places[4][2])
{
    bool low = false;
    int decks = 0, i;

    for (i = 0; i < 4; i++) {
        if (_pc_is_deck(&corners[i])) {
            PC_SPOT under;

            decks++;
            _pc_get_under(&under, level, network, places[i][0], places[i][1]);
            low = low || under.shore - under.beach < INLAND;
        }
    }
    return !low ? _PC_DECK_NONE : decks == 4 ? _PC_DECK_ALL : _PC_DECK_SOME;
}

uint8_t _pc_cover_deck(PC_SPOT *spot, const PC_LEVEL *level,
                       const PC_ROAD_NETWORK *network, float x, float y)
{
    const float step = 0.25f / PC_TEXELS_PER_PIXEL;
    int covered = 0, i;

    for (i = 0; i < SAMPLES; i++) {
        PC_SPOT at;

        pc_get_level_spot(&at, level, network, x + (i % 2 ? step : -step),
                          y + (i / 2 ? step : -step));
        if (_pc_is_deck(&at)) {
            covered++;
            if (!_pc_is_deck(spot)) {
                *spot = at;
            }
        }
    }
    /* Clear, but of the deck's colour, for what is drawn between texels. */
    for (i = 0; covered == 0 && i < SAMPLES; i++) {
        PC_SPOT at;

        pc_get_level_spot(&at, level, network,
                          x + (i % 2 ? 4.0f : -4.0f) * step,
                          y + (i / 2 ? 4.0f : -4.0f) * step);
        if (_pc_is_deck(&at)) {
            *spot = at;
            break;
        }
    }
    return (uint8_t)(covered * 255 / SAMPLES);
}
