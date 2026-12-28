/*
 * Blows, each rendered once from a table.
 * crash <out.wav> <light|medium|heavy|wall|tree|prop|glass|land|sand>
 *       <variant 1..>
 * A new row goes last: its place is part of the random numbers of a sound.
 */
#include "synth.h"
#include "character.h"

typedef struct {
    const char *name;
    double seconds;
    /* sheet metal: dB, how many modes, Hz, T60 at 300 Hz in s, pitch fall */
    double panel_db, modes, low, high, ring, drop;
    double blows, spread; /* folding: later blows, and how fast they thin, s */
    double hard;          /* length of a contact, ms: short is bright */
    double crunch_db, crunch_hz;     /* tearing noise that follows the blows */
    double thud_db, thud_hz, thud_s; /* the body's mass */
    double bits, bits_db;            /* loose pieces falling after it */
    double glass_db, wood_db, leaf_db;
    double drive; /* squashes the peaks, as a loud blow does in the ear */
    double top;   /* Hz, a low-pass over it all; 0 for none */
} BLOW;
/* clang-format off */
static const BLOW table[] = {
    /*         s    panel n   low  high  ring drop  blows spread hard crunch     thud          bits       glass wood leaf drive top */
    {"light",  .35, 0, 26, 170, 5200, .16, .04,   5, .030, 1.2, -9, 1100,   -5, 105, .05,   2, -26,  -99, -99, -99, 1.2, 0},
    {"medium", .70, 0, 60, 110, 6800, .24, .12,  34, .085,  .8, -3, 1300,   -4,  74, .09,   9, -17,  -99, -99, -99, 1.8, 0},
    {"heavy", 1.20, 0, 84,  70, 7200, .32, .18,  80, .150,  .8,  0, 1000,   -1,  52, .16,  22, -14,  -26, -99, -99, 2.4, 0},
    {"wall",   .40, -99, 0, 0, 0, .1, 0,          6, .040, 1.5, -4,  650,   -9,  74, .07,   8, -22,  -99, -99, -99, 1.6, 0},
    {"tree",   .80, -99, 0, 0, 0, .1, 0,          4, .030, 1.0, -9,  900,   -7,  85, .06,   0, -99,  -99,   0, -10, 1.4, 0},
    {"prop",   .30, -99, 0, 0, 0, .1, 0,          3, .040,  .9, -14, 1800, -12, 120, .03,   0, -99,  -99,   0, -99, 1.1, 0},
    {"glass",  .90, -99, 0, 0, 0, .1, 0,          0, .050,  .3, -99, 4000, -99, 100, .03,   0, -99,    0, -99, -99, 1.3, 0},
    /* a vehicle comes down on its wheels: on hard ground, and on sand */
    {"land",   .50, -99, 0, 0, 0, .1, 0,          3, .060, 3.0, -1,  430,   -4,  84, .05,   3, -28,  -99,  -3, -99, 1.4, 4500},
    {"sand",   .55, -99, 0, 0, 0, .1, 0,         12, .070, 4.0,  2,  330,   -5,  76, .05,   0, -99,  -99, -99, -99, 1.3, 3000}};
/* clang-format on */

int main(int argc, char **argv)
{
    const BLOW *b = NULL;
    RNG r = {0};
    if (argc < 4)
        return 1;
    for (size_t i = 0; i < sizeof table / sizeof *table; i++)
        if (!strcmp(argv[2], table[i].name))
            b = &table[i];
    if (!b)
        return 1;
    r.s = 5000 + 97 * (uint64_t)(b - table) + 7919 * (uint64_t)atoi(argv[3]);

    int n = (int)(b->seconds * OUT_RATE) * OVER, start = (int)(0.002 * SR);
    double *out = zeros(n), *rate = zeros(n),
           scale = uni(&r, .86, 1.16); /* another part of the body each time */
    double low = uni(&r, .84, 1.18), tilt = uni(&r, -.25, .35),
           more = uni(&r, -2, 2), less = uni(&r, -2, 1);
    double *hit[4]; /* four places that are struck */
    for (int p = 0; p < 4; p++)
        hit[p] = zeros(n);

    /* the blows: one that is first and largest, then the folding in jerks */
    int blows = 1 + (int)(b->blows * uni(&r, .8, 1.2) + .5);
    for (int k = 0; k < blows; k++) {
        double t = k ? -log(rnd(&r) + 1e-9) * b->spread : 0, size, ms;
        int at = start + (int)(t * SR), w, p = k ? (int)(rnd(&r) * 4) : 0;
        size = k ? .55 * pow(rnd(&r) + .04, -.35) * exp(-t / (1.6 * b->spread))
                 : 2.2;
        ms = b->hard * (k ? uni(&r, .15, .8) : 1);
        w = (int)(ms * .001 * SR) + 2;
        for (int i = 0; i < w && at + i < n; i++) {
            double v = size * sin(PI * i / w) * (1 + .4 * gauss(&r));
            hit[p][at + i] += v;
            if (!k)
                for (int q = 1; q < 4; q++)
                    hit[q][at + i] += .5 * v;
        }
        for (int i = 0; at + i < n && i < (int)(.12 * SR); i++)
            rate[at + i] +=
                size * exp(-i / (.014 * SR)) * fmin(1, i / (.0005 * SR));
    }

    if (b->panel_db >
        -60) { /* sheet metal: many modes, none in tune, all short */
        double *x = zeros(n);
        int tones = (int)(b->modes * character.modes);
        for (int m = 0; m < tones; m++) {
            double u = (m + rnd(&r)) / tones, bottom = b->low * character.tin,
                   f = scale * bottom * pow(b->high / bottom, u);
            double t60 = b->ring * character.ring * pow(f / 300, -.55) *
                         uni(&r, .6, 1.3);
            for (int p = 0; p < 4; p++) /* how far each place moves this mode */
                ring_mode(hit[p], x, n, f, t60,
                          sin(uni(&r, 0, 2 * PI)) * pow(f / 600, tilt),
                          b->drop * character.metal_drop, .09, 1);
        }
        mix_rms(out, x, n, b->panel_db);
        free(x);
    }
    if (b->crunch_db > -60) {
        double *x = white(&r, n), *y = zeros(n);
        memcpy(y, x, n * sizeof *y);
        filter(x, n, biquad(BP, b->crunch_hz * scale * low, .45, SR), 1);
        filter(y, n, biquad(BP, 3.1 * b->crunch_hz * scale, .6, SR), 1);
        for (int i = 0; i < n; i++)
            x[i] = (x[i] + .45 * y[i]) * rate[i];
        mix_rms(out, x, n,
                b->crunch_db + more +
                    character.crunch_db * (b->panel_db > -60 ? 1 : .4));
        free(x);
        free(y);
    }
    if (b->thud_db > -60) { /* a drop in pitch, and dull noise with it */
        double *x = zeros(n), *y = white(&r, n), ph = 0;
        filter(y, n, biquad(LP, 3 * b->thud_hz * character.thud_hz, .8, SR), 1);
        for (int i = start; i < n; i++) {
            double t = (double)(i - start) / SR,
                   e = exp(-t / b->thud_s) * fmin(1, t / .002);
            ph += 2 * PI * b->thud_hz * character.thud_hz * low *
                  (1 + .7 * exp(-t / .025)) / SR;
            x[i] = e * (sin(ph) + 2.2 * y[i]);
        }
        mix_rms(out, x, n, b->thud_db + less + character.thud_db);
        free(x);
        free(y);
    }
    if (b->bits_db > -60) {
        double *x = zeros(n);
        for (int k = 0; k < (int)(b->bits * uni(&r, .8, 1.3) + .5); k++) {
            double t = .06 + (b->seconds * .75 - .06) * pow(rnd(&r), 1.4),
                   f = 900 * pow(7, rnd(&r)),
                   a = uni(&r, .3, 1) * (1 - .6 * t / b->seconds);
            for (int m = 0; m < 3; m++) {
                double w = 2 * PI * f * (1 + m * uni(&r, .35, .75)) / SR,
                       d = uni(&r, .008, .03) * SR;
                int at = (int)(t * SR);
                for (int i = 0; at + i < n && i < 8 * d; i++)
                    x[at + i] += a / (1 + m) * sin(w * i) * exp(-i / d) *
                                 fmin(1, i / 20.0);
            }
        }
        mix_rms(out, x, n, b->bits_db);
        free(x);
    }
    if (b->glass_db >
        -60) { /* a pane bursts, then hundreds of crumbs land and thin out */
        double *x = zeros(n), *y = white(&r, n);
        filter(y, n, biquad(BP, 5200, .5, SR), 1);
        for (int i = start; i < n; i++)
            x[i] = .5 * y[i] * exp(-(i - start) / (.022 * SR));
        for (int k = 0; k < 230; k++) {
            double t = k < 60 ? rnd(&r) * .03
                              : .03 - log(rnd(&r) + 1e-6) * .17 * scale,
                   f = 2100 * pow(5.2, rnd(&r));
            double w = 2 * PI * f / SR * low,
                   d = uni(&r, .003, .016) * SR * sqrt(4000 / f),
                   a = pow(rnd(&r) + .05, -.45) * exp(-t / .35) * .16;
            int at = start + (int)(t * SR);
            double odd = uni(&r, 1.35, 1.9);
            for (int i = 0; at + i < n && i < 7 * d; i++)
                x[at + i] += a *
                             (sin(w * i) +
                              (f * odd < 13500 ? .5 * sin(odd * w * i) : 0)) *
                             exp(-i / d);
        }
        mix_rms(out, x, n, b->glass_db);
        free(x);
        free(y);
    }
    double shell = b->panel_db > -60 ? character.shell_db : b->wood_db;
    if (shell > -60) { /* a trunk is dull and big; a cone or a crate is small
                          and hollow */
        static const double trunk[5][2] = {
            {165, .07}, {262, .05}, {410, .035}, {690, .022}, {1150, .013}};
        static const double hollow[5][2] = {
            {310, .06}, {540, .05}, {905, .035}, {1480, .022}, {2300, .014}};
        const double(*m)[2] = strcmp(b->name, "tree") ? hollow : trunk;
        double *x = zeros(n);
        for (int k = 0; k < 5; k++)
            for (int p = 0; p < 4; p++)
                ring_mode(hit[p], x, n, m[k][0] * scale * uni(&r, .82, 1.18),
                          m[k][1] * uni(&r, .8, 1.2),
                          uni(&r, -1, 1) / (1 + .3 * k), .03, .03, 1);
        mix_rms(out, x, n, shell);
        free(x);
    }
    if (b->leaf_db > -60) {
        double *x = white(&r, n), *slow = wander(&r, n, 6, 40);
        filter(x, n, biquad(BP, 4200, .5, SR), 1);
        for (int i = start; i < n; i++) {
            double t = (double)(i - start) / SR;
            x[i] *=
                fmax(0, 1 + .6 * slow[i]) * (1 - exp(-t / .06)) * exp(-t / .22);
        }
        for (int i = 0; i < start; i++)
            x[i] = 0;
        mix_rms(out, x, n, b->leaf_db);
        free(x);
        free(slow);
    }

    if (b->top > 0)
        filter(out, n, biquad(LP, b->top, .6, SR), 1);

    double top = 0;
    for (int i = 0; i < n; i++)
        top = fmax(top, fabs(out[i]));
    for (int i = 0; i < n; i++)
        out[i] = tanh(b->drive * out[i] / top);
    finish_shot(argv[1], out, n, -2.2);
    return 0;
}
