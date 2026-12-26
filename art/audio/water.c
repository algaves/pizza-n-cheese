/*
 * The sea, what moves on it and what falls into it, heard from the open air:
 * swells that open as they rise, drops that patter, and only a few bubbles,
 * which alone sound as if from under water. No steady hiss, which is paper.
 * water <out.wav> <sea|shore|wake|bubbles> <seconds>       loops
 * water <out.wav> <light|heavy> <variant 1..>              a vehicle falls in
 */
#include "synth.h"
#include "character.h"
#include "noise.h"

/* A drop that falls back, and a larger clot of water. */
static const CONTACT patter = {.0008, .004, .008, .25},
                     clot = {.002, .010, .012, .3};

/* Up from a to b, then down with a time constant of `tail` seconds. */
static double rise_and_fall(double t, double a, double b, double tail)
{
    double u = fmin(1, fmax(0, (t - a) / (b - a)));
    return u * u * (3 - 2 * u) * (t > b ? exp((b - t) / tail) : 1);
}

/* Open sea: long swells, and lips of water that close here and there. */
static void sea(double *out)
{
    double *swell = wander(&r, n, .1, .45), *other = wander(&r, n, .1, .6),
           *chop = wander(&r, n, .3, 2.5);
    swells(out, 190, 500, swell, 0);
    swells(out, 460, 1500, other, 0);
    swells(out, 1300, 4500, other, -5);
    handfuls(out, 14, 7, 500, 1800, &clot, chop, .7, -10);
    handfuls(out, 22, 6, 1200, 3500, &patter, chop, .7, -16);
    bubbles(out, 22, 2.5, 9, chop, .7, -17);
    slope(out, 2600);
}

/* Small waves on a shore: each gathers, breaks, runs up and drains back. */
static void shore(double *out)
{
    /* no two pairs as far apart, or the ear counts them */
    static const struct {
        double at, size;
    } waves[4] = {{.02, 1}, {.27, .6}, {.60, .9}, {.74, .5}};
    /* Hz, low-pass, dB; seconds from the wave's start: a, b, tail */
    static const double part[4][6] = {{180, 450, -1, 0, 1.0, .5},
                                      {480, 1600, 1, .55, 1.15, .7},
                                      {1500, 5000, -4, .75, 1.35, .75},
                                      {900, 2800, -8, 2.0, 2.9, .8}};
    const double seconds = (double)n / SR;
    double *lumps = wander(&r, n, 3, 14), *foam = zeros(n), *drain = zeros(n),
           *slow = wander(&r, n, .1, 1);
    for (int p = 0; p < 4; p++) {
        double *x = white(&r, n), *level = zeros(n), top = 0;
        filter(x, n, biquad(BP, part[p][0], .6, SR), PASSES);
        filter(x, n, biquad(LP, part[p][1], .6, SR), PASSES);
        for (int k = 0; k < 4; k++) {
            /* a wave does not break all along the beach at once */
            const double stretch = uni(&r, .85, 1.2);
            double *late = wander(&r, n, .4, 6);
            for (int i = 0; i < n; i++) {
                double t = fmod((double)i / SR + (2 - waves[k].at) * seconds,
                                seconds) /
                           stretch;
                level[i] +=
                    waves[k].size *
                    rise_and_fall(t, part[p][3], part[p][4], part[p][5]) *
                    fmax(.2, 1 + .22 * late[i]);
            }
            free(late);
        }
        for (int i = 0; i < n; i++)
            top = fmax(top, level[i]);
        for (int i = 0; i < n; i++) {
            level[i] /= top;
            x[i] *= (.05 + level[i]) * fmax(.2, 1 + .2 * lumps[i]);
            if (p == 2)
                foam[i] = 3 * level[i] - 1;
            if (p == 3)
                drain[i] = 3 * level[i] - 1;
        }
        mix_rms(out, x, n, part[p][2]);
        free(x);
        free(level);
    }
    handfuls(out, 60, 7, 900, 3500, &patter, foam, 1, -8); /* it seethes */
    handfuls(out, 30, 6, 500, 1700, &clot, drain, 1, -9);  /* and drains */
    bubbles(out, 60, 2, 7, foam, 1, -15);
    swells(out, 300, 800, slow, -10);
    slope(out, 2800);
}

/* A hull that pushes water: it rolls along the sides, slaps and gurgles. */
static void wake(double *out)
{
    static const double hull[4][3] = {
        {96, .06, .7}, {168, .05, 1}, {305, .035, .6}, {520, .02, .3}};
    double *slow = wander(&r, n, .5, 3), *chop = wander(&r, n, 2.5, 9),
           *x = zeros(n), *slap = grains(6, .006, .25, slow, .3);
    swells(out, 420, 1300, chop, 0);
    swells(out, 1500, 4500, chop, -7);
    for (int k = 0; k < 4; k++)
        ring_mode(slap, x, n, hull[k][0], hull[k][1], hull[k][2], 0, 1, PASSES);
    mix_rms(out, x, n, -8);
    handfuls(out, 40, 7, 500, 1800, &clot, chop, .6, -4);
    handfuls(out, 50, 6, 1100, 3500, &patter, slow, .6, -10);
    bubbles(out, 50, 2.5, 9, chop, .7, -10);
    slope(out, 2600);
    free(x);
    free(slap);
}

/* Air that leaves what is going down: gulps of large bubbles, and small. */
static void air(double *out)
{
    double *gulp = wander(&r, n, .8, 3.5);
    bubbles(out, 90, 3, 10, gulp, .9, -3);
    swells(out, 420, 1400, gulp, 0); /* the water boils over them, */
    swells(out, 1400, 4500, gulp, -8);
    handfuls(out, 40, 7, 600, 2600, &patter, gulp, .8, -4); /* and they burst */
    slope(out, 2600);
}

/* Noise that follows rise_and_fall; its level is that of its peak. */
static void sheet(double *out, double f, double top, double a, double b,
                  double tail, double level)
{
    double *x = white(&r, n), *lumps = wander(&r, n, 8, 40), peak = 0;
    filter(x, n, biquad(BP, f, .5, SR), 1);
    filter(x, n, biquad(LP, top, .6, SR), 1);
    for (int i = 0; i < n; i++) {
        x[i] *= rise_and_fall((double)i / SR, a, b, tail) *
                fmax(.1, 1 + .35 * lumps[i]);
        peak = fmax(peak, fabs(x[i]));
    }
    for (int i = 0; i < n; i++)
        out[i] += db(level) * x[i] / peak;
    free(x);
    free(lumps);
}

/* A bubble with no part of it past the end of a one-shot. */
static void drop(double *x, double t, double mm, double rise, double level)
{
    if (t > 0 && t < (double)n / SR - .05)
        bubble(x, (int)(t * SR), mm, rise, level, 0);
}

/*
 * A vehicle meets the water flat: a slap and the body's thump, the hole it
 * made closes with a gulp, a sheet of water goes up, and its drops come down.
 * Every level is of a peak, not of the mean.
 */
static void fall(double *out, int heavy)
{
    const double t0 = .002, big = heavy ? 1 : .55, tone = uni(&r, .86, 1.16),
                 when = uni(&r, .85, 1.25), wet = uni(&r, -2, 1.5),
                 hole = (heavy ? .16 : .10) * when,
                 down = (heavy ? .62 : .34) * when,
                 f = character.thud_hz * (heavy ? 58 : 86) * tone;
    double *x = zeros(n), phase = 0, top = 0;

    /* the slap, and the body on the water */
    sheet(out, 1100 * tone, 6000, t0, t0 + .003, heavy ? .035 : .022, 0);
    sheet(out, 300 * tone, 700, t0, t0 + .004, heavy ? .08 : .05, 1);
    for (int i = (int)(t0 * SR); i < n; i++) {
        double t = (double)i / SR - t0;
        phase += 2 * PI * f * (1 + .8 * exp(-t / .03)) / SR;
        out[i] += db(-3) * sin(phase) * fmin(1, t / .003) *
                  exp(-t / (heavy ? .12 : .07));
    }
    /* the hole closes: two large bubbles, and a crowd behind them */
    drop(x, t0 + hole, (heavy ? 14 : 9.5) * tone, .12, 1);
    drop(x, t0 + hole * 1.6, heavy ? 10 : 7, .08, .55);
    for (int k = 0; k < (heavy ? 110 : 45); k++) {
        double t = hole * uni(&r, .4, 1) - log(rnd(&r) + 1e-6) * .3 * big;
        drop(x, t0 + t, 2 * pow(4, rnd(&r)), uni(&r, 0, .15),
             uni(&r, .05, .25));
    }
    for (int i = 0; i < n; i++)
        out[i] += db(heavy ? -7 : -9) * x[i];
    /* the sheet of water, up and down again */
    sheet(out, 700 * tone, 2600, .01, .11 * when, .20 * big, -2 + wet);
    sheet(out, 1900 * tone, 6000, .02, .15 * when, .22 * big, -8 + wet);
    sheet(out, 1000 * tone, 4000, .5 * down, down, .24 * big, -8 + wet);
    /* its drops: many where it lands, then fewer */
    memset(x, 0, (size_t)n * sizeof *x);
    for (int k = 0; k < (heavy ? 420 : 160); k++) {
        double t = rnd(&r) < .4 ? down - log(rnd(&r) + 1e-6) * .32 * big
                                : down * (1 + .42 * gauss(&r));
        const double at = t0 + fmax(.05, t),
                     size = fmin(2, exp(.5 * gauss(&r)));
        if (at < (double)n / SR - .06)
            touch(x, (int)(at * SR), 600 * pow(5, rnd(&r)),
                  rnd(&r) < .3 ? &clot : &patter, size);
        if (k % 6 == 0)
            drop(x, at, 1.8 * pow(3, rnd(&r)), uni(&r, .05, .2), .4 * size);
    }
    for (int i = 0; i < n; i++)
        top = fmax(top, fabs(x[i]));
    for (int i = 0; i < n; i++) /* and loud, as crash.c does it */
        out[i] =
            tanh((heavy ? 1.1 : .9) * (out[i] + db(-7 + wet) * x[i] / top));
    free(x);
}

int main(int argc, char **argv)
{
    const char *kind = argc > 3 ? argv[2] : "";
    double *out;
    if (argc < 4)
        return 1;
    const int light = !strcmp(kind, "light"), heavy = !strcmp(kind, "heavy");
    const double seconds = light ? 1.1 : heavy ? 1.8 : atof(argv[3]);
    n = (int)(seconds * OUT_RATE) * OVER;
    r.s = 101 + 7919 * (uint64_t)(light || heavy ? atoi(argv[3]) : 0);
    for (const char *c = kind; *c; c++)
        r.s = r.s * 131 + (unsigned char)*c;
    out = zeros(n);
    if (light || heavy) {
        fall(out, heavy);
        finish_shot(argv[1], out, n, -2.2);
        return 0;
    }
    if (!strcmp(kind, "sea"))
        sea(out);
    else if (!strcmp(kind, "shore"))
        shore(out);
    else if (!strcmp(kind, "wake"))
        wake(out);
    else if (!strcmp(kind, "bubbles"))
        air(out);
    else
        return 1;
    filter(out, n, biquad(LP, 8000, .6, SR), PASSES);
    finish_loop(argv[1], out, n, -20, -3, n / OVER / 17);
    return 0;
}
