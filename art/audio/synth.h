/*
 * What the three generators share. Everything is made at SR (3 x the output
 * rate) and brought down by a windowed sinc, so nothing folds back. A loop is
 * a ring: its events, noise and wander repeat every `n` samples, the filters
 * run over it several times and only the last pass is kept. The end then
 * leads into the start by construction, with no crossfade.
 */
#ifndef SYNTH_H
#define SYNTH_H
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OUT_RATE 32000
#define OVER 3
#define SR (OUT_RATE * OVER)
#define PI 3.14159265358979323846
#define PASSES 3

/* --- random numbers: splitmix64, the same on every machine --- */
typedef struct {
    uint64_t s;
} RNG;
static inline double rnd(RNG *r) /* 0..1 */
{
    uint64_t z = (r->s += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return (double)((z ^ (z >> 31)) >> 11) / 9007199254740992.0;
}
static inline double uni(RNG *r, double a, double b)
{
    return a + (b - a) * rnd(r);
}
static inline double gauss(RNG *r)
{
    double u = rnd(r) + 1e-300;
    return sqrt(-2.0 * log(u)) * cos(2.0 * PI * rnd(r));
}
static inline double *zeros(int n)
{
    return calloc((size_t)n, sizeof(double));
}
static inline double *white(RNG *r, int n)
{
    double *x = zeros(n);
    for (int i = 0; i < n; i++)
        x[i] = gauss(r);
    return x;
}
static inline double db(double x)
{
    return pow(10.0, x / 20.0);
}

/* --- biquads (the usual cookbook) --- */
typedef struct {
    double b0, b1, b2, a1, a2, x1, x2, y1, y2;
} BQ;
enum { LP, HP, BP };
static inline BQ biquad(int kind, double f, double q, double rate)
{
    double w = 2 * PI * f / rate, c = cos(w), al = sin(w) / (2 * q),
           a0 = 1 + al;
    BQ b = {0};
    if (kind == LP) {
        b.b0 = b.b2 = (1 - c) / 2;
        b.b1 = 1 - c;
    }
    if (kind == HP) {
        b.b0 = b.b2 = (1 + c) / 2;
        b.b1 = -(1 + c);
    }
    if (kind == BP) {
        b.b0 = al;
        b.b2 = -al;
    }
    b.b0 /= a0;
    b.b1 /= a0;
    b.b2 /= a0;
    b.a1 = -2 * c / a0;
    b.a2 = (1 - al) / a0;
    return b;
}
static inline double run(BQ *b, double x)
{
    double y = b->b0 * x + b->b1 * b->x1 + b->b2 * b->x2 - b->a1 * b->y1 -
               b->a2 * b->y2;
    b->x2 = b->x1;
    b->x1 = x;
    b->y2 = b->y1;
    b->y1 = y;
    return y;
}
/* Filters a ring (loop) or a plain buffer (passes = 1), in place. */
static inline void filter(double *x, int n, BQ b, int passes)
{
    double *y = zeros(n);
    for (int p = 0; p < passes; p++)
        for (int i = 0; i < n; i++)
            y[i] = run(&b, x[i]);
    memcpy(x, y, (size_t)n * sizeof *x);
    free(y);
}

/*
 * A pipe: a wave goes there and back in `delay` samples and returns scaled by
 * `reflect` (negative: open end) and dulled by a one-pole low-pass at `f`.
 */
static inline void pipe_ring(double *x, int n, int delay, double reflect,
                             double f, int passes)
{
    double *line = zeros(delay), *y = zeros(n), low = 0,
           k = 1 - exp(-2 * PI * f / SR);
    int at = 0;
    for (int p = 0; p < passes; p++)
        for (int i = 0; i < n; i++) {
            low += k * (line[at] - low);
            y[i] = x[i] + reflect * low;
            line[at] = y[i];
            at = (at + 1) % delay;
        }
    memcpy(x, y, (size_t)n * sizeof *x);
    free(line);
    free(y);
}

/*
 * A bank of ringing modes fed by `force`; adds to `out`. t60 in seconds.
 * bend(t) = 1 + drop * exp(-t / fall) multiplies every frequency (sheet metal
 * that is folding goes down in pitch); drop 0 for loops.
 */
static inline void ring_mode(const double *force, double *out, int n, double f,
                             double t60, double gain, double drop, double fall,
                             int passes)
{
    double re = 0, im = 0, r = exp(-6.9078 / (t60 * SR)), c = 0, s = 0;
    double scale = gain * (1 - r) *
                   40; /* louder when it rings shorter: same energy scale */
    for (int p = 0; p < passes; p++)
        for (int i = 0; i < n; i++) {
            double a, b;
            if (i % 32 == 0) {
                double w = 2 * PI * f * (1 + drop * exp(-i / (fall * SR))) / SR;
                c = r * cos(w);
                s = r * sin(w);
            }
            a = re * c - im * s + force[i];
            b = re * s + im * c;
            re = a;
            im = b;
            if (p == passes - 1)
                out[i] += scale * im;
        }
}

/* Slow random curve that closes on itself: rms 1, rates lo..hi in Hz. */
static inline double *wander(RNG *r, int n, double lo, double hi)
{
    double *x = zeros(n), sum = 0;
    int k0 = (int)fmax(1, ceil(lo * n / SR)),
        k1 = (int)fmax(k0, floor(hi * n / SR));
    for (int k = k0; k <= k1; k++) {
        double a = 1.0 / sqrt(k), ph = uni(r, 0, 2 * PI), w = 2 * PI * k / n;
        sum += a * a / 2;
        /* rotate instead of calling sin() per sample */
        double re = cos(ph) * a, im = sin(ph) * a, c = cos(w), s = sin(w);
        for (int i = 0; i < n; i++) {
            double t = re * c - im * s;
            x[i] += im;
            im = re * s + im * c;
            re = t;
        }
    }
    for (int i = 0; i < n; i++)
        x[i] /= sqrt(sum);
    return x;
}

static inline double rms(const double *x, int n)
{
    double s = 0;
    for (int i = 0; i < n; i++)
        s += x[i] * x[i];
    return sqrt(s / n);
}
static inline void mix_rms(double *out, const double *x, int n,
                           double level_db) /* x brought to rms = level */
{
    double g = db(level_db) / (rms(x, n) + 1e-30);
    for (int i = 0; i < n; i++)
        out[i] += g * x[i];
}

/* Down to OUT_RATE. wrap: the buffer is a ring. Returns n / OVER samples. */
static inline double *reduce(const double *x, int n, int wrap)
{
    enum { H = 96 };
    double h[2 * H + 1], sum = 0, *y = zeros(n / OVER), fc = 0.45 / OVER;
    for (int i = -H; i <= H; i++) {
        double w = 0.42 + 0.5 * cos(PI * i / H) + 0.08 * cos(2 * PI * i / H);
        sum += h[i + H] = w * (i ? sin(2 * PI * fc * i) / (PI * i) : 2 * fc);
    }
    for (int i = 0; i < n / OVER; i++)
        for (int k = -H; k <= H; k++) {
            int j = i * OVER + k;
            if (wrap)
                j = ((j % n) + n) % n;
            else if (j < 0 || j >= n)
                continue;
            y[i] += h[k + H] * x[j] / sum;
        }
    return y;
}

/* K weighting of ITU-R BS.1770, so that level is told as it is heard. */
static inline double k_level(const double *x, int n,
                             int wrap) /* LUFS, ungated, mono */
{
    double k = tan(PI * 1681.974450955533 / OUT_RATE),
           vh = db(3.999843853973347);
    double vb = pow(vh, 0.4996667741545416), q = 0.7071752369554196,
           a0 = 1 + k / q + k * k, s = 0;
    BQ a = {(vh + vb * k / q + k * k) / a0,
            2 * (k * k - vh) / a0,
            (vh - vb * k / q + k * k) / a0,
            2 * (k * k - 1) / a0,
            (1 - k / q + k * k) / a0,
            0,
            0,
            0,
            0};
    BQ b = biquad(HP, 38.13547087602444, 0.5003270373238773, OUT_RATE);
    for (int p = wrap ? 0 : 1; p < 2; p++) {
        s = 0;
        for (int i = 0; i < n; i++) {
            double y = run(&b, run(&a, x[i]));
            s += y * y;
        }
    }
    return -0.691 + 10 * log10(s / n + 1e-30);
}

/* 16-bit mono WAV, no dither: files must be the same on every run. */
static inline void save_wav(const char *path, const double *x, int n)
{
    FILE *f = fopen(path, "wb");
    uint32_t bytes = (uint32_t)n * 2, v;
    uint16_t w;
    if (!f) {
        perror(path);
        exit(1);
    }
#define U32(q) (v = (uint32_t)(q), fwrite(&v, 4, 1, f))
#define U16(q) (w = (uint16_t)(q), fwrite(&w, 2, 1, f))
    fwrite("RIFF", 4, 1, f);
    U32(36 + bytes);
    fwrite("WAVEfmt ", 8, 1, f);
    U32(16);
    U16(1);
    U16(1);
    U32(OUT_RATE);
    U32(OUT_RATE * 2);
    U16(2);
    U16(16);
    fwrite("data", 4, 1, f);
    U32(bytes);
    for (int i = 0; i < n; i++) {
        double s = floor(x[i] * 32767.0 + 0.5);
        U16((int16_t)(s > 32767 ? 32767 : s < -32768 ? -32768 : s));
    }
    fclose(f);
}

/*
 * Removes DC, sets the loudness, with a soft limit, and writes. TURN=k in the
 * environment starts the ring k places of `step` output samples later: the
 * coder errs differently at each start, so make_sounds.sh tries a few.
 */
static inline void finish_loop(const char *path, const double *big, int n,
                               double lufs, double ceiling_db, int step)
{
    double *y = reduce(big, n, 1), mean = 0, c = db(ceiling_db);
    n /= OVER;
    for (int i = 0; i < n; i++)
        mean += y[i] / n;
    for (int i = 0; i < n; i++)
        y[i] -= mean;
    for (int turn = 0; turn < 4;
         turn++) { /* the limit takes a little level: go round */
        double g = db(lufs - k_level(y, n, 1));
        for (int i = 0; i < n; i++) {
            double v = y[i] * g, a = fabs(v), knee = c * 0.7;
            y[i] =
                a <= knee
                    ? v
                    : copysign(
                          knee + (c - knee) * tanh((a - knee) / (c - knee)), v);
        }
    }
    if (getenv("TURN")) {
        double *z = zeros(n);
        long by = (long)atoi(getenv("TURN")) * step;
        for (int i = 0; i < n; i++)
            z[i] = y[(i + by) % n];
        memcpy(y, z, (size_t)n * sizeof *y);
        free(z);
    }
    save_wav(path, y, n);
    printf("%s: %d samples, %.3f s\n", path, n, (double)n / OUT_RATE);
    free(y);
}
static inline void finish_shot(const char *path, const double *big, int n,
                               double peak_db)
{
    double *y, top = 0, *x = zeros(n);
    int fade = n / 5;
    memcpy(x, big, (size_t)n * sizeof *x);
    filter(x, n, biquad(HP, 28, 0.707, SR), 1);
    y = reduce(x, n, 0);
    n /= OVER;
    fade = n / 5;
    for (int i = 0; i < fade; i++)
        y[n - 1 - i] *= 0.5 - 0.5 * cos(PI * i / fade); /* ends at zero */
    for (int i = 0; i < n; i++)
        top = fmax(top, fabs(y[i]));
    for (int i = 0; i < n; i++)
        y[i] *= db(peak_db) / top;
    save_wav(path, y, n);
    printf("%s: %d samples, %.3f s\n", path, n, (double)n / OUT_RATE);
    free(x);
    free(y);
}
#endif
