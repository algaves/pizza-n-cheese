/*
 * What touches the ground (and the wall), as loops.
 * tyres <out.wav> <squeal|roll|gravel|dirt|soft|
 *                  splash|scrape|rattle> [seconds] [A|B|C]
 * A to C: gravel and dirt, from darker to brighter; B if it is not said
 */
#include "synth.h"
#include "character.h"
#include "noise.h"

static void modes(double *out, const double *force, const double (*m)[3],
                  int count, double level)
{
    double *x = zeros(n),
           tune =
               m[0][0] < 100
                   ? 1
                   : character.grain; /* the casing of a rolling tyre stays */
    for (int i = 0; i < count; i++)
        ring_mode(force, x, n, m[i][0] * tune, m[i][1], m[i][2], 0, 1, PASSES);
    mix_rms(out, x, n, level);
    free(x);
}

/*
 * Rubber that sticks and slips. Each tyre: the tread is dragged along (slow
 * rise), lets go (fast fall, `slip` of the turn), at a pitch that wanders.
 */
static void squeal(double *out)
{
    static const double pitch[3] = {735, 812, 964}, part[3] = {1.0, 0.85, 0.6};
    static const double body[6][3] = {{235, .03, .5},   {690, .012, 1},
                                      {1130, .010, .9}, {1720, .008, .8},
                                      {2600, .006, .6}, {3900, .004, .35}};
    double *drag = zeros(n), *rough = zeros(n), *slow = wander(&r, n, 1.0, 7);
    double spring = floor(character.spring_hz * n / SR +
                          0.5); /* whole bounces in the loop */
    for (int t = 0; t < 3; t++) {
        double *bend = wander(&r, n, 0.4, 5), *shake = wander(&r, n, 25, 110),
               *amp = wander(&r, n, 1.5, 12);
        double *grit = wander(&r, n, 40, 160), *noise = white(&r, n), turns = 0,
               fix, ph = rnd(&r);
        filter(noise, n, biquad(BP, 2100, 0.5, SR), PASSES);
        for (int pass = 0; pass < 2;
             pass++) { /* first count the turns, then close on a whole number */
            fix = pass ? floor(turns + 0.5) / turns : 1;
            for (int i = 0; i < n; i++) {
                double cents =
                    character.wander * (65 * bend[i] + 32 * shake[i]) +
                    character.spring_cents *
                        sin(2 * PI * (spring * (double)i / n + 0.07 * t));
                double f =
                    fix * character.pitch * pitch[t] * pow(2, cents / 1200);
                double slip = 0.22 + 0.05 * grit[i], a, w;
                if (!pass) {
                    turns += f / SR;
                    continue;
                }
                ph += f / SR;
                ph -= floor(ph);
                a = part[t] * fmax(0.05, 1 + 0.45 * amp[i] + 0.25 * grit[i]);
                if (slip < 0.08)
                    slip = 0.08;
                w = ph < 1 - slip ? -1 + 2 * ph / (1 - slip)
                                  : 1 - 2 * (ph - 1 + slip) / slip;
                drag[i] += a * w;
                rough[i] +=
                    a * noise[i] *
                    (ph < 1 - slip ? 0.35 : 1.6); /* it tears while it slips */
            }
        }
        free(bend);
        free(shake);
        free(amp);
        free(grit);
        free(noise);
    }
    for (int i = 0; i < n; i++)
        drag[i] = 0.35 * drag[i];
    for (int i = 0; i < n; i++)
        out[i] = 0;
    {
        double *x = zeros(n);
        memcpy(x, drag, n * sizeof *x);
        filter(x, n, biquad(HP, 450, 0.7, SR), PASSES);
        mix_rms(out, x, n, -5);
        free(x);
    }
    modes(out, drag, body, 6, -3);
    mix_rms(out, rough, n, -5 + character.rubber_db);
    hiss(out, 1500, 0.35, -11 + character.rubber_db, slow, 0.3);
    hiss(out, 260, 0.6, -15 + character.rubber_db, slow, 0.4);
    filter(out, n, biquad(LP, character.tyre_top, 0.6, SR), PASSES);
}

int main(int argc, char **argv)
{
    const char *kind = argc > 2 ? argv[2] : "";
    double seconds = argc > 3 ? atof(argv[3]) : 2.5, *out, *slow, *g;
    const int step = argc > 4 ? argv[4][0] - 'A' : 1;
    n = (int)(seconds * OUT_RATE) * OVER;
    r.s = 77;
    for (const char *c = kind; *c; c++)
        r.s = r.s * 131 + (unsigned char)*c;
    out = zeros(n);
    slow = wander(&r, n, 0.8, 9);
    if (!strcmp(kind, "squeal"))
        squeal(out);
    else if (!strcmp(kind, "roll")) {
        static const double casing[4][3] = {
            {82, .05, .6}, {215, .03, .7}, {480, .015, .5}, {940, .008, .7}};
        g = grains(420, .0014, .2, slow, .2); /* tread blocks on the road */
        modes(out, g, casing, 4, 0);
        hiss(out, 480, .4, 0, slow, .15);
        hiss(out, 180, .6, -8 + character.bottom_db, slow, .15);
        hiss(out, 1300, .4, -5, slow, .2);
        slope(out, 1400);
        filter(out, n, biquad(LP, 6000, .6, SR), PASSES);
    } else if (!strcmp(kind, "gravel")) {
        /* stones that knock, and smaller ones that roll between them */
        static const CONTACT stone = {.0004, .0045, .022, .8},
                             chip = {.0003, .0022, .010, .6};
        static const double top[3] = {550, 1200, 2400};
        handfuls(out, 26, 7, 420, 1700, &stone, slow, .35, 0);
        handfuls(out, 60, 6, 1200, 4000, &chip, slow, .35, -5);
        swells(out, 190, 500, slow, -16);
        slope(out, top[step]);
        filter(out, n, biquad(LP, 8000, .6, SR), PASSES);
    } else if (!strcmp(kind, "dirt")) {
        /* clods that give way, what crumbles off them, and a little grit */
        static const CONTACT clod = {.0035, .013, .016, .35},
                             crumb = {.0018, .006, .010, .3},
                             grit = {.0006, .002, .006, .3};
        static const double top[3] = {500, 1200, 2800};
        handfuls(out, 22, 5, 260, 800, &clod, slow, .4, 0);
        handfuls(out, 50, 6, 600, 2200, &crumb, slow, .4, -4);
        handfuls(out, 28, 5, 1800, 4200, &grit, slow, .4, -14);
        swells(out, 160, 400, slow, -13);
        slope(out, top[step]);
        filter(out, n, biquad(LP, 7000, .6, SR), PASSES);
    } else if (!strcmp(kind, "soft")) {
        /* turf that tears in strokes, wet earth that sucks at the tread */
        static const CONTACT stalk = {.002, .009, .010, .25},
                             clod = {.004, .014, .018, .4};
        double *stroke = wander(&r, n, 3, 9);
        handfuls(out, 90, 6, 500, 2600, &stalk, stroke, .5, 0);
        handfuls(out, 18, 4, 220, 700, &clod, stroke, .4, -2);
        swells(out, 420, 1100, stroke, -8);
        bubbles(out, 20, 4, 10, stroke, .8, -14);
        arch(out, -12);
        slope(out, 1300);
        filter(out, n, biquad(LP, 7000, .6, SR), PASSES);
    } else if (!strcmp(kind, "splash")) {
        /* swashes that open and close, drops that fall back, some gurgling */
        static const CONTACT patter = {.0008, .004, .008, .25};
        double *swash = wander(&r, n, 1.5, 5);
        swells(out, 420, 1200, swash, 0);
        swells(out, 1500, 4500, swash, -6);
        handfuls(out, 60, 6, 900, 3500, &patter, swash, .7, -6);
        bubbles(out, 40, 2.5, 9, swash, .7, -8);
        arch(out, -12);
        slope(out, 2600);
        filter(out, n, biquad(LP, 8000, .6, SR), PASSES);
    } else if (!strcmp(kind, "scrape")) {
        double *grab = wander(&r, n, 12, 60), *x = white(&r, n);
        g = grains(600, .0005, .35, grab, .55);
        filter(x, n, biquad(LP, 2500, .6, SR), PASSES);
        for (int i = 0; i < n; i++)
            g[i] += .5 * x[i] * fmax(0, 1 + .5 * grab[i]);
        double *metal = zeros(n);
        int tones = (int)(46 * character.modes);
        for (int m = 0; m < tones;
             m++) { /* a wing and a door, held against the wall: short rings */
            double f = character.tin * 170 *
                       pow(42 / character.tin, (m + rnd(&r)) / tones);
            ring_mode(g, metal, n, f, .11 * character.ring * pow(f / 400, -.55),
                      uni(&r, .3, 1) * pow(f / 900, .25), 0, 1, PASSES);
        }
        mix_rms(out, metal, n, 0);
        hiss(out, 1300, .5, -11, grab, .5);
        hiss(out, 320, .6, -9 + character.bottom_db, slow, .3);
        slope(out, 2800);
        filter(out, n, biquad(LP, 8000, .6, SR), PASSES);
    } else if (!strcmp(kind, "rattle")) {
        static const double shield[7][3] = {{410, .03, .7},   {770, .03, 1},
                                            {1190, .025, .9}, {1880, .02, .8},
                                            {2950, .012, .6}, {4300, .008, .4},
                                            {6200, .005, .2}};
        static const double rod[3][3] = {
            {160, .02, 1}, {350, .015, .8}, {620, .01, .5}};
        g = grains(48, .0003, .35, slow, .4);
        modes(out, g, shield, 7, 0); /* heat shield */
        g = grains(20, .0012, .3, slow, .3);
        modes(out, g, rod, 3, -3); /* a loose bearing */
        hiss(out, 1400, .5, -16, slow, .4);
    } else
        return 1;
    finish_loop(argv[1], out, n, -20, -3, n / OVER / 17);
    return 0;
}
