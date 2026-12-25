/* The puffs' ring: when one is born, and where it is at an age. */
#include "pc/smoke.h"

#include <math.h>

#include "pc/timestep.h"

#define STEP ((float)(PC_STEP_MS / 1000.0))
#define DRAG 3.0f /* 1/s: how fast the air stops a puff */

/* The tuning. Widths are in world pixels, periods in steps. */
#define EXHAUST_LIFE 1.0f
#define EXHAUST_FROM 6.0f
#define EXHAUST_TO 20.0f
#define EXHAUST_IDLE 12.0f /* the period; EXHAUST_FULL at full throttle */
#define EXHAUST_FULL 6.0f
#define EXHAUST_PUSH 45.0f  /* pixels/s, backwards */
#define EXHAUST_GONE 120.0f /* pixels/s of the vehicle */
#define EXHAUST_SPREAD 5.0f /* pixels/s */

void pc_init_smoke(PC_SMOKE *s)
{
    const PC_SMOKE empty = {0};

    *s = empty;
    s->random = 1;
}

void pc_step_smoke(PC_SMOKE *s)
{
    int i;

    s->step++;
    for (i = 0; i < PC_MAX_PUFFS; i++) {
        s->puffs[i].age += STEP;
    }
}

/* -1 to 1. */
static float get_random(PC_SMOKE *s)
{
    s->random = s->random * 1664525u + 1013904223u;
    return (float)(s->random >> 16) / 32767.5f - 1.0f;
}

static bool is_due(const PC_SMOKE *s, int source, int period)
{
    return (s->step + (uint32_t)source * 5u) % (uint32_t)period == 0;
}

/* A new puff at (x, y) of the vehicle's frame, not moving yet. */
static PC_PUFF *add_puff(PC_SMOKE *s, const PC_POLYGON *shape, float x,
                         float y, PC_SMOKE_TONE tone)
{
    const float angle = shape->angle * 3.14159265358979323846f / 180.0f;
    const PC_PUFF none = {0};
    PC_PUFF *puff = &s->puffs[s->next];

    s->next = (s->next + 1) % PC_MAX_PUFFS;
    *puff = none;
    puff->origin[0] = shape->center[0] + cosf(angle) * x - sinf(angle) * y;
    puff->origin[1] = shape->center[1] + sinf(angle) * x + cosf(angle) * y;
    puff->tone = (uint8_t)tone;

    return puff;
}

void pc_emit_exhaust(PC_SMOKE *s, int source, const PC_WORLD_VEHICLE *v)
{
    const PC_FLEET_VEHICLE *size = &pc_fleet[v->kind];
    const float angle = v->shape->angle * 3.14159265358979323846f / 180.0f;
    const float speed = hypotf(v->velocity[0], v->velocity[1]);
    const float forward =
        cosf(angle) * v->velocity[0] + sinf(angle) * v->velocity[1];
    /* Braking is not work for the engine; pulling away in reverse is. */
    const float work = v->throttle * forward < 0.0f ? 0.0f
                                                    : fabsf(v->throttle);
    const float period = EXHAUST_IDLE - (EXHAUST_IDLE - EXHAUST_FULL) * work;
    PC_PUFF *puff;

    if (speed >= EXHAUST_GONE || !is_due(s, source, (int)(period + 0.5f))) {
        return;
    }
    puff = add_puff(s, v->shape, -size->length / 2.0f, size->width / 4.0f,
                    PC_SMOKE_EXHAUST);
    puff->velocity[0] = -EXHAUST_PUSH * cosf(angle) +
                        EXHAUST_SPREAD * get_random(s);
    puff->velocity[1] = -EXHAUST_PUSH * sinf(angle) +
                        EXHAUST_SPREAD * get_random(s);
    puff->from = EXHAUST_FROM;
    puff->to = EXHAUST_TO;
    puff->life = EXHAUST_LIFE;
    /* Already faded: it thins out with speed instead of stopping at once. */
    puff->born = puff->age = EXHAUST_LIFE * (speed / EXHAUST_GONE) *
                             (speed / EXHAUST_GONE);
}

bool pc_get_puff(const PC_SMOKE *s, int index, float alpha, PC_VEC2 at,
                 float *size, int *column)
{
    const PC_PUFF *puff = &s->puffs[index];
    const float age = puff->age - (1.0f - alpha) * STEP;
    float carried;

    /* Before its birth it was not there yet. */
    if (age < puff->born || age >= puff->life) {
        return false;
    }
    carried = (1.0f - expf(-DRAG * (age - puff->born))) / DRAG;
    at[0] = puff->origin[0] + puff->velocity[0] * carried;
    at[1] = puff->origin[1] + puff->velocity[1] * carried;
    *size = puff->from + (puff->to - puff->from) * age / puff->life;
    *column = (int)(age / puff->life * PC_SMOKE_COLUMNS);
    *column = *column < PC_SMOKE_COLUMNS ? *column : PC_SMOKE_COLUMNS - 1;

    return true;
}
