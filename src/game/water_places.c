/* Where the water's sprites live: looked for in the level, a chunk at a time. */
#include <math.h>

#include "level_internal.h"
#include "pc/water.h"

#define GLINT_GRID 24.0f /* a place in each square */
#define LAP_GRID 48.0f   /* a lap for each square that the coast crosses */
#define CLOT 7.0f        /* px between two of a lap */
#define STRAYS 14.0f     /* px that a lake's edge does within a lap */
#define EDGE 10.0f       /* px a lake's glint keeps from its edge */

static uint32_t hash(int x, int y, uint32_t salt)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + salt;

    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

/* Open to the sky, and water. */
static bool is_bare(const PC_SPOT *s)
{
    return !s->bridge && !s->shadow && s->surface != PC_SURFACE_PLANKS &&
           (s->terrain == PC_TERRAIN_WATER || s->terrain == PC_TERRAIN_SEA);
}

static void add(PC_WATER_CHUNK *out, float x, float y, float nx, float ny,
                uint32_t h, PC_WATER_KIND kind, int clot)
{
    if (out->count < PC_WATER_PLACES) {
        out->places[out->count++] = (PC_WATER_PLACE){
            x, y, nx, ny, h, (uint8_t)kind, (uint8_t)clot};
    }
}

typedef struct FIELD {
    const PC_LEVEL *level;
    const PC_ROAD_NETWORK *network;
} FIELD;

static void look(const FIELD *f, PC_SPOT *s, float x, float y)
{
    pc_get_level_spot(s, f->level, f->network, x, y);
}

static void pick_glint(PC_WATER_CHUNK *out, const FIELD *f, float x, float y,
                       uint32_t h)
{
    PC_SPOT s, near;
    int i;

    look(f, &s, x, y);
    if (!is_bare(&s) || s.terrain != PC_TERRAIN_WATER) {
        return;
    }
    if (s.surface != PC_SURFACE_WATER) { /* the shallows of the sea */
        if (s.shore < -16.0f && s.shore > -56.0f) {
            add(out, x, y, 0.0f, 0.0f, h, PC_GLINT_SHALLOW, 0);
        }
        return;
    }
    if ((h >> 3) % 10 >= 3) {
        return;
    }
    for (i = 0; i < 4; i++) {
        look(f, &near, x + (i == 0 ? EDGE : i == 1 ? -EDGE : 0.0f),
             y + (i == 2 ? EDGE : i == 3 ? -EDGE : 0.0f));
        if (near.surface != PC_SURFACE_WATER ||
            near.terrain != PC_TERRAIN_WATER) {
            return;
        }
    }
    add(out, x, y, 0.0f, 0.0f, h, PC_GLINT_LAKE, 0);
}

/* Moves the point to the waterline; n gets the way to the land. */
static bool find_coast(const FIELD *f, float *x, float *y, float *nx,
                       float *ny, PC_SPOT *s)
{
    int i;

    for (i = 0; i < 3; i++) {
        PC_SPOT e, w, so, no;
        float gx, gy, length;

        look(f, s, *x, *y);
        look(f, &e, *x + 4.0f, *y);
        look(f, &w, *x - 4.0f, *y);
        look(f, &so, *x, *y + 4.0f);
        look(f, &no, *x, *y - 4.0f);
        gx = e.shore - w.shore;
        gy = so.shore - no.shore;
        length = hypotf(gx, gy);
        if (fabsf(s->shore) > 80.0f || length < 1.0f || length > 40.0f) {
            return false;
        }
        *nx = gx / length;
        *ny = gy / length;
        *x -= *nx * s->shore;
        *y -= *ny * s->shore;
    }
    look(f, s, *x, *y);
    return fabsf(s->shore) < 4.0f;
}

static void pick_lap(PC_WATER_CHUNK *out, const FIELD *f, int column, int row)
{
    float x = ((float)column + 0.5f) * LAP_GRID;
    float y = ((float)row + 0.5f) * LAP_GRID;
    const uint32_t h = hash(column, row, 77u);
    float nx, ny;
    PC_SPOT s;
    int i;

    look(f, &s, x, y);
    if (fabsf(s.shore) > 34.0f || !find_coast(f, &x, &y, &nx, &ny, &s) ||
        floorf(x / LAP_GRID) != (float)column ||
        floorf(y / LAP_GRID) != (float)row) {
        return; /* no coast, or another square's */
    }
    for (i = 0; i < 7; i++) {
        float qx = x - ny * CLOT * (float)(i - 3);
        float qy = y + nx * CLOT * (float)(i - 3);
        PC_SPOT at, sea;

        look(f, &at, qx, qy);
        if (fabsf(at.shore) > 20.0f) {
            continue;
        }
        qx -= nx * at.shore;
        qy -= ny * at.shore;
        look(f, &sea, qx - nx * 8.0f, qy - ny * 8.0f);
        if (is_bare(&sea)) {
            add(out, qx, qy, nx, ny, h,
                sea.seawall ? PC_LAP_WALL : PC_LAP_BEACH, i);
        }
    }
}

/* The same by a lake, where the land's edge is all there is to go by. */
static void pick_lake_lap(PC_WATER_CHUNK *out, const FIELD *f, int column,
                          int row)
{
    PC_VEC2 at = {((float)column + 0.5f) * LAP_GRID,
                  ((float)row + 0.5f) * LAP_GRID};
    const uint32_t h = hash(column, row, 78u);
    PC_VEC2 land;
    int i;

    if (!_pc_find_bank(f->level, f->network, at, land, 34.0f) ||
        floorf(at[0] / LAP_GRID) != (float)column ||
        floorf(at[1] / LAP_GRID) != (float)row) {
        return;
    }
    for (i = 0; i < 7; i++) {
        const float along = CLOT * (float)(i - 3);
        PC_VEC2 q = {at[0] - land[1] * along - land[0] * STRAYS,
                     at[1] + land[0] * along - land[1] * STRAYS};
        PC_SPOT lake, bank;

        look(f, &lake, q[0], q[1]);
        if (!_pc_is_lake(&lake) ||
            !_pc_cross_bank(f->level, f->network, q, land, 2.0f * STRAYS)) {
            continue;
        }
        look(f, &lake, q[0] - land[0] * 8.0f, q[1] - land[1] * 8.0f);
        look(f, &bank, q[0] + land[0] * 2.0f, q[1] + land[1] * 2.0f);
        if (_pc_is_lake(&lake) && is_bare(&lake) && !bank.bridge &&
            bank.surface != PC_SURFACE_PLANKS) {
            add(out, q[0], q[1], land[0], land[1], h, PC_LAP_LAKE, i);
        }
    }
}

void pc_pick_water(PC_WATER_CHUNK *out, const PC_LEVEL *level,
                   const PC_ROAD_NETWORK *network, float left, float top,
                   float side)
{
    const FIELD f = {level, network};
    const bool lake = _pc_has_lake(level, network);
    int column, row;

    out->count = 0;
    for (row = (int)ceilf(top / LAP_GRID);
         (float)row * LAP_GRID < top + side; row++) {
        for (column = (int)ceilf(left / LAP_GRID);
             (float)column * LAP_GRID < left + side; column++) {
            pick_lap(out, &f, column, row);
            if (lake) {
                pick_lake_lap(out, &f, column, row);
            }
        }
    }
    for (row = (int)ceilf(top / GLINT_GRID);
         (float)row * GLINT_GRID < top + side; row++) {
        for (column = (int)ceilf(left / GLINT_GRID);
             (float)column * GLINT_GRID < left + side; column++) {
            const uint32_t h = hash(column, row, 5u);

            pick_glint(out, &f,
                       ((float)column + (float)(h % 97) / 97.0f) * GLINT_GRID,
                       ((float)row + (float)((h >> 8) % 97) / 97.0f) *
                           GLINT_GRID,
                       h);
        }
    }
}
