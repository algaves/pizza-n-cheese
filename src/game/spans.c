/*
 * What is at a place on each of the two floors that a clear span makes: up on
 * its deck, and below, down on the water or the sand under it.
 */
#include <math.h>

#include "boat_internal.h"
#include "world_internal.h"

float pc_get_world_height(const PC_WORLD *w, float x, float y, bool below)
{
    return below ? pc_get_height_below(&w->heights, x, y)
                 : pc_get_height(&w->heights, x, y);
}

/* From the coast alone, between its cell's corners. */
static PC_TERRAIN_TYPE get_bare_terrain(const PC_HEIGHTS *h, float x, float y)
{
    const float u = (x - PC_HEIGHT_ORIGIN) / PC_HEIGHT_CELL;
    const float v = (y - PC_HEIGHT_ORIGIN) / PC_HEIGHT_CELL;
    const float fx = u - floorf(u), fy = v - floorf(v);
    PC_COAST c[4];
    float shore;

    pc_get_bare_cell(h, (int)floorf(u), (int)floorf(v), c);
    shore = (c[0].shore * (1.0f - fx) + c[1].shore * fx) * (1.0f - fy) +
            (c[3].shore * (1.0f - fx) + c[2].shore * fx) * fy;
    if (shore <= 0.0f) {
        return shore < -PC_SHALLOWS ? PC_TERRAIN_SEA : PC_TERRAIN_WATER;
    }
    return c[0].beach > 0.0f ? PC_TERRAIN_SAND : PC_TERRAIN_ASPHALT;
}

PC_TERRAIN_TYPE pc_get_world_terrain(const PC_WORLD *w, float x, float y,
                                     bool below)
{
    const PC_TERRAIN_MAP map = pc_get_world_map(w);
    const PC_TERRAIN_TYPE on_top = pc_get_terrain_at(&map, x, y);

    /* Beside the deck, in the same cell, the tile is right. */
    return below && pc_has_span(&w->heights, x, y) &&
                   on_top != PC_TERRAIN_WATER && on_top != PC_TERRAIN_SEA
               ? get_bare_terrain(&w->heights, x, y)
               : on_top;
}

bool pc_is_player_low(const PC_WORLD *w, const PC_PLAYER *p)
{
    return w->heights.drop > 0.0f &&
           p->car_z < -w->heights.drop / 2.0f;
}

bool pc_is_player_under_span(const PC_WORLD *w, const PC_PLAYER *player)
{
    const PC_POLYGON *p = &player->car.collider;
    bool under;
    int i;

    if (!pc_is_player_low(w, player)) {
        return false;
    }
    under = pc_has_span(&w->heights, p->center[0], p->center[1]);
    for (i = 0; i < p->count && !under; i++) {
        under = pc_has_span(&w->heights, p->x[i], p->y[i]);
    }
    return under;
}

bool _pc_is_above_player(const PC_WORLD *w, const PC_PLAYER *p,
                         const PC_VEC2 at)
{
    return pc_is_player_low(w, p) && pc_get_height(&w->heights, at[0], at[1]) >=
                                      -w->heights.drop / 2.0f;
}

int _pc_drop_contacts_above(const PC_WORLD *w, const _PC_SCRATCH *s,
                            PC_CONTACT *contacts, int count)
{
    int i, kept = 0;

    for (i = 0; i < count; i++) {
        const PC_CONTACT *k = &contacts[i];
        const int other = k->a == s->player ? k->b : k->a;

        if ((k->a != s->player && k->b != s->player) ||
            !_pc_is_above_player(w, &w->players[0],
                                 s->bodies[other].shape.center)) {
            contacts[kept++] = *k;
        }
    }
    return kept;
}
