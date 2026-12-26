/*
 * The character of the sounds: realistic, but rounder, warmer and a little
 * exaggerated. The models in engine.c, tyres.c and crash.c are those of real
 * things, and these numbers say how far the game's are from them: 1 and 0 dB
 * would change nothing.
 */
#ifndef CHARACTER_H
#define CHARACTER_H

typedef struct {
    /* engine */
    double revs;    /* it turns this much faster than the game says */
    double pipes;   /* length of every pipe */
    double rooms;   /* frequency of the muffler's and the intake's resonances */
    double muffler; /* its cut-off */
    double reflect; /* how much the pipes ring */
    double squash;  /* drive into the pipes: more is a buzz */
    double bass;    /* Hz under which the tail pipe sends out little */
    double uneven;  /* cylinders and cycles that differ */
    double mech_db, intake_db, block_db; /* added to the engine's own */
    /* tyres */
    double pitch;                   /* of the squeal */
    double wander;                  /* how far it strays */
    double spring_hz, spring_cents; /* a regular bounce of the pitch */
    double rubber_db;               /* noise of the squeal, added */
    double tyre_top;                /* Hz, low-pass of the squeal */
    double grain;                   /* frequency of stones, clods, drops */
    double bottom_db;               /* low rumble of the loose grounds, added */
    /* crashes */
    double tin;                         /* frequency of the sheet metal, */
    double modes, ring;                 /* how many tones, how long */
    double crunch_db, thud_db, thud_hz; /* added, added, times */
    double shell_db;                    /* a hollow plastic knock with it */
    double metal_drop;                  /* fall in pitch as it folds, times */
} CHARACTER;

static const CHARACTER character = {
    .revs = 1.12,
    .pipes = 0.90,
    .rooms = 0.85,
    .muffler = 0.60,
    .reflect = 0.65,
    .squash = 0.6,
    .bass = 105,
    .uneven = 0.60,
    .mech_db = -6,
    .intake_db = -2,
    .block_db = 2,

    .pitch = 0.80,
    .wander = 0.70,
    .spring_hz = 5.5,
    .spring_cents = 45,
    .rubber_db = -6,
    .tyre_top = 4000,
    .grain = 0.75,
    .bottom_db = 2,

    .tin = 0.65,
    .modes = 0.75,
    .ring = 0.90,
    .crunch_db = -8,
    .thud_db = 1,
    .thud_hz = 1.15,
    .shell_db = -7,
    .metal_drop = 1.6,
};

#endif
