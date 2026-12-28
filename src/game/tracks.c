/* The rings of the scene's effects, and what is at an age. */
#include <string.h>

#include "tracks_internal.h"

#define DRAG 5.0f /* of a puff, 1/s, unless said */

void pc_init_tracks(PC_TRACKS *t)
{
    memset(t, 0, sizeof(*t));
    t->random = 1;
}

float _pc_get_tracks_random(PC_TRACKS *t)
{
    t->random = t->random * 1664525u + 1013904223u;
    return (float)(t->random >> 16) / 32767.5f - 1.0f;
}

bool _pc_is_wet(const PC_WORLD *w, float x, float y, bool below)
{
    const PC_TERRAIN_TYPE terrain = pc_get_world_terrain(w, x, y, below);

    return terrain == PC_TERRAIN_WATER || terrain == PC_TERRAIN_SEA;
}

void _pc_place(const PC_CRAFT *c, float x, float y, PC_VEC2 out)
{
    out[0] = c->at[0] + c->axis[0] * x - c->axis[1] * y;
    out[1] = c->at[1] + c->axis[1] * x + c->axis[0] * y;
}

PC_SPRAY_PUFF *_pc_add_spray(PC_TRACKS *t, const PC_WORLD *w,
                             PC_SPRAY_ROW row, float x, float y, float vx,
                             float vy, float from, float to, float life)
{
    PC_SPRAY_PUFF *p = &t->puffs[t->next_puff];
    float along;

    t->next_puff = (t->next_puff + 1) % PC_MAX_SPRAY;
    memset(p, 0, sizeof(*p));
    p->at[0] = x;
    p->at[1] = y;
    p->velocity[0] = vx;
    p->velocity[1] = vy;
    p->from = from;
    p->to = to;
    p->life = life;
    p->drag = DRAG;
    p->z = pc_get_world_height(w, x, y, pc_is_player_low(w, &w->players[0]));
    p->top = pc_find_ramp(&w->heights, x, y, &along) != NULL;
    p->born = t->step;
    p->row = (uint8_t)row;
    return p;
}

bool pc_get_spray_puff(const PC_TRACKS *t, int index, float alpha, PC_VEC2 at,
                       float *size, int *column)
{
    const PC_SPRAY_PUFF *p = &t->puffs[index];
    const float age = ((float)(t->step - p->born) - (1.0f - alpha)) *
                      _PC_STEP_S;
    float k, u, left;

    if (age < 0.0f || age >= p->life) {
        return false;
    }
    k = (1.0f - expf(-p->drag * age)) / p->drag;
    u = p->shown + (1.0f - p->shown) * age / p->life;
    left = 1.0f - u;
    at[0] = p->at[0] + p->velocity[0] * k;
    at[1] = p->at[1] + p->velocity[1] * k;
    *size = _pc_mix(p->from, p->to, 1.0f - left * left);
    *column = (int)(u * PC_SPRAY_COLUMNS);
    if (*column > PC_SPRAY_COLUMNS - 1) {
        *column = PC_SPRAY_COLUMNS - 1;
    }
    return true;
}

/* Foam does not climb ashore: an eighth of the puffs looks in each step. */
static void keep_foam_wet(PC_TRACKS *t, const PC_WORLD *w)
{
    const int corner = (int)(t->step >> 3) & 3;
    int i;

    for (i = (int)(t->step % 8); i < PC_MAX_SPRAY; i += 8) {
        PC_SPRAY_PUFF *p = &t->puffs[i];
        PC_VEC2 at;
        float size, k;
        int column;

        if (p->row < PC_SPRAY_CHURN || p->row > PC_SPRAY_SILT || p->ashore ||
            !pc_get_spray_puff(t, i, 1.0f, at, &size, &column)) {
            continue;
        }
        k = 0.3f * size;
        if (!_pc_is_wet(w, at[0], at[1], true) ||
            !_pc_is_wet(w, at[0] + (corner & 1 ? k : -k),
                        at[1] + (corner & 2 ? k : -k), true)) {
            const uint32_t old = (uint32_t)(0.75f * p->life / _PC_STEP_S);

            if (t->step - p->born < old) {
                p->born = t->step - old; /* wraps as the step does */
            }
            p->ashore = true;
        }
    }
}

void pc_step_tracks(PC_TRACKS *t, const PC_WORLD *w, const PC_LEVEL *level,
                    const PC_ROAD_NETWORK *network, const PC_CONTROLS *input)
{
    t->step++;
    keep_foam_wet(t, w);
    _pc_keep_waves_wet(t, w);
    _pc_step_sinking(t, w);
    _pc_step_vehicles(t, w, level, network, input);
    _pc_step_boat_wakes(t, w, level, network);
}
