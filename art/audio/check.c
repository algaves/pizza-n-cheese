/*
 * Measures a sound as the game will decode it (WAV, or OGG through the same
 * stb_vorbis as SDL_mixer). Exits 1 if a target is missed.
 *   check engine <file> <rpm>        check loop <file>      check squeal <file>
 *   check water <file>               the same, with slow waves in it
 *   check horn <file> <Hz> <Hz>      a steady chord of two notes
 *   check siren <file> <Hz> <Hz>     a note that goes between two
 *   check fall <file>                a shot with a longer tail
 *   check chime <file>               a shot with a bell in it
 *   check grain <file>               a loop, without the sound of paper
 *   check shot <file>                check pair <a> <b>     (difference of
 * variants) check shift <a> <ratio> <b>      a played at ratio against b made
 * at that speed, from [Hz] up check fade <a> <ratio a> <b> <ratio b>   level in
 * the middle of a crossfade check codec <made.wav> <decoded.ogg>     same
 * length, and no worse at the loop point any loop kind with CUT=50 in the
 * environment drops 50 samples: must fail
 */
#include "synth.h"
#include "character.h"
#define STB_VORBIS_MAX_CHANNELS 2
#define STB_FORCEINLINE inline
#define STBV_CDECL
#include "stb_vorbis.h"

static int bad;
static void gate(const char *name, double v, double lo, double hi,
                 const char *unit)
{
    int ok = v >= lo && v <= hi;
    printf("  %-34s %9.3f %-5s [%g .. %g] %s\n", name, v, unit, lo, hi,
           ok ? "ok" : "MISS");
    bad |= !ok;
}
static double *load(const char *path, int *n)
{
    size_t len = strlen(path);
    double *x;
    if (len > 4 && !strcmp(path + len - 4, ".ogg")) {
        int ch, rate, count;
        short *s;
        count = stb_vorbis_decode_filename(path, &ch, &rate, &s);
        if (count < 0 || ch != 1 || rate != OUT_RATE) {
            fprintf(stderr, "cannot read %s\n", path);
            exit(2);
        }
        x = zeros(count);
        *n = count;
        for (int i = 0; i < count; i++)
            x[i] = s[i] / 32768.0;
        free(s);
    } else {
        FILE *f = fopen(path, "rb");
        int16_t s;
        uint8_t head[44];
        if (!f || fread(head, 1, 44, f) != 44) {
            fprintf(stderr, "cannot read %s\n", path);
            exit(2);
        }
        fseek(f, 0, SEEK_END);
        *n = (int)((ftell(f) - 44) / 2);
        fseek(f, 44, SEEK_SET);
        x = zeros(*n);
        for (int i = 0; i < *n && fread(&s, 2, 1, f) == 1; i++)
            x[i] = s / 32768.0;
        fclose(f);
    }
    if (getenv("CUT"))
        *n -= atoi(getenv("CUT"));
    return x;
}
static void fft(double *re, double *im, int n)
{
    for (int i = 1, j = 0; i < n; i++) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j) {
            double t = re[i];
            re[i] = re[j];
            re[j] = t;
            t = im[i];
            im[i] = im[j];
            im[j] = t;
        }
    }
    for (int len = 2; len <= n; len <<= 1)
        for (int k = 0; k < len / 2; k++) {
            double c = cos(2 * PI * k / len), s = -sin(2 * PI * k / len);
            for (int i = k; i < n; i += len) {
                int j = i + len / 2;
                double a = re[j] * c - im[j] * s, b = re[j] * s + im[j] * c;
                re[j] = re[i] - a;
                im[j] = im[i] - b;
                re[i] += a;
                im[i] += b;
            }
        }
}
enum { F = 1 << 16 }; /* 0.49 Hz a bin */
/* Power spectrum of the sound (tiled if a loop), Hann window; sum is 1. */
static double *spectrum(const double *x, int n, int wrap)
{
    double *re = zeros(F), *im = zeros(F), sum = 0;
    for (int i = 0; i < F; i++)
        re[i] = (wrap    ? x[i % n]
                 : i < n ? x[i]
                         : 0) *
                (wrap ? 0.5 - 0.5 * cos(2 * PI * i / F) : 1);
    fft(re, im, F);
    for (int i = 0; i < F / 2; i++)
        sum += re[i] = re[i] * re[i] + im[i] * im[i];
    for (int i = 0; i < F / 2; i++)
        re[i] /= sum;
    free(im);
    return re;
}
static double band(const double *p, double lo, double hi)
{
    double s = 0;
    for (int i = (int)(lo * F / OUT_RATE);
         i < (int)(hi * F / OUT_RATE) && i < F / 2; i++)
        s += p[i];
    return s;
}
/* Mean and worst difference, dB, in steps of a third of an octave (bands w up
 * and w down), over those within 30 dB of the top. */
static void thirds(const double *a, double ratio, const double *b, double lo,
                   double w, double *mean, double *worst)
{
    double top = 0, sum = 0, offs = 0, d[40];
    int k = 0;
    for (double f = lo; f < 10000; f *= 1.259921)
        top = fmax(top, band(b, f / w, f * w));
    for (double f = lo; f < 10000; f *= 1.259921) {
        double u = band(a, f / w / ratio, f * w / ratio),
               v = band(b, f / w, f * w);
        if (v > top / 1000)
            offs += d[k++] = 10 * log10((u + 1e-12) / (v + 1e-12));
    }
    *worst = 0;
    for (int i = 0; i < k; i++) {
        double e = fabs(d[i] - offs / k);
        sum += e;
        *worst = fmax(*worst, e);
    }
    *mean = sum / k;
}
static double correlation(const double *a, const double *b, int n)
{
    double ma = 0, mb = 0, ab = 0, aa = 0, bb = 0;
    for (int i = 0; i < n; i++) {
        ma += a[i] / n;
        mb += b[i] / n;
    }
    for (int i = 0; i < n; i++) {
        ab += (a[i] - ma) * (b[i] - mb);
        aa += (a[i] - ma) * (a[i] - ma);
        bb += (b[i] - mb) * (b[i] - mb);
    }
    return ab / sqrt(aa * bb + 1e-30);
}
/*
 * The seam: what a 24-tap linear predictor cannot foresee just after the loop
 * point, as a percentile of the same measure at every other place.
 */
static int up(const void *a, const void *b)
{
    double d = *(const double *)a - *(const double *)b;
    return (d > 0) - (d < 0);
}
static double seam(const double *x, int n, double *ratio)
{
    enum { ORDER = 24, W = 24 };
    double r[ORDER + 1], a[ORDER + 1] = {1}, err, here = 0, *e = zeros(n);
    int less = 0, all = 0;
    double *seen = zeros(n / 12 + 1);
    for (int k = 0; k <= ORDER; k++) {
        r[k] = 0;
        for (int i = k; i < n; i++)
            r[k] += x[i] * x[i - k];
    }
    err = r[0] *= 1.000001;
    for (int k = 1; k <= ORDER; k++) {
        double c = r[k], t[ORDER + 1];
        for (int j = 1; j < k; j++)
            c += a[j] * r[k - j];
        c = -c / err;
        memcpy(t, a, sizeof t);
        for (int j = 1; j < k; j++)
            a[j] = t[j] + c * t[k - j];
        a[k] = c;
        err *= 1 - c * c;
    }
    for (int i = 0; i < n; i++)
        for (int k = 0; k <= ORDER; k++)
            e[i] += a[k] * x[(i - k + n) % n];
    for (int i = 0; i < W; i++)
        here = fmax(here, fabs(e[i]));
    for (int at = W * 2; at + W < n; at += W / 2) {
        double m = 0;
        for (int i = 0; i < W; i++)
            m = fmax(m, fabs(e[at + i]));
        seen[all++] = m;
        less += m < here;
    }
    qsort(seen, all, sizeof *seen, up);
    *ratio = here / seen[(int)(0.999 * all)];
    free(e);
    free(seen);
    return 100.0 * less / all;
}
/* Largest repeat of the level curve inside the loop, and its loudest event. */
static void repeats(const double *env, int k, int first, double *rho,
                    double *event)
{
    double *turned = zeros(k), mean = 0, top = 0;
    *rho = 0;
    for (int i = 0; i < k; i++) {
        mean += env[i] / k;
        top = fmax(top, env[i]);
    }
    for (int lag = first; lag <= k / 2; lag++) {
        for (int i = 0; i < k; i++)
            turned[i] = env[(i + lag) % k];
        *rho = fmax(*rho, correlation(env, turned, k));
    }
    *event = 20 * log10(top / mean);
    free(turned);
}
static double *levels(const double *x, int n, int k)
{
    double *e = zeros(k);
    for (int i = 0; i < k; i++) {
        int a = (int)((long)n * i / k), b = (int)((long)n * (i + 1) / k);
        e[i] = rms(x + a, b - a);
    }
    return e;
}
static void common(const double *x, int n, int wrap)
{
    double top = 0, mean = 0, *p = spectrum(x, n, wrap);
    int clip = 0;
    for (int i = 0; i < n; i++) {
        top = fmax(top, fabs(x[i]));
        mean += x[i] / n;
        clip += fabs(x[i]) > 0.999;
    }
    printf("  %d samples, %.4f s; share <150 %.0f%%, 150-500 %.0f%%, 500-2k "
           "%.0f%%, 2-6k %.0f%%, >6k %.1f%%\n",
           n, (double)n / OUT_RATE, 100 * band(p, 0, 150),
           100 * band(p, 150, 500), 100 * band(p, 500, 2000),
           100 * band(p, 2000, 6000), 100 * band(p, 6000, 16000));
    gate("peak", 20 * log10(top), wrap ? -14 : -4, wrap ? -2 : -0.5, "dBFS");
    gate("clipped samples", clip, 0, 0, "");
    gate("DC", 20 * log10(fabs(mean) + 1e-9), -200, -60, "dBFS");
    printf("  crest %.1f dB, rms %.1f dBFS, own K level %.1f LUFS\n",
           20 * log10(top / rms(x, n)), 20 * log10(rms(x, n)),
           k_level(x, n, wrap));
    if (wrap) {
        gate("loudness (K, ungated)", k_level(x, n, 1), -21, -19, "LUFS");
        double ratio, place = seam(x, n, &ratio);
        gate("seam against the 99.9% worst place", ratio, 0, 1, "");
        printf("  (louder than %.1f%% of the other places)\n", place);
    }
    free(p);
}
static double interp(const double *x, int n, double at) /* 4-point, on a ring */
{
    int i = (int)floor(at);
    double t = at - i, a = x[((i - 1) % n + n) % n], b = x[i % n],
           c = x[(i + 1) % n], d = x[(i + 2) % n];
    return b +
           0.5 * t *
               (c - a +
                t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
}

/*
 * Between paper and under water, both heard and not wanted. Dry clicks and a
 * steady hiss sound like paper; hardly anything over 2 kHz, as if under water.
 * How loud is it over 2.5 kHz in the quietest fifth of the 10 ms pieces, how
 * much is there over 2 kHz in clicks under 5 ms, against what rings from 150
 * to 900 Hz (whatever a window of 5 ms fits under is no click), and how much
 * of it all is over 2 kHz?
 */
static void paper(const double *x, int n)
{
    enum { MS = OUT_RATE / 1000, WIDE = 5 };
    double *high = zeros(n), *bright = zeros(n), *body = zeros(n);
    const int count = n / MS, pieces = count / 10;
    double *e = zeros(count), *least = zeros(count), *q = zeros(pieces),
           click = 0, all = 0;
    for (int i = 0; i < n; i++)
        high[i] = bright[i] = body[i] = x[i];
    for (int k = 0; k < 2; k++) {
        filter(bright, n, biquad(HP, 2000, .707, OUT_RATE), 2);
        filter(high, n, biquad(HP, 2500, .707, OUT_RATE), 2);
        filter(body, n, biquad(HP, 150, .707, OUT_RATE), 2);
        filter(body, n, biquad(LP, 900, .707, OUT_RATE), 2);
    }
    for (int i = 0; i < count; i++)
        for (int k = 0; k < MS; k++) {
            e[i] += bright[i * MS + k] * bright[i * MS + k];
            all += body[i * MS + k] * body[i * MS + k];
        }
    for (int i = 0; i < count; i++) {
        least[i] = e[i];
        for (int k = 1; k < WIDE; k++)
            least[i] = fmin(least[i], e[(i + k) % count]);
    }
    for (int i = 0; i < count; i++) {
        double under = 0;
        for (int k = 0; k < WIDE; k++)
            under = fmax(under, least[(i - k + count) % count]);
        click += e[i] - under;
    }
    for (int i = 0; i < pieces; i++)
        q[i] = rms(high + i * 10 * MS, 10 * MS);
    qsort(q, pieces, sizeof *q, up);
    gate("over 2.5 kHz in the quiet moments",
         20 * log10(q[pieces / 5] / rms(x, n)), -32, -17, "dB");
    gate("clicks against the body", 10 * log10(click / all), -21, -6, "dB");
    gate("over 2 kHz", 100 * pow(rms(bright, n) / rms(x, n), 2), 1.5, 18, "%");
}

/* The lowest and highest note of a siren, and that it is not shrill. */
static void sweep(const double *x, int n, double low, double high)
{
    enum { W = 2048, WIDE = W * 8 };
    double *re = zeros(WIDE), *im = zeros(WIDE), *p = spectrum(x, n, 1),
           least = 1e9, most = 0;
    for (int at = 0; at < n; at += W / 4) {
        int top = 0;
        memset(re, 0, WIDE * sizeof *re);
        memset(im, 0, WIDE * sizeof *im);
        for (int i = 0; i < W; i++)
            re[i] = x[(at + i) % n] * (0.5 - 0.5 * cos(2 * PI * i / W));
        fft(re, im, WIDE);
        for (int i = (int)(low * .93 * WIDE / OUT_RATE);
             i < high * 1.07 * WIDE / OUT_RATE; i++) {
            re[i] = re[i] * re[i] + im[i] * im[i];
            if (!top || re[i] > re[top])
                top = i;
        }
        least = fmin(least, (double)top * OUT_RATE / WIDE);
        most = fmax(most, (double)top * OUT_RATE / WIDE);
    }
    gate("lowest note / expected", least / low, .97, 1.04, "");
    gate("highest note / expected", most / high, .96, 1.03, "");
    gate("over 1 kHz", 100 * band(p, 1000, 16000), 10, 75, "%");
    gate("2 to 5 kHz (shrill)", 100 * band(p, 2000, 5000), 0, 20, "%");
    gate("over 6 kHz", 100 * band(p, 6000, 16000), 0, 1, "%");
    free(re);
    free(im);
    free(p);
}

int main(int argc, char **argv)
{
    const char *kind = argc > 2 ? argv[1] : "";
    int n, m;
    double *x, *y, a, b;
    if (argc < 3)
        return 2;
    x = load(argv[2], &n);
    printf("%s %s\n", kind, argv[2]);
    if (!strcmp(kind, "engine")) {
        double rpm = atof(argv[3]) * character.revs, fire = rpm / 30, best = -2,
               at = 0, *p, *env, half = 0, whole = 0;
        int cycles = (int)(n * rpm / 120 / OUT_RATE + 0.5);
        common(x, n, 1);
        p = spectrum(x, n, 1);
        y = zeros(n);
        for (int lag = (int)(OUT_RATE / fire / 1.45);
             lag < OUT_RATE / fire * 1.45; lag++) {
            for (int i = 0; i < n; i++)
                y[i] = x[(i + lag) % n];
            if ((a = correlation(x, y, n)) > best) {
                best = a;
                at = lag;
            }
        }
        gate("firing frequency found / expected", OUT_RATE / at / fire, 0.98,
             1.02, "");
        printf("  (%.2f Hz against %.2f, autocorrelation %.2f)\n",
               OUT_RATE / at, fire, best);
        for (int k = 1; k * fire / 4 < 1200;
             k++) /* tone at k half orders of the crank */
            *(k % 4 ? &half : &whole) +=
                band(p, k * fire / 4 - 1, k * fire / 4 + 1.5);
        gate("other orders against firing's", 10 * log10(half / whole), -30,
             -1.5, "dB");
        gate("above 150 Hz (small speakers)", 100 * band(p, 150, 16000), 35,
             100, "%");
        gate("above 6 kHz", 100 * band(p, 6000, 16000), 0.0, 5, "%");
        env = levels(x, n, cycles);
        repeats(env, cycles, 1, &a, &b);
        gate("repeat of cycle levels", a, -1, 0.6, "");
        gate("loudest cycle over the mean", b, 0.1, 3, "dB");
    } else if (!strcmp(kind, "loop") || !strcmp(kind, "rattle") ||
               !strcmp(kind, "grain") || !strcmp(kind, "squeal") ||
               !strcmp(kind, "water") || !strcmp(kind, "horn") ||
               !strcmp(kind, "siren")) {
        const int siren = !strcmp(kind, "siren"),
                  horn = !strcmp(kind, "horn"), waves = !strcmp(kind, "water");
        double *env, *p;
        int k = (int)(n / (0.02 * OUT_RATE));
        common(x, n, 1);
        env = levels(x, n, k);
        repeats(env, k, 8, &a, &b);
        if (waves) { /* a swell is like itself for a second or two */
            double none;
            env = levels(x, n, k / 10);
            repeats(env, k / 10, 13, &a, &none);
            gate("repeat of 0.2 s levels, from 2.6 s", a, -1, 0.7, "");
        } else if (!horn && !siren) /* a siren does repeat */
            gate("repeat of 20 ms levels", a, -1, 0.6, "");
        if (horn) { /* the two notes, and enough above them to be heard */
            p = spectrum(x, n, 1);
            for (int note = 3; note < 5 && note < argc; note++) {
                const double want = atof(argv[note]);
                int top = 0;
                for (int i = (int)(want * .93 * F / OUT_RATE);
                     i < want * 1.07 * F / OUT_RATE; i++)
                    if (!top || p[i] > p[top])
                        top = i;
                gate("note found / expected", (double)top * OUT_RATE / F / want,
                     .99, 1.01, "");
            }
            gate("over 1 kHz", 100 * band(p, 1000, 16000), 12, 75, "%");
            gate("over 6 kHz", 100 * band(p, 6000, 16000), 0, 2, "%");
        }
        if (siren)
            sweep(x, n, argc > 3 ? atof(argv[3]) : 0,
                  argc > 4 ? atof(argv[4]) : 0);
        gate("loudest 20 ms over the mean", b, 0,
             siren                                                       ? 4
             : horn                                                       ? 3
             : strcmp(kind, "rattle") && strcmp(kind, "grain") && !waves ? 9
                                                                         : 12,
             "dB");
        if (waves || !strcmp(kind, "grain"))
            paper(x, n);
        if (!strcmp(kind,
                    "squeal")) { /* where the tone is, 2048-point frames */
            double sum = 0, sq = 0, share = 0, all = 0;
            int frames = 0;
            enum { W = 2048 };
            p = spectrum(x, n, 1);
            for (int at = 0; at < n; at += W / 2) {
                double re[W * 4] = {0}, im[W * 4] = {0}, tot = 0;
                int top = 0;
                for (int i = 0; i < W; i++)
                    re[i] = x[(at + i) % n] * (0.5 - 0.5 * cos(2 * PI * i / W));
                fft(re, im, W * 4);
                for (int i = 0; i < W * 2; i++) {
                    re[i] = re[i] * re[i] + im[i] * im[i];
                    tot += re[i];
                }
                for (int i = 400 * W * 4 / OUT_RATE;
                     i < 1900 * W * 4 / OUT_RATE; i++)
                    if (re[i] > re[top] || !top)
                        top = i;
                a = 1200 * log2((double)top * OUT_RATE / (W * 4) / 440);
                sum += a;
                sq += a * a;
                frames++;
                a = 0;
                for (int i = top - 8; i <= top + 8; i++)
                    a += re[i];
                share += a / tot;
                all++;
            }
            a = sum / frames;
            gate("strongest tone, middle", 440 * pow(2, a / 1200),
                 700 * character.pitch, 1000 * character.pitch, "Hz");
            gate("its wandering, rms", sqrt(sq / frames - a * a), 25, 350,
                 "cents");
            gate("its share of a frame (whistle: 95)", 100 * share / all, 15,
                 60, "%");
            gate("energy 500-4000 Hz", 100 * band(p, 500, 4000), 70, 98, "%");
        }
    } else if (!strcmp(kind, "shot") || !strcmp(kind, "fall") ||
               !strcmp(kind, "chime")) {
        double loud = 0, tail;
        int at = 0, first = 0, w = OUT_RATE / 10, top = 0, d20 = 0;
        common(x, n, 0);
        for (int i = 0; i + w < n; i += w / 10)
            if (rms(x + i, w) > loud) {
                loud = rms(x + i, w);
                at = i;
            }
        for (int i = 0; i < n; i++)
            if (fabs(x[i]) > fabs(x[top]))
                top = i;
        while (first < n && fabs(x[first]) < fabs(x[top]) / 10)
            first++;
        for (int i = 0; i + w / 2 < n; i += w / 10)
            if (rms(x + i, w / 2) > loud / 10)
                d20 = i + w / 2;
        tail = rms(x + n - 320, 320);
        gate("onset (first 10% of the peak)", 1000.0 * first / OUT_RATE, 0, 8,
             "ms");
        gate("loudest 100 ms", 20 * log10(loud), -22, -8, "dBFS");
        printf("  it starts at %.0f ms; peak at %.0f ms\n",
               1000.0 * at / OUT_RATE, 1000.0 * top / OUT_RATE);
        gate("20 dB down after", 1000.0 * d20 / OUT_RATE, 80,
             strcmp(kind, "fall") ? 1200 : 1700, "ms");
        {
            double *p = spectrum(x, n, 0);
            gate("above 150 Hz (small speakers)", 100 * band(p, 150, 16000), 40,
                 100, "%");
            free(p);
        }
        gate("last 10 ms", 20 * log10(tail + 1e-9), -200, -60, "dBFS");
        /* a bell: a few bins hold the energy of what rings on after the blow */
        {
            double *p = spectrum(x + at + w, n - at - w, 0), s = 0,
                   all = band(p, 200, 16000);
            for (int i = 0; i < 200 * F / OUT_RATE; i++)
                p[i] = 0; /* the thud may have a pitch, the metal may not */
            for (int k = 0; k < 3; k++) {
                int t = 0;
                for (int i = 0; i < F / 2; i++)
                    if (p[i] > p[t])
                        t = i;
                for (int i = t - 6; i <= t + 6; i++)
                    if (i >= 0) {
                        s += p[i];
                        p[i] = 0;
                    }
            }
            gate("3 strongest tones over 200 Hz", 100 * s / all, 0,
                 strcmp(kind, "chime") ? 35 : 100, "%"); /* a bell may */
        }
    } else if (!strcmp(kind, "pair")) {
        double *p, *q, u, v;
        int k;
        double *e, *f;
        y = load(argv[3], &m);
        p = spectrum(x, n, 0);
        q = spectrum(y, m, 0);
        thirds(p, 1, q, 80, 1.122, &u, &v);
        k = (n < m ? n : m) / (OUT_RATE / 100);
        e = levels(x, k * (OUT_RATE / 100), k);
        f = levels(y, k * (OUT_RATE / 100), k);
        printf("  third octaves, mean difference %.1f dB; ", u);
        printf("  worst third %.1f dB\n", v);
        {
            double top = 0, sum = 0;
            int c = 0;
            for (int i = 0; i < k; i++)
                top = fmax(top, e[i]);
            for (int i = 0; i < k; i++)
                if (e[i] > top * db(-30)) {
                    sum += fabs(20 * log10((f[i] + 1e-6) / e[i]));
                    c++;
                }
            printf("10 ms levels, %.1f dB\n", sum / c);
            gate("the two together", u + sum / c, 3.5, 15, "dB");
        }
        k = n < m ? n : m;
        gate("waveform correlation", fabs(correlation(x, y, k)), 0, 0.4, "");
    } else if (!strcmp(kind, "codec")) {
        double all, *e, edge, worst = 0;
        int w = OUT_RATE / 100, more = 0, count = 0;
        y = load(argv[3], &m);
        gate("samples lost or added", m - n, 0, 0, "");
        if (m != n)
            return 1;
        e = zeros(n);
        for (int i = 0; i < n; i++)
            e[(i + w / 2) % n] =
                x[i] - y[i]; /* the loop point in the middle of place 0 */
        all = rms(e, n);
        edge = rms(e, w);
        for (int i = w; i + w <= n; i += w) {
            double v = rms(e + i, w);
            worst = fmax(worst, v);
            count++;
            more += v < edge;
        }
        printf("  coding error: %.1f dB under the sound; at the loop point "
               "%+.1f dB of the mean, worst elsewhere %+.1f\n",
               20 * log10(rms(x, n) / all), 20 * log10(edge / all),
               20 * log10(worst / all));
        gate("loop point against the worst place", edge / worst, 0, 1, "");
    } else if (!strcmp(kind, "shift")) {
        double r = atof(argv[3]), u, v;
        y = load(argv[4], &m);
        thirds(spectrum(x, n, 1), r, spectrum(y, m, 1),
               argc > 5 ? atof(argv[5]) : 80, 1.26, &u, &v);
        printf("  played at %.3f: third octaves off by %.1f dB in the mean, "
               "%.1f at worst\n",
               r, u, v);
        return 0;
    } else if (!strcmp(kind, "fade")) {
        double ra = atof(argv[3]), rb = atof(argv[5]), *u, *v, *w;
        int k = 3 * OUT_RATE;
        y = load(argv[4], &m);
        u = zeros(k);
        v = zeros(k);
        w = zeros(k);
        for (int i = 0; i < k; i++) {
            u[i] = interp(x, n, i * ra);
            v[i] = interp(y, m, i * rb);
            w[i] = 0.5 * (u[i] + v[i]);
        }
        a = 10 * log10((rms(u, k) * rms(u, k) + rms(v, k) * rms(v, k)) / 2);
        printf("  correlation %.2f; level in the middle, gains 0.5+0.5: %+.1f "
               "dB, 0.707+0.707: %+.1f dB\n",
               correlation(u, v, k), 20 * log10(rms(w, k)) - a,
               20 * log10(rms(w, k)) - a + 3.01);
        for (int i = 0; i < k; i++)
            w[i] = 0.5 *
                   (u[i] + interp(y, m, i * rb + m * 0.37)); /* out of phase */
        printf("  the same, out of phase: %+.1f dB with 0.5+0.5\n",
               20 * log10(rms(w, k)) - a);
        return 0;
    }
    printf("  %s\n", bad ? "MISSED A TARGET" : "all targets met");
    return bad;
}
