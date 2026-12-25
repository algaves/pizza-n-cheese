/* The puffs' ring: ageing them, and where one is at an age. */
#include "pc/smoke.h"

#include <math.h>

#include "pc/timestep.h"

#define STEP ((float)(PC_STEP_MS / 1000.0))
#define DRAG 3.0f /* 1/s: how fast the air stops a puff */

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
