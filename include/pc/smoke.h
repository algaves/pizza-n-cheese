/*
 * Puffs of smoke. Only a picture: nothing in the world depends on them, so
 * they are kept outside PC_WORLD. No SDL.
 */
#ifndef PC_SMOKE_H
#define PC_SMOKE_H

#include <stdbool.h>
#include <stdint.h>

#include "pc/types.h"
#include "pc/world.h"

#define PC_MAX_PUFFS 128
#define PC_SMOKE_COLUMNS 16 /* ages, across the atlas */

/* The atlas's rows (assets/sprites/smoke.png). */
typedef enum PC_SMOKE_TONE {
    PC_SMOKE_EXHAUST,
    PC_SMOKE_THIN,
    PC_SMOKE_THICK,
    PC_SMOKE_BLACK,
    PC_SMOKE_TONES
} PC_SMOKE_TONE;

typedef struct PC_PUFF {
    PC_VEC2 origin, velocity; /* where and how it was born; pixels, pixels/s */
    float born, age, life;    /* s; born is its first age, life 0 is no puff */
    float from, to;           /* pixels wide at age 0 and at the end */
    uint8_t tone;             /* PC_SMOKE_TONE */
} PC_PUFF;

typedef struct PC_SMOKE {
    PC_PUFF puffs[PC_MAX_PUFFS]; /* a ring: a new one replaces the oldest */
    int next;
    uint32_t step, random;
} PC_SMOKE;

void pc_init_smoke(PC_SMOKE *s);
/* Ages the puffs by PC_STEP_MS. Emit after it, once per step. */
void pc_step_smoke(PC_SMOKE *s);

/*
 * Light puffs from the tail: a few when idling, more under throttle, none
 * from 120 pixels/s. source is a different number for each vehicle, so that
 * they do not puff in unison.
 */
void pc_emit_exhaust(PC_SMOKE *s, int source, const PC_WORLD_VEHICLE *v);
/* From the hood, as damaged as the engine is: see PC_THIN_SMOKE_FROM. */
void pc_emit_engine_smoke(PC_SMOKE *s, int source, const PC_WORLD_VEHICLE *v);

/*
 * The place, width and atlas column of puffs[index] between the last step
 * (alpha 1) and the one before (alpha 0). False if there is nothing to draw.
 */
bool pc_get_puff(const PC_SMOKE *s, int index, float alpha, PC_VEC2 at,
                 float *size, int *column);

#endif
