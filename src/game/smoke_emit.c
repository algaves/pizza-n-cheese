/* When and how a puff is born. */
#include "pc/smoke.h"

#include <math.h>

#include "pc/timestep.h"

#define STEP ((float)(PC_STEP_MS / 1000.0))

/* The tuning. Widths are in world pixels, periods in steps. */
#define EXHAUST_LIFE 1.0f
#define EXHAUST_FROM 6.0f
#define EXHAUST_TO 20.0f
#define EXHAUST_IDLE 12.0f /* the period; EXHAUST_FULL at full throttle */
#define EXHAUST_FULL 6.0f
#define EXHAUST_PUSH 45.0f  /* pixels/s, backwards */
#define EXHAUST_GONE 120.0f /* pixels/s of the vehicle */
#define EXHAUST_SPREAD 5.0f /* pixels/s */

#define ENGINE_CARRIED 0.3f  /* of the vehicle's velocity */
#define ENGINE_SPREAD 16.0f  /* pixels/s */
/* pixels/s, the same for all: else a standing car hides under its own smoke. */
#define ENGINE_DRIFT_X 24.0f
#define ENGINE_DRIFT_Y -30.0f
#define ENGINE_SPACING 8.0f  /* pixels between puffs, at most */
#define ENGINE_FAST 270.0f   /* pixels/s: here a puff lives half as long */
#define THICK_WHITE -0.2f /* of -1 to 1: two in five of the thick are white */

static const struct {
    int period;
    float life, from, to;
} engine_smoke[PC_SMOKE_TONES] = {
    [PC_SMOKE_THIN] = {16, 1.2f, 7.0f, 24.0f},
    [PC_SMOKE_THICK] = {10, 1.6f, 9.0f, 32.0f},
    [PC_SMOKE_BLACK] = {10, 1.6f, 9.0f, 32.0f},
};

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

void pc_emit_engine_smoke(PC_SMOKE *s, int source, const PC_WORLD_VEHICLE *v)
{
    const PC_FLEET_VEHICLE *size = &pc_fleet[v->kind];
    const float engine = v->damage->engine;
    const float speed = hypotf(v->velocity[0], v->velocity[1]);
    const PC_SMOKE_TONE tone = engine >= PC_BLACK_SMOKE_FROM ? PC_SMOKE_BLACK
                               : engine >= PC_THICK_SMOKE_FROM
                                   ? PC_SMOKE_THICK
                                   : PC_SMOKE_THIN;
    int period = engine_smoke[tone].period;
    PC_PUFF *puff;

    if (speed * STEP * (float)period > ENGINE_SPACING) {
        period = (int)fmaxf(ENGINE_SPACING / (speed * STEP), 1.0f);
    }
    if (engine < PC_THIN_SMOKE_FROM || !is_due(s, source, period)) {
        return;
    }
    /* The middle of the front zone. */
    puff = add_puff(s, v->shape, (size->cut + size->length / 2.0f) / 2.0f,
                    0.0f, tone);
    puff->velocity[0] = ENGINE_CARRIED * v->velocity[0] + ENGINE_DRIFT_X +
                        ENGINE_SPREAD * get_random(s);
    puff->velocity[1] = ENGINE_CARRIED * v->velocity[1] + ENGINE_DRIFT_Y +
                        ENGINE_SPREAD * get_random(s);
    /* Dark grey alone is the asphalt's own colour. */
    if (tone == PC_SMOKE_THICK && get_random(s) < THICK_WHITE) {
        puff->tone = PC_SMOKE_THIN;
    }
    puff->from = engine_smoke[tone].from;
    puff->to = engine_smoke[tone].to;
    puff->life = engine_smoke[tone].life *
                 (1.0f - 0.5f * fminf(speed / ENGINE_FAST, 1.0f));
}
