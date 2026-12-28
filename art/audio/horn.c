/*
 * Horns, as steady loops: the game fades them in and out, for a tap or a long
 * note.   horn <out.wav> <van_a|van_b|van_c|car|diesel|boat|fire> <seconds>
 *
 * Two horns blow at once, as in any real vehicle. In each a coil pulls a steel
 * plate until it opens the circuit: a buzz at a steady pitch, with many
 * harmonics, that a small trumpet or a dish then colours.
 */
#include "synth.h"

typedef struct {
    const char *name;
    double low, high;      /* Hz: the two notes */
    double balance;        /* of the high one */
    double slope;          /* dB an octave: how fast its harmonics fade */
    double bell[3][3];     /* the trumpet: Hz, Q, gain */
    double drift, tremble; /* cents; part of the level */
    double air_db;         /* noise that the plate moves, under the note */
    double top;            /* Hz over which little is wanted */
} HORN;
/* clang-format off */
static const HORN table[] = {
    /* The delivery vans': a friendly pair of small trumpets (La Bola); a small,
       nasal one (La Caja); an old, round, deep one (La Nonna). Their names here
       are part of their random numbers. */
    {"van_a",  392, 494, .85, -5.0, {{ 880, 1.6, 1.0}, {1850, 2.2,  .9}, {3000, 2.0, .35}}, 5, .05, -34, 4200},
    {"van_b",  554, 659, .95, -5.5, {{1250, 2.5, 1.0}, {2500, 3.0,  .9}, {3700, 2.5, .40}}, 4, .03, -36, 5000},
    {"van_c",  294, 370, .80, -6.0, {{ 560, 1.3, 1.2}, {1200, 1.6,  .8}, {2300, 1.8, .25}}, 8, .09, -30, 3000},
    {"car",    420, 500, .90, -4.5, {{1000, 1.2,  .6}, {2300, 1.8,  .8}, {3500, 2.0, .35}}, 3, .03, -36, 4800},
    {"diesel", 277, 330, .90, -4.5, {{ 620, 1.4, 1.0}, {1500, 1.8,  .9}, {2600, 2.0, .40}}, 4, .05, -32, 3800},
    {"boat",   165, 208, .80, -5.0, {{ 370, 1.2, 1.0}, { 900, 1.5,  .8}, {1900, 1.6, .35}}, 6, .07, -26, 3000},
    /* two long trumpets on compressed air, a fifth apart: brassy, not deep only */
    {"fire",   208, 311, .85, -3.5, {{ 480, 1.0, 1.0}, {1300, 1.5,  .9}, {2400, 1.8, .45}}, 5, .06, -24, 3600}};
/* clang-format on */

/* What the trumpet does to a harmonic: a plain part, and its resonances. */
static double colour(const HORN *h, double f)
{
    double sum = .30;
    for (int k = 0; k < 3; k++) {
        const double q = h->bell[k][1], u = f / h->bell[k][0];
        sum += h->bell[k][2] / sqrt(1 + q * q * (u - 1 / u) * (u - 1 / u));
    }
    return sum / sqrt(1 + pow(f / h->top, 6));
}

/* One note: whole turns in the loop, so that it closes. */
static void blow(double *out, int n, RNG *r, const HORN *h, double note,
                 double part)
{
    enum { MOST = 60 };
    const double seconds = (double)n / SR,
                 f = floor(note * seconds + .5) / seconds;
    double *bend = wander(r, n, 1.5, 9), *level = wander(r, n, 2, 14),
           *air = white(r, n), gain[MOST], phase[MOST], loud = 0;
    int count = 0;
    while (count < MOST && (count + 1) * f < 13000) {
        const double k = count + 1;
        gain[count] = pow(k, h->slope / 6.02) * colour(h, k * f);
        phase[count] = -.18 * k * k / (1 + .08 * k) + uni(r, -.4, .4);
        loud += gain[count] * gain[count] / 2;
        count++;
    }
    filter(air, n, biquad(BP, 2.5 * f, .5, SR), PASSES);
    loud = sqrt(loud) * db(h->air_db) / rms(air, n);
    for (int i = 0; i < n; i++) {
        /* c cents of drift at some 4 Hz turn the phase by f c / 45000 */
        const double turn =
            2 * PI * (fmod(f * i / SR, 1) + f * h->drift * bend[i] / 45000);
        double y = loud * air[i];
        for (int k = 0; k < count; k++)
            y += gain[k] * sin((k + 1) * turn + phase[k]);
        out[i] += part * y * (1 + h->tremble * level[i]);
    }
    free(bend);
    free(level);
    free(air);
}

int main(int argc, char **argv)
{
    const HORN *h = NULL;
    RNG r = {311};
    double *out;
    int n;
    if (argc < 4)
        return 1;
    for (size_t i = 0; i < sizeof table / sizeof *table; i++)
        if (!strcmp(argv[2], table[i].name))
            h = &table[i];
    if (!h)
        return 1;
    for (const char *c = h->name; *c; c++)
        r.s = r.s * 131 + (unsigned char)*c;
    n = (int)(atof(argv[3]) * OUT_RATE) * OVER;
    out = zeros(n);
    blow(out, n, &r, h, h->low, 1);
    blow(out, n, &r, h, h->high, h->balance);
    finish_loop(argv[1], out, n, -20, -3, n / OVER / 17);
    return 0;
}
