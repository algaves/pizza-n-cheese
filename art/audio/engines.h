/* The kinds of engine: engine.c makes them run, start.c start and stop. */
#ifndef ENGINES_H
#define ENGINES_H

/* One kind of engine. Lengths in metres, levels in dB against the exhaust. */
typedef struct {
    const char *name;
    int cylinders;
    double fire[8];     /* degrees of the 720 of a cycle, by cylinder */
    double runner[8];   /* unequal pipes: where the half orders come from */
    double strength[8]; /* fixed differences between cylinders */
    double front, tail; /* pipe before and after the muffler */
    double muffler_cut; /* Hz */
    double chamber[3];  /* muffler resonances, Hz */
    double intake[2];   /* intake resonances, Hz */
    double intake_db[2], mech_db[2], block_db[2]; /* unloaded, loaded */
    double knock_db; /* the hard burn of a diesel, through the block */
} ENGINE;

static const ENGINE engines[] = {
    {"van",
     4,
     {0, 540, 180, 360},
     {0.42, 0.34, 0.36, 0.47},
     {1.00, 0.93, 1.05, 0.90}, /* 1.6 l, tired muffler */
     1.9,
     0.8,
     1100,
     {145, 310, 560},
     {118, 265},
     {-17, -7},
     {-12, -17},
     {-10, -8},
     -99},
    {"car",
     4,
     {0, 540, 180, 360},
     {0.40, 0.37, 0.38, 0.41},
     {1.00, 0.97, 1.03, 0.98}, /* 1.8 l, good muffler */
     2.3,
     0.6,
     700,
     {120, 260, 470},
     {105, 230},
     {-16, -9},
     {-16, -21},
     {-9, -8},
     -99},
    {"diesel",
     4,
     {0, 540, 180, 360},
     {0.45, 0.38, 0.40, 0.48},
     {1.00, 0.94, 1.06, 0.95}, /* 2.8 l */
     2.6,
     0.5,
     800,
     {95, 210, 400},
     {90, 190},
     {-16, -10},
     {-11, -14},
     {-6, -5},
     -9}};

#endif
