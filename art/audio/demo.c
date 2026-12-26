/*
 * A drive of 20.5 s mixed as the game does it (docs/plans/audio.md): start,
 * idle, the gears, cruise, letting go, braking, a handbrake slide, a light and
 * a heavy crash. To hear the sounds together without the game.
 *   demo <folder with the ogg files> <out.wav>     48 kHz, 16 bit
 */
#include "synth.h"
#define STB_FORCEINLINE inline
#define STBV_CDECL
#include "stb_vorbis.h"
#define OUT 48000

typedef struct {
    double *x;
    int n;
    double at, gain, pitch, now;
} VOICE;
typedef struct {
    double t, speed, throttle, slip;
} KEY; /* straight lines between */
static const KEY script[] = {
    {0.0, 0, 0, 0},      {2.5, 0, 0, 0},
    {2.6, 0, 1, 2.5},    {3.4, 5, 1, 0}, /* start, idle; pull away */
    {4.4, 9.6, 1, 0},    {6.0, 17, 1, 0},
    {8.6, 26, 1, 0},     {9.2, 27, 1, 0}, /* through the gears */
    {9.3, 27, .35, 0},   {11.5, 27, .35, 0},
    {11.6, 27, 0, 0},    {13.0, 24, 0, 0}, /* cruise; let go */
    {13.1, 24, -1, 5.5}, {14.8, 10, -1, 5},
    {14.9, 10, 0, 0},    {15.1, 10, .5, 1}, /* brake with squeal */
    {15.4, 10, .6, 7},   {16.7, 7, .6, 7.5},
    {17.0, 6, .3, 0}, /* handbrake slide */
    {17.29, 6, .3, 0},   {17.3, 5, 0, 0},
    {17.6, 5, .8, 0},    {18.69, 12, .8, 0}, /* light crash, then away */
    {18.7, 0, 0, 0},     {20.5, 0, 0, 0}};   /* heavy crash */

static double smooth(double a, double b, double x)
{
    double t = fmin(1, fmax(0, (x - a) / (b - a)));
    return t * t * (3 - 2 * t);
}
static double mix(double a, double b, double t)
{
    return a + (b - a) * t;
}
static double clamp(double x, double a, double b)
{
    return fmin(b, fmax(a, x));
}

static VOICE load(const char *dir, const char *name)
{
    char path[512];
    int ch, rate;
    short *s;
    VOICE v = {0};
    snprintf(path, sizeof path, "%s/%s.ogg", dir, name);
    v.n = stb_vorbis_decode_filename(path, &ch, &rate, &s);
    if (v.n <= 0 || rate != OUT_RATE) {
        fprintf(stderr, "cannot read %s\n", path);
        exit(1);
    }
    v.x = zeros(v.n);
    v.pitch = 1;
    for (int i = 0; i < v.n; i++)
        v.x[i] = s[i] / 32768.0;
    free(s);
    return v;
}
static double
next(VOICE *v, int loop) /* the pitch as SDL does: a rate cut to whole hertz */
{
    double y = 0, f;
    int i = (int)v->at, n = v->n;
    v->now += (v->gain - v->now) / (loop ? .05 * OUT : 1);
    if (!loop && v->at >= n - 3)
        return 0;
    f = v->at - i;
    {
        double a = v->x[(i + n - 1) % n], b = v->x[i], c = v->x[(i + 1) % n],
               d = v->x[(i + 2) % n];
        y = b +
            .5 * f *
                (c - a +
                 f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)));
    }
    v->at += floor(OUT_RATE * v->pitch) / OUT;
    if (loop && v->at >= n)
        v->at -= n;
    return y * v->now;
}

int main(int argc, char **argv)
{
    enum { IDLE, LOW, MID, HIGH, TOP, OFF_LOW, OFF_HIGH, ROLL, SQUEAL, LOOPS };
    static const char *names[LOOPS] = {
        "engine_van_idle",     "engine_van_low", "engine_van_mid",
        "engine_van_high",     "engine_van_top", "engine_van_off_low",
        "engine_van_off_high", "tyre_roll",      "tyre_squeal"};
    static const double made[7] = {850, 1250, 1850, 2700, 3900, 1900, 3600},
                        k[5] = {0, 480, 270, 180, 125};
    static const struct {
        double t;
        const char *name;
        double db;
    } shots[] = {{17.30, "crash_light_1", -12},
                 {18.70, "crash_heavy_1", 0},
                 {18.70, "thud_wall_1", -6},
                 {18.74, "glass_1", -8}};
    VOICE v[LOOPS], s[4];
    double rpm = 300, loaded = 0, shift = 0, duck = 1, *y;
    int gear = 1, n = (int)(20.5 * OUT), key = 0;
    if (argc < 3)
        return 1;
    for (int i = 0; i < LOOPS; i++)
        v[i] = load(argv[1], names[i]);
    for (int i = 0; i < 4; i++) {
        s[i] = load(argv[1], shots[i].name);
        s[i].gain = db(shots[i].db);
    }
    y = zeros(n);
    for (int i = 0; i < n; i++) {
        double t = (double)i / OUT;
        if (i % (OUT / 120) == 0) { /* one step of the game */
            const double dt = 1.0 / 120;
            double u, f, th, slip, want, target, x[4], left, on, off, split,
                heard;
            int braking;
            while (script[key + 1].t < t)
                key++;
            u = (t - script[key].t) / (script[key + 1].t - script[key].t);
            f = mix(script[key].speed, script[key + 1].speed, u);
            th = mix(script[key].throttle, script[key + 1].throttle, u);
            slip = mix(script[key].slip, script[key + 1].slip, u);
            braking = th < 0 && f > .5;
            want = braking ? 0 : fabs(th);
            loaded += (want - loaded) * dt / (want > loaded ? .06 : .12);
            target = clamp(
                fmax(k[gear] * f, gear == 1 ? mix(850, 2400, loaded) : 850),
                850, 5400);
            if (t < .5)
                target = 1500; /* it catches, then settles */
            rpm += clamp(target - rpm, (shift > 0 ? -9000 : -3500) * dt,
                         6000 * dt);
            shift -= dt;
            if (shift <= 0 && gear < 4 && rpm > mix(3000, 4500, loaded)) {
                gear++;
                shift = .35;
            } else if (shift <= 0 && gear > 1 &&
                       k[gear] * f < mix(1300, 2200, loaded)) {
                gear--;
                shift = .35;
            }
            heard = loaded * (shift > .23 ? .3 : 1);
            on = mix(.40, 1, heard);
            x[0] = smooth(950, 1150, rpm);
            x[1] = smooth(1400, 1650, rpm);
            x[2] = smooth(2050, 2450, rpm);
            x[3] = smooth(2950, 3550, rpm);
            left = 1;
            for (int j = 0; j < 4; j++) {
                v[j].gain = sqrt(left * (1 - x[j])) * (j ? on : .71);
                left *= x[j];
            }
            v[TOP].gain = sqrt(left) * on;
            off =
                (1 - smooth(.05, .3, heard)) * smooth(1500, 1900, rpm) * db(-4);
            split = smooth(2350, 2850, rpm);
            v[OFF_LOW].gain = off * sqrt(1 - split);
            v[OFF_HIGH].gain = off * sqrt(split);
            for (int j = 0; j < 7; j++) {
                v[j].pitch = rpm / made[j];
                v[j].gain *= db(-6) * duck * smooth(0, .3, t);
            }
            v[ROLL].gain = db(-16) * smooth(1.5, 25, f) * duck;
            v[ROLL].pitch = clamp(.6 + f / 37, .6, 1.5);
            v[SQUEAL].gain =
                db(-8) * (slip > 1.5 ? mix(.35, 1, smooth(1.5, 6, slip)) : 0) *
                smooth(1.5, 10, f + slip) * duck;
            v[SQUEAL].pitch =
                clamp(.85 + .035 * slip, .85, 1.3) * (braking ? .92 : 1);
            duck =
                t > 18.7 ? fmin(1, db(-4) + (t - 18.7) / .4 * (1 - db(-4))) : 1;
            if (getenv("TRACE") && i % (OUT / 4) == 0)
                printf("%5.2f s  %4.1f m/s  gear %d  %4.0f rpm  load %.2f\n", t,
                       f, gear, rpm, loaded);
        }
        for (int j = 0; j < LOOPS; j++)
            y[i] += next(&v[j], 1);
        for (int j = 0; j < 4; j++)
            if (t >= shots[j].t)
                y[i] += next(&s[j], 0);
        y[i] *= db(3); /* the player's whole mix, a little up */
        if (fabs(y[i]) > .65)
            y[i] = copysign(.65 + .2 * tanh((fabs(y[i]) - .65) / .2), y[i]);
    }
    save_wav(argv[2], y, n);
    {
        FILE *f = fopen(argv[2], "r+b");
        uint32_t r[2] = {OUT, OUT * 2};
        fseek(f, 24, SEEK_SET);
        fwrite(r, 4, 2, f);
        fclose(f);
    }
    return 0;
}
