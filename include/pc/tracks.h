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
#define PC_MAX_MARKS 1024 /* pieces of track, in a ring */
#define PC_PIECE 12.0f    /* px, the length of one */
#define PC_TRACK_COLUMNS 4 /* across tracks.png */
#define PC_TRACK_ROWS 16
#define PC_WET_FOR 270.0f   /* px of hard ground that a wet tyre marks */
#define PC_DIRTY_FOR 180.0f /* and a dirty one */
#define PC_MAX_WAVES 192    /* pieces of bow wave, in a ring */
#define PC_WAVE_PIECE 14.0f /* px, the length of one */
#define PC_OUTLINE 16       /* points around what sails */

/* The rows of tracks.png. */
typedef enum PC_TRACK_ROW {
    PC_TRACK_RUBBER,
    PC_TRACK_SAND,
    PC_TRACK_SAND_DEEP,
    PC_TRACK_GRASS,
    PC_TRACK_TORN,
    PC_TRACK_DIRT,
    PC_TRACK_MUD,
    PC_TRACK_GRAVEL,
    PC_TRACK_ICE,
    PC_TRACK_WET,
    PC_TRACK_DIRTY,
    PC_TRACK_FOAM,
    PC_TRACK_RIPPLE
} PC_TRACK_ROW;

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
    bool top;             /* on a ramp: drawn with the land, though below */
    bool ashore;          /* foam that was found on land */
} PC_SPRAY_PUFF;

/* A piece of track, between the ends at[0] and at[1]. */
typedef struct PC_MARK {
    PC_VEC2 at[2], side[2];    /* its ends, and a unit vector across each */
    float width[2], strength[2]; /* 1 is 8 px wide; 0 to 1 */
    float z[2];
    uint32_t born;             /* the step */
    float life;                /* s; 0: none */
    uint8_t row, column;
    bool joined, top;          /* begun where another ended; on a ramp */
} PC_MARK;

typedef struct PC_WHEEL {
    uint32_t open;  /* the piece being laid: its number from 1, or 0 */
    PC_VEC2 last;
    float moved;    /* px since a piece began */
    float wet, dirty; /* px of road left to mark */
    uint8_t ground; /* what is under it, found once a piece */
    uint8_t column;
    bool placed;    /* last is known */
} PC_WHEEL;

/* A vehicle's memory: the front wheels are 0 and 1, the left ones even. */
typedef struct PC_WHEELS {
    PC_WHEEL wheel[4];
    float due, dust; /* puffs not yet thrown */
    int side, rings; /* which throws next; steps to the next ring */
    int vehicle;     /* of the traffic, + 1; 0: nobody's */
    bool wet;        /* its middle was over water */
} PC_WHEELS;

/* Those that leave tracks: the player, and two of the traffic. */
#define PC_MAX_TRACKED 3

/* A strip to draw: from end 0 to end 1, side a unit vector across each. */
typedef struct PC_QUAD {
    PC_VEC2 at[2], side[2];
    float width[2], strength[2]; /* px, and 0 to 1 */
    float z[2];
    int row, column; /* of tracks.png */
    bool top;        /* on a ramp */
} PC_QUAD;

/* A hull as its wake sees it: px along from the middle, and across. */
typedef struct PC_HULL {
    float stem, stern, propeller, beam;
    float shoulder_x, shoulder_y; /* where it is widest */
    float nose;                   /* half the width of its front */
    bool van; /* foam along its sides from walking pace */
} PC_HULL;

/* The delivery vans', under the water power-up. */
extern const PC_HULL pc_van_hull;

/* The boats', by PC_BOAT_KIND. */
extern const PC_HULL pc_boat_hulls[PC_BOAT_KINDS];

/* A point of a bow wave: it drifts from where it was born. */
typedef struct PC_WAVE_POINT {
    PC_VEC2 at, velocity; /* px, px/s */
    uint32_t born;
    float strength;
} PC_WAVE_POINT;

typedef struct PC_WAVE {
    PC_WAVE_POINT ends[2]; /* the older first */
    float from, to, life;  /* px wide, s; life 0: none */
    float z;
    int8_t side; /* -1 left, 1 right */
    uint8_t row, column;
    bool top, ashore;
} PC_WAVE;

/* What a boat remembers. */
typedef struct PC_WAKE {
    PC_WAVE_POINT last[2];
    bool begun[2];
    float moved[2];       /* px since a point, each side */
    float churned, spray; /* px since a churn; splashes not yet thrown */
    uint8_t column[2];
    bool side, flip, lake;
} PC_WAKE;

/* The boats that leave a wake at once: the nearest that sail. */
#define PC_WAKED_BOATS 2

typedef struct PC_BOAT_WAKE {
    PC_WAKE wake;
    int boat; /* of PC_WORLD.boats, + 1; 0: nobody's */
} PC_BOAT_WAKE;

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
    float yaw;        /* rad/s, to the right */
    float length, width; /* px */
} PC_CRAFT;

typedef struct PC_TRACKS {
    uint32_t step, random;
    PC_SPRAY_PUFF puffs[PC_MAX_SPRAY]; /* a ring: a new one replaces the oldest */
    int next_puff;
    PC_SINKING sinking[PC_MAX_SINKING];
    PC_MARK marks[PC_MAX_MARKS];
    uint32_t mark_count; /* laid in all: the ring's next is it, modulo */
    PC_WHEELS wheels[PC_MAX_TRACKED];
    PC_WAVE waves[PC_MAX_WAVES];
    uint32_t wave_count;
    PC_WAKE wake; /* the player's, while it sails, */
    int aboard;   /* and PC_WORLD.boats.aboard, that it is of */
    PC_BOAT_WAKE boats[PC_WAKED_BOATS];
} PC_TRACKS;

void pc_init_tracks(PC_TRACKS *t);
/*
 * After each step of the world, which it only reads. level and network are
 * what the world was made of; input is what the step was given.
 */
void pc_step_tracks(PC_TRACKS *t, const PC_WORLD *w, const PC_LEVEL *level,
                    const PC_ROAD_NETWORK *network, const PC_CONTROLS *input);

/*
 * The place, width and atlas column of puffs[index] at alpha between the last
 * two steps. False if there is nothing to draw.
 */
bool pc_get_spray_puff(const PC_TRACKS *t, int index, float alpha, PC_VEC2 at,
                       float *size, int *column);

/*
 * One step of a boat's wake: bow waves, the propeller's and its spray. It must
 * be over water.
 */
void pc_step_wake(PC_TRACKS *t, const PC_WORLD *w, const PC_LEVEL *level,
                  const PC_ROAD_NETWORK *network, const PC_CRAFT *c,
                  const PC_HULL *hull, float throttle);

/* waves[index] as drawn now; false if it is over. */
bool pc_get_wave(const PC_TRACKS *t, int index, PC_QUAD *out);

/*
 * The line of foam where a hull meets the water, PC_OUTLINE pieces, and
 * how much of its outline is over water, 0 to 1. No memory.
 */
float pc_get_collar(const PC_WORLD *w, const PC_HULL *hull, const PC_CRAFT *c,
                    uint32_t step, PC_QUAD out[PC_OUTLINE]);

/* The two outlines that spread from one that stands, 2 * PC_OUTLINE. */
void pc_get_ripples(const PC_HULL *hull, const PC_CRAFT *c, uint32_t step,
                    PC_QUAD out[2 * PC_OUTLINE]);

/* A boat of the world as the water sees it. */
void pc_get_boat_craft(const PC_BOAT *b, PC_CRAFT *c);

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
