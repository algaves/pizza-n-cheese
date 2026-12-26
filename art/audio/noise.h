/*
 * What tyres.c and water.c fill their loops with, on a ring of n samples. Each
 * run is one sound, so the ring and its random numbers are the file's own.
 *
 * Noise and very short blows sound like paper when nothing rings below them:
 * noise comes and goes with each contact, and has a body. Without anything over
 * 2 kHz, or made of clean tones, they sound as if under water instead.
 */
#ifndef NOISE_H
#define NOISE_H
#include "synth.h"
#include "character.h"

static RNG r;
static int n;

/* Band noise whose level follows a curve; `depth` 0 is steady. */
static inline void hiss(double *out, double f, double q, double level,
                        const double *slow, double depth)
{
    double *x = white(&r, n);
    filter(x, n, biquad(BP, f, q, SR), PASSES);
    for (int i = 0; i < n; i++)
        x[i] *= fmax(0, 1 + depth * slow[i]);
    mix_rms(out, x, n, level);
    free(x);
}
/* Separate small blows (stones, stalks, drops): Poisson, sizes with a long
 * tail. */
static inline double *grains(double per_second, double width, double tail,
                             const double *slow, double depth)
{
    double *x = zeros(n);
    long at = 0;
    for (;;) {
        double size;
        int w;
        at += (long)(-log(rnd(&r) + 1e-12) / per_second * SR) + 1;
        if (at >= n)
            break;
        size = pow(rnd(&r) + 0.02, -tail) * fmax(0, 1 + depth * slow[at]) *
               (rnd(&r) < 0.5 ? -1 : 1);
        w = (int)(width * uni(&r, 0.6, 1.6) * SR) + 2;
        for (int i = 0; i < w; i++)
            x[(at + i) % n] += size * sin(PI * i / w);
    }
    return x;
}

/* A one-pole low-pass: 6 dB an octave over f, which air and ground do. */
static inline void slope(double *x, double f)
{
    const double k = 1 - exp(-2 * PI * f / SR);
    double low = 0;
    for (int p = 0; p < PASSES; p++)
        for (int i = 0; i < n; i++) {
            low += k * (x[i] - low);
            if (p == PASSES - 1)
                x[i] = low;
        }
}

/*
 * Two hard or crumbling things touch: a burst of noise of a colour of its own,
 * and seven tones, far from any chord and gone at once. One tone alone, or one
 * that glides, would be a drop of water. `soft` is how long the blow takes to
 * build and `length` how long the burst lasts, in s; `ring` is the tones' time
 * to -60 dB, and `tones` their share.
 */
typedef struct CONTACT {
    double soft, length, ring, tones;
} CONTACT;
static inline void touch(double *x, int at, double f, const CONTACT *c,
                         double size)
{
    const double length = c->length * uni(&r, .5, 1.8),
                 soft = c->soft * uni(&r, .6, 1.6);
    const int len = (int)((soft + 5 * length) * SR);
    BQ colour = biquad(BP, f * uni(&r, .8, 1.7), uni(&r, .4, 1), SR);
    for (int i = 0; i < len; i++) {
        const double t = (double)i / SR;
        x[(at + i) % n] += 2 * size * run(&colour, gauss(&r)) *
                           fmin(1, t / soft) * exp(-t / length);
    }
    for (int k = 0; k < 7; k++) {
        const double tone = f * .6 * pow(5, (k + rnd(&r)) / 7),
                     w = 2 * PI * fmin(tone, 9000) / SR,
                     ring = c->ring * uni(&r, .4, 1.6),
                     gain =
                         size * c->tones * uni(&r, .2, 1) * pow(tone / f, -.5),
                     phase = uni(&r, 0, 2 * PI);
        const int last = (int)((soft + ring) * SR);
        for (int i = 0; i < last; i++) {
            const double t = (double)i / SR;
            x[(at + i) % n] += gain * sin(phase + w * i) * fmin(1, t / soft) *
                               exp(-6.9 * t / ring);
        }
    }
}
/* Handfuls of contacts: one stone moves its neighbours, each less. */
static inline void handfuls(double *out, double per_second, double most,
                            double low, double high, const CONTACT *c,
                            const double *slow, double depth, double level)
{
    double *x = zeros(n);
    long at = 0;
    for (;;) {
        double size;
        int count = 1 + (int)(most * rnd(&r) * rnd(&r)), here;
        at += (long)(-log(rnd(&r) + 1e-12) / per_second * SR) + 1;
        if (at >= n)
            break;
        size = fmin(2.2, exp(.6 * gauss(&r))) * fmax(.1, 1 + depth * slow[at]);
        here = (int)at;
        for (int k = 0; k < count; k++) {
            touch(x, here % n, low * pow(high / low, rnd(&r)), c, size);
            size *= uni(&r, .4, .95);
            here += (int)(uni(&r, .004, .05) * SR);
        }
    }
    mix_rms(out, x, n, level);
    free(x);
}

/*
 * A bubble of `mm` radius closes under water and rings, higher as it rises
 * (the pitch and the damping are Minnaert's and van den Doel's,
 * the damping half as much again: near a hull or a wheel it is no free bubble).
 */
static inline void bubble(double *out, int at, double mm, double rise,
                          double level, int ring)
{
    const double f = character.grain * 3000 / mm,
                 damping = 1.5 * (130 / mm + .0072 * pow(mm / 1000, -1.5)),
                 attack = fmax(.0015, .3 / f);
    const int len = (int)(6.5 / damping * SR);
    double phase = 0;
    for (int i = 0; i < len && (ring || at + i < n); i++) {
        double t = (double)i / SR;
        phase += 2 * PI * f * fmin(1 + rise * damping * t, 2) / SR;
        out[(at + i) % n] +=
            level * sin(phase) * exp(-damping * t) * fmin(1, t / attack);
    }
}
/* Bubbles at random moments, more of them where the curve is high. */
static inline void bubbles(double *out, double per_second, double small,
                           double large, const double *slow, double depth,
                           double level)
{
    double *x = zeros(n);
    long at = 0;
    for (;;) {
        double mm = small * pow(large / small, rnd(&r));
        at += (long)(-log(rnd(&r) + 1e-12) / per_second * SR) + 1;
        if (at >= n)
            break;
        if (rnd(&r) < .5 * (1 + depth * slow[at]))
            bubble(x, (int)at, mm, rnd(&r) < .7 ? uni(&r, .05, .2) : 0,
                   exp(.6 * gauss(&r)) * pow(mm, .5), 1);
    }
    mix_rms(out, x, n, level);
    free(x);
}

/* A dark noise that comes and goes: `out` gets it in swells, never steady. */
static inline void swells(double *out, double f, double top, const double *slow,
                          double level)
{
    double *x = white(&r, n);
    filter(x, n, biquad(BP, f, .6, SR), PASSES);
    filter(x, n, biquad(LP, top, .6, SR), PASSES);
    for (int i = 0; i < n; i++) {
        double u = fmin(1, fmax(0, .4 + .35 * slow[i]));
        x[i] *= .08 + u * u * (3 - 2 * u);
    }
    mix_rms(out, x, n, level);
    free(x);
}

/* The wheel arch around it all: a low resonance, `level` dB of the whole. */
static inline void arch(double *x, double level)
{
    double *low = zeros(n);
    memcpy(low, x, (size_t)n * sizeof *x);
    filter(low, n, biquad(BP, 130, 1.2, SR), PASSES);
    mix_rms(x, low, n, 20 * log10(rms(x, n)) + level);
    free(low);
}

#endif
