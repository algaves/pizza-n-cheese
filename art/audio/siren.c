/*
 * Sirens of the emergency vehicles, as loops of one or more whole rounds.
 *   siren <out.wav> <police|ambulance|fire> <seconds>
 *
 * Police: a wail that sweeps up quickly and down slowly, through a wide horn.
 * Ambulance: two small trumpets by turns, a fourth apart. Fire engine: a motor
 * turns a drum with slots that chop the air, and then lets it run down: low,
 * breathy, never still. Each has the retro voice of its trade, rounder than
 * life.
 */
#include "synth.h"

enum { SWEEP, TURNS, DRUM };

typedef struct {
    const char *name;
    int way;
    double low, high;  /* Hz */
    double round;      /* seconds from one low note to the next */
    double rise;       /* of the round, going up; TURNS: seconds of glide */
    double slope;      /* dB an octave: how fast its harmonics fade */
    double bell[3][3]; /* the horn: Hz, Q, gain */
    double under;      /* the drum's second row of slots, 5/6 of the pitch */
    double air_db;     /* noise, under the note */
    double drift;      /* cents */
    double top;        /* Hz over which little is wanted */
} SIREN;
/* clang-format off */
static const SIREN table[] = {
    {"police",    SWEEP, 560, 1120, 4.0, .38, -6.0, {{ 900, 0.7, .8}, {2000, 1.4, .5}, {3000, 2.0, .15}}, 0,   -34, 5, 3600},
    {"ambulance", TURNS, 466,  622, 1.0, .02, -6.0, {{1000, 1.3, .7}, {1900, 1.8, .7}, {2900, 2.0, .20}}, 0,   -34, 4, 3800},
    {"fire",      DRUM,  230,  440, 5.0, .48, -5.5, {{ 480, 0.8, .9}, {1100, 1.4, .6}, {2100, 1.8, .25}}, .45, -20, 9, 3200}};
/* clang-format on */

/* What the horn does to a harmonic: a plain part, and its resonances. */
static double colour(const SIREN *s, double f)
{
    double sum = .45;
    for (int k = 0; k < 3; k++) {
        const double q = s->bell[k][1], u = f / s->bell[k][0];
        sum += s->bell[k][2] / sqrt(1 + q * q * (u - 1 / u) * (u - 1 / u));
    }
    return sum / sqrt(1 + pow(f / s->top, 6));
}

/* Where the pitch is, 0 low to 1 high, t seconds into a round. */
static double place(const SIREN *s, double t)
{
    const double up = s->rise * s->round;
    if (s->way == TURNS) { /* low, high */
        const double half = s->round / 2, u = fmod(t, half) / s->rise,
                     v = u < 1 ? .5 - .5 * cos(PI * u) : 1;
        return t < half ? 1 - v : v;
    }
    if (s->way == SWEEP)
        return t < up ? .5 - .5 * cos(PI * t / up)
                      : .5 + .5 * cos(PI * (t - up) / (s->round - up));
    /* a motor that pulls less and less, then only friction */
    return t < up ? (1 - exp(-2.2 * t / up)) / (1 - exp(-2.2))
                  : (exp(-1.6 * (t - up) / (s->round - up)) - exp(-1.6)) /
                        (1 - exp(-1.6));
}

/* A note that follows pitch[], Hz: whole turns in the loop, so it closes. */
static void sing(double *out, int n, RNG *r, const SIREN *s,
                 const double *pitch, const double *air, double part)
{
    enum { MOST = 40, PIECE = 64 };
    double turns = 0, at = 0, phase[MOST], from[MOST], to[MOST], whole;
    for (int i = 0; i < n; i++)
        turns += pitch[i] / SR;
    whole = floor(turns + .5) / turns;
    for (int k = 0; k < MOST; k++)
        phase[k] = -.18 * (k + 1) * (k + 1) / (1 + .08 * (k + 1)) +
                   uni(r, -.4, .4);
    for (int i = 0; i < n; i++) {
        double y = 0;
        if (i % PIECE == 0)
            for (int k = 0; k < MOST; k++)
                for (int end = 0; end < 2; end++) {
                    const double f = pitch[(i + end * PIECE) % n] * (k + 1);
                    (end ? to : from)[k] =
                        f < 13000 ? pow(k + 1, s->slope / 6.02) * colour(s, f)
                                  : 0;
                }
        at = fmod(at + pitch[i] * whole / SR, 1);
        for (int k = 0; k < MOST && (from[k] > 0 || to[k] > 0); k++)
            y += (from[k] + (to[k] - from[k]) * (i % PIECE) / PIECE) *
                 sin((k + 1) * 2 * PI * at + phase[k]);
        /* the air goes through with each slot */
        y += air[i] * (s->way == DRUM ? .5 + .5 * sin(2 * PI * at) : 1);
        out[i] += part * y;
    }
}

int main(int argc, char **argv)
{
    const SIREN *s = NULL;
    RNG r = {4637};
    double *out, *pitch, *air, *bend, *level;
    int n;
    if (argc < 4)
        return 1;
    for (size_t i = 0; i < sizeof table / sizeof *table; i++)
        if (!strcmp(argv[2], table[i].name))
            s = &table[i];
    if (!s)
        return 1;
    for (const char *c = s->name; *c; c++)
        r.s = r.s * 131 + (unsigned char)*c;
    n = (int)(atof(argv[3]) * OUT_RATE) * OVER;
    out = zeros(n);
    pitch = zeros(n);
    air = white(&r, n);
    bend = wander(&r, n, 1, 6);
    level = wander(&r, n, 1, 9);
    filter(air, n, biquad(BP, 2.2 * s->high, .5, SR), PASSES);
    mix_rms(pitch, air, n, s->air_db);
    memcpy(air, pitch, (size_t)n * sizeof *air);
    for (int i = 0; i < n; i++)
        pitch[i] = s->low *
                   pow(s->high / s->low,
                       place(s, fmod((double)i / SR, s->round))) *
                   pow(2, s->drift * bend[i] / 1200);
    sing(out, n, &r, s, pitch, air, 1);
    if (s->under > 0) {
        for (int i = 0; i < n; i++)
            pitch[i] *= 5. / 6;
        sing(out, n, &r, s, pitch, air, s->under);
    }
    for (int i = 0; i < n; i++) {
        const double t = fmod((double)i / SR, s->round / 2);
        out[i] *= 1 + .05 * level[i];
        if (s->way == TURNS) /* one trumpet closes as the other opens */
            out[i] *= t < s->rise     ? .45
                      : t < 3 * s->rise
                          ? .45 + .55 * (.5 - .5 * cos(PI * (t / s->rise - 1) / 2))
                      : t > s->round / 2 - s->rise
                          ? .45 + .55 * (.5 + .5 * cos(PI * (t - s->round / 2 + s->rise) / s->rise))
                          : 1;
    }
    finish_loop(argv[1], out, n, -20, -3, n / OVER / 17);
    return 0;
}
