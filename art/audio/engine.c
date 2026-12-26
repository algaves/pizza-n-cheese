/*
 * A four-stroke engine as a loop at one speed.
 * engine <out.wav> <van|car|diesel> <rpm> <load 0..1> [seconds]
 */
#include "synth.h"
#include "character.h"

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

static void add_at(double *x, int n, long i, double v)
{
    x[((i % n) + n) % n] += v;
}

int main(int argc, char **argv)
{
    const ENGINE *e = NULL;
    double rpm, load, seconds, idle;
    int per_cycle, cycles, n;
    RNG var;

    for (int i = 0; i < 3 && argc > 4; i++)
        if (!strcmp(argv[2], engines[i].name))
            e = &engines[i];
    if (!e)
        return 1;
    rpm = atof(argv[3]) * character.revs;
    load = atof(argv[4]);
    seconds = argc > 5 ? atof(argv[5]) : 3.2;
    per_cycle = OVER * (int)floor(OUT_RATE * 120.0 / rpm +
                                  0.5); /* whole output samples a cycle */
    cycles = (int)floor(seconds * rpm / 120.0 + 0.5);
    n = per_cycle * cycles;
    rpm = 120.0 * SR / per_cycle;
    var.s = 1000 + (uint64_t)rpm * 2 + (load > 0.5);
    idle = 1 / (1 + pow(rpm / character.revs / 1300,
                        4)); /* 1 at idle, 0 from 2000 up: how uneven it runs */

    double *exhaust = zeros(n), *intake = zeros(n), *mech = zeros(n),
           *burn = zeros(n), *block = zeros(n), *out = zeros(n);
    double deg = per_cycle / 720.0; /* samples in a crank degree */
    double spread = character.uneven *
                    (0.03 + 0.07 * idle +
                     0.05 * (1 - load) * (1 - idle)); /* cycle to cycle, rms */
    double swing =
        character.uneven * (0.6 + 1.6 * idle) * deg; /* timing, rms, degrees */

    for (int c = 0; c < e->cylinders; c++) {
        double *gas = zeros(n), *hiss = white(&var, n), last = 0;
        for (int k = 0; k < cycles; k++) {
            long at = (long)k * per_cycle +
                      (long)((e->fire[c] + 130) * deg + swing * gauss(&var));
            double a, rise = (0.00055 - 0.00033 * load) * SR,
                      fall = fmax(0.0016 * SR, 34 * deg);
            int hump = (int)(200 * deg), len = (int)(fall * 8) + hump;
            last =
                0.4 * last +
                0.92 *
                    gauss(&var); /* a weak burn tends to follow a weak burn */
            a = (1 + character.uneven * (e->strength[c] - 1)) *
                (1 + spread * last);
            if (a < 0.15)
                a = 0.15;
            for (int i = 0; i < len;
                 i++) { /* the valve opens: blowdown, then the piston pushes */
                double p = (0.35 + 0.65 * load) * (1 - exp(-i / rise)) *
                           exp(-i / fall);
                double q = i < hump ? 0.16 * sin(PI * i / hump) : 0,
                       v = a * (p + q);
                double h =
                    hiss[(at + i + n) % n] * (0.05 + 0.20 * load) * p * a;
                add_at(gas, n, at + i, v + h);
            }
            /* intake: the piston pulls, 360 degrees from the burn */
            at = (long)k * per_cycle + (long)((e->fire[c] + 370) * deg);
            hump = (int)(190 * deg);
            for (int i = 0; i < hump; i++) {
                double s = sin(PI * i / hump);
                add_at(intake, n, at + i,
                       -s * s * (1 + 0.5 * spread * last) *
                           (1 + (0.25 + 0.5 * load) * hiss[(at + i + n) % n]));
            }
            /* two valves shut, one piston slaps: short blows on the head and
             * the block */
            for (int v = 0; v < 3; v++) {
                static const double when[3] = {345, 590, 8};
                double size = (v < 2 ? 1.0 : 1.6 * (0.3 + load)) *
                              (1 + 0.35 * gauss(&var)) *
                              (0.8 + 0.1 * ((c * 5 + v * 3) % 5));
                int w = (int)((v < 2 ? 0.00012 : 0.0003) * SR);
                at = (long)k * per_cycle + (long)((e->fire[c] + when[v]) * deg +
                                                  0.8 * deg * gauss(&var));
                for (int i = 0; i < w; i++)
                    add_at(mech, n, at + i, size * sin(PI * i / w));
            }
            at = (long)k * per_cycle + (long)(e->fire[c] * deg);
            for (int i = 0; i < (int)(0.0004 * SR); i++)
                add_at(burn, n, at + i,
                       a * (1 + 0.2 * gauss(&var)) *
                           sin(PI * i / (0.0004 * SR)));
            for (int i = 0; i < (int)(0.004 * SR);
                 i++) /* the burn itself, through the block */
                add_at(block, n, at + i,
                       a * (0.4 + 0.6 * load) * sin(PI * i / (0.004 * SR)));
        }
        pipe_ring(gas, n, (int)(2 * character.pipes * e->runner[c] / 520 * SR),
                  -0.35 * character.reflect, 3500, PASSES);
        for (int i = 0; i < n; i++) /* time from valve to collector */
            exhaust[(i + (int)(character.pipes * character.uneven *
                               e->runner[c] / 520 * SR)) %
                    n] += gas[i];
        free(gas);
        free(hiss);
    }

    /* pipe, muffler (low-pass, chambers and a leak past it), tail pipe, open
     * air */
    for (int i = 0; i < n; i++)
        exhaust[i] = tanh(character.squash * exhaust[i]);
    pipe_ring(exhaust, n, (int)(2 * character.pipes * e->front / 470 * SR),
              -0.55 * character.reflect, 1800, PASSES + 2);
    double *box = zeros(n), *leak = zeros(n);
    memcpy(box, exhaust, n * sizeof *box);
    memcpy(leak, exhaust, n * sizeof *leak);
    filter(box, n, biquad(LP, e->muffler_cut * character.muffler, 0.6, SR),
           PASSES);
    for (int m = 0; m < 3; m++) {
        double *room = zeros(n);
        memcpy(room, exhaust, n * sizeof *room);
        filter(room, n, biquad(BP, e->chamber[m] * character.rooms, 3.0, SR),
               PASSES);
        for (int i = 0; i < n; i++)
            box[i] += 0.9 * room[i];
        free(room);
    }
    for (int i = 0; i < n; i++)
        exhaust[i] = box[i] + 0.16 * leak[i];
    pipe_ring(exhaust, n, (int)(2 * character.pipes * e->tail / 420 * SR),
              -0.45 * character.reflect, 2500, PASSES + 2);
    filter(exhaust, n, biquad(HP, character.bass, 0.5, SR),
           PASSES); /* a small opening sends out little bass */
    mix_rms(out, exhaust, n, 0);

    double *air = zeros(n);
    for (int m = 0; m < 2; m++) {
        double *room = zeros(n);
        memcpy(room, intake, n * sizeof *room);
        filter(room, n, biquad(BP, e->intake[m] * character.rooms, 2.5, SR),
               PASSES);
        for (int i = 0; i < n; i++)
            air[i] += room[i];
        free(room);
    }
    filter(intake, n, biquad(BP, 1500, 0.6, SR),
           PASSES); /* rush of air through the filter box */
    for (int i = 0; i < n; i++)
        air[i] += (0.4 + 0.6 * load) * intake[i];
    mix_rms(out, air, n,
            e->intake_db[0] + (e->intake_db[1] - e->intake_db[0]) * load +
                character.intake_db);

    double *tick = zeros(n);
    static const double head[7][3] = {
        {870, .010, .8},  {1320, .008, .9}, {1910, .006, 1},  {2740, .005, .9},
        {3650, .004, .7}, {5100, .003, .5}, {7300, .002, .35}};
    for (int m = 0; m < 7; m++)
        ring_mode(mech, tick, n, head[m][0], head[m][1], head[m][2], 0, 1,
                  PASSES);
    double *belt =
        white(&var, n); /* belts, fan and bearings: a little steady noise */
    filter(belt, n, biquad(BP, 1100 + rpm * 0.25, 0.5, SR), PASSES);
    mix_rms(tick, belt, n, 20 * log10(rms(tick, n)) - 5);
    mix_rms(out, tick, n,
            e->mech_db[0] + (e->mech_db[1] - e->mech_db[0]) * load +
                6 * (1 - idle) - 2 + character.mech_db);

    double *thump = zeros(n);
    static const double body[4][3] = {
        {74, .10, 1}, {128, .07, .9}, {205, .05, .7}, {430, .03, .4}};
    for (int m = 0; m < 4; m++)
        ring_mode(block, thump, n, body[m][0], body[m][1], body[m][2], 0, 1,
                  PASSES);
    mix_rms(out, thump, n,
            e->block_db[0] + (e->block_db[1] - e->block_db[0]) * load +
                character.block_db);

    if (e->knock_db > -60) {
        double *hard = zeros(n);
        static const double iron[5][3] = {{640, .016, 1},
                                          {1080, .012, 1},
                                          {1650, .009, .9},
                                          {2450, .006, .6},
                                          {3500, .004, .3}};
        for (int m = 0; m < 5; m++)
            ring_mode(burn, hard, n, iron[m][0], iron[m][1], iron[m][2], 0, 1,
                      PASSES);
        mix_rms(out, hard, n, e->knock_db);
    }

    printf("rpm %.3f, firing %.3f Hz, %d cycles of %d samples; ", rpm, rpm / 30,
           cycles, per_cycle / OVER);
    finish_loop(argv[1], out, n, -20, -3,
                per_cycle / OVER); /* by whole cycles: the phase stays */
    return 0;
}
