/*
 * What vehicles leave behind and throw up (docs/plans/tracks.md), and how one
 * goes down in the sea. Only a picture: it reads the world after each step and
 * changes nothing in it. No SDL.
 */
#ifndef PC_TRACKS_H
#define PC_TRACKS_H

#include <stdbool.h>
#include <stdint.h>

#include "pc/types.h"
#include "pc/world.h"

#define PC_MAX_SPRAY 256 /* puffs, in a ring */
#define PC_SPRAY_COLUMNS 12 /* ages, across spray.png */
#define PC_SPRAY_ROWS 16

/* The rows of spray.png. */
typedef enum PC_SPRAY_ROW {
    PC_SPRAY_SAND,
    PC_SPRAY_EARTH,
    PC_SPRAY_GRASS,
    PC_SPRAY_STONES,
    PC_SPRAY_DUST,
    PC_SPRAY_SMOKE,
    PC_SPRAY_POWDER,
    PC_SPRAY_SPLASH,
    PC_SPRAY_CHURN,
    PC_SPRAY_CHURN_2,
    PC_SPRAY_RING,
    PC_SPRAY_FROTH,
    PC_SPRAY_BUBBLES,
    PC_SPRAY_SILT,
    PC_SPRAY_DROPS,
    PC_SPRAY_BOX
} PC_SPRAY_ROW;

typedef struct PC_SPRAY_PUFF {
    PC_VEC2 at, velocity; /* px, px/s, at birth */
    float from, to;       /* px wide */
    float life, drag;     /* s (0: none), 1/s */
    float shown;          /* how old it looks at birth, 0 to 1 */
    float angle;          /* radians; 0 stays upright on the screen */
    float z;              /* the height it was born at, see pc/heights.h */
    uint32_t born;        /* the step */
    uint8_t row;          /* PC_SPRAY_ROW */
    bool over;            /* drawn over the vehicles */
    bool ashore;          /* foam that was found on land */
} PC_SPRAY_PUFF;

/* A vehicle's way down, as the picture counts it. */
typedef struct PC_SINKING {
    int count;      /* steps: up in the sea, 6 times as fast down out of it */
    bool shut, boxed; /* the water has closed; the box is up */
    PC_VEC2 last;   /* where it was, to tell that it was put elsewhere */
} PC_SINKING;

/* Index 0 is the player's, 1 + i the traffic's i. */
#define PC_MAX_SINKING (1 + PC_MAX_TRAFFIC)

/* What is told of a vehicle to what it throws up. */
typedef struct PC_CRAFT {
    PC_VEC2 at, axis; /* its middle, and a unit vector to its nose */
    float f, r;       /* m/s, forward and to the right */
    float length, width; /* px */
} PC_CRAFT;

typedef struct PC_TRACKS {
    uint32_t step, random;
    PC_SPRAY_PUFF puffs[PC_MAX_SPRAY]; /* a ring: a new one replaces the oldest */
    int next_puff;
    PC_SINKING sinking[PC_MAX_SINKING];
} PC_TRACKS;

void pc_init_tracks(PC_TRACKS *t);
/* After each step of the world, which it only reads. */
void pc_step_tracks(PC_TRACKS *t, const PC_WORLD *w);

/*
 * The place, width and atlas column of puffs[index] at alpha between the last
 * two steps. False if there is nothing to draw.
 */
bool pc_get_spray_puff(const PC_TRACKS *t, int index, float alpha, PC_VEC2 at,
                       float *size, int *column);

/* How far down it is: 0 afloat or ashore, 1 when the game takes it away. */
float pc_get_sink_progress(const PC_SINKING *s);

#define PC_SINK_GONE 0.84f /* from here the vehicle is not drawn */
#define PC_SINK_CUTS 5     /* from the tail to the nose */

/* A cut across a sinking vehicle's picture. */
typedef struct PC_SINK_CUT {
    float along;    /* in its picture, -0.5 (tail) to 0.5 (nose) */
    float x, width; /* where it is drawn, and how wide: shares of the whole */
    float red, green, blue, alpha; /* 0 to 1 */
} PC_SINK_CUT;

/* The cut'th of them at progress p. */
void pc_get_sink_cut(float p, int cut, PC_SINK_CUT *out);
/* 0 above the water to 1 under it, at along (-0.5 tail, 0.5 nose). */
float pc_get_sink_dip(float p, float along);

#endif
