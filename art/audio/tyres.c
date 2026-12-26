/*
 * What touches the ground (and the wall), as loops.
 * tyres <out.wav> <squeal|roll|gravel|soft|splash|scrape|rattle> [seconds]
 */
#include "synth.h"
#include "character.h"

static RNG r;
static int n;

/* Band noise whose level follows a curve; `depth` 0 is steady. */
static void hiss(double *out, double f, double q, double level,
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
static double *grains(double per_second, double width, double tail,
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
            {82, .05, 1}, {215, .03, .7}, {480, .015, .5}, {940, .008, .7}};
        g = grains(900, .0006, .3, slow,
                   .2); /* tread blocks and grit on the road */
        modes(out, g, casing, 4, 0);
        hiss(out, 850, .6, -3, slow, .12);
        hiss(out, 180, .6, -5 + character.bottom_db, slow, .15);
        hiss(out, 2600, .5, -14, slow, .15);
    } else if (!strcmp(kind, "gravel")) {
        static const double stone[6][3] = {
            {620, .006, .5},  {1350, .004, .8}, {2300, .003, 1},
            {3400, .003, .9}, {5200, .002, .6}, {7600, .0015, .35}};
        static const double pan[4][3] = {
            {190, .03, 1}, {330, .025, .8}, {760, .015, .5}, {1240, .01, .3}};
        g = grains(1100, .00018, .45, slow, .35);
        modes(out, g, stone, 6, 0); /* stones against stones */
        g = grains(26, .0006, .5, slow, .4);
        modes(out, g, pan, 4, -8); /* a few against the floor pan */
        hiss(out, 420, .5, -5 + character.bottom_db, slow, .35);
        hiss(out, 2400, .5, -9, slow, .35);
    } else if (!strcmp(kind, "soft")) {
        static const double clod[4][3] = {
            {140, .02, 1}, {260, .015, .9}, {520, .008, .5}, {900, .005, .25}};
        g = grains(170, .0022, .45, slow, .5);
        modes(out, g, clod, 4, -4 + character.bottom_db);
        g = grains(2600, .0002, .35, slow, .5);
        filter(g, n, biquad(BP, 2800, .5, SR), PASSES);
        mix_rms(out, g, n, -5);
        hiss(out, 700, .4, -3, slow, .45);
        hiss(out, 3600, .5, -10, slow, .4);
    } else if (!strcmp(kind, "splash")) {
        /* a sheet of water thrown up, and bubbles: each closes, rising a little
         */
        hiss(out, 900, .35, 0, slow, .45);
        hiss(out, 3300, .45, -4, slow, .5);
        hiss(out, 240, .6, -7 + character.bottom_db, slow, .4);
        g = zeros(n);
        for (int k = 0; k < (int)(150 * seconds); k++) {
            int at = (int)(rnd(&r) * n), len = (int)(uni(&r, .012, .05) * SR);
            double f = character.grain * 380 * pow(6.5, rnd(&r)),
                   a = pow(rnd(&r) + .05, -.4), ph = 0;
            for (int i = 0; i < len; i++) {
                ph += 2 * PI * f * (1 + .25 * i / len) / SR;
                g[(at + i) % n] += a * sin(ph) * exp(-5.0 * i / len) *
                                   fmin(1, i / (.0008 * SR));
            }
        }
        mix_rms(out, g, n, -7);
    } else if (!strcmp(kind, "scrape")) {
        double *grab = wander(&r, n, 12, 60), *x = white(&r, n);
        g = grains(1500, .00025, .5, grab, .55);
        for (int i = 0; i < n; i++)
            g[i] += .22 * x[i] * fmax(0, 1 + .5 * grab[i]);
        double *metal = zeros(n);
        int tones = (int)(46 * character.modes);
        for (int m = 0; m < tones;
             m++) { /* a wing and a door, held against the wall: short rings */
            double f = character.tin * 170 *
                       pow(42 / character.tin, (m + rnd(&r)) / tones);
            ring_mode(g, metal, n, f, .07 * character.ring * pow(f / 400, -.55),
                      uni(&r, .3, 1) * pow(f / 900, .25), 0, 1, PASSES);
        }
        mix_rms(out, metal, n, 0);
        hiss(out, 2700, .5, -7, grab, .5);
        hiss(out, 320, .6, -9 + character.bottom_db, slow, .3);
        filter(out, n, biquad(LP, 7500, .6, SR), PASSES);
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
