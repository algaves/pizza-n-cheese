/*
 * An engine that starts, or stops, once.
 * start <out.wav> <start|stop> <a|b|c|d>        (delivery_a to _d, pc/fleet.h)
 *
 * The same cylinders, pipes and muffler as engine.c, but the crank turns at a
 * speed that changes. Starting: a solenoid, a small motor that whines as it
 * drags the pistons over each compression, a first burn, a flare. It fades out
 * while the game brings in the loop of the idle. Stopping: a last burn, then
 * the pistons only pump, slower, until one does not get over and rocks back.
 */
#include "synth.h"
#include "character.h"
#include "engines.h"

#define IDLE (850 * character.revs)

typedef struct {
    const char *name, *engine;
    double trim;          /* as the game's pitch of its loops */
    double crank, catches; /* rpm; s of the first burn */
    double teeth;         /* the motor's whine: teeth of the ring gear */
    double whine_db;      /* against the exhaust */
    double drag;          /* how far a compression slows it */
    double flare, settle; /* rpm at its highest; s to fall from it */
    double halt;          /* s that it takes to stop */
    double shake_db;      /* the body that rocks at the end */
} KEY;
/* clang-format off */
static const KEY keys[] = {
    /*         trim  crank catch teeth whine drag flare settle halt shake */
    {"a", "van", 1.00, 230, .56, 118, -5, .16, 1650, .22, .62, 0},  /* La Bola: brisk */
    {"b", "van",  .94, 165, .72, 112, -3.5, .30, 1450, .26, .78, 3},  /* La Nonna: old, slow, heavy */
    {"c", "van", 1.06, 210, .62, 124, -4, .20, 1700, .22, .56, 1},  /* La Caja */
    {"d", "car", 1.00, 265, .44, 126, -7, .12, 1800, .24, .55, -2}}; /* the sedan: quick, smooth */
/* clang-format on */

static double smooth(double a, double b, double x)
{
    const double t = fmin(1, fmax(0, (x - a) / (b - a)));
    return t * t * (3 - 2 * t);
}

/* Speed of the crank in rpm at second t; `angle` in degrees of it. */
static double turn(const KEY *k, int starting, double t, double angle)
{
    /* four compressions in 720 degrees */
    const double push = cos(2 * PI * angle / 180);
    if (starting) {
        const double slow = k->crank * smooth(.02, .10, t) * (1 - k->drag * push);
        const double up = smooth(k->catches, k->catches + .16, t),
                     past = fmax(0, t - k->catches - .16),
                     free_run = IDLE + (k->flare - IDLE) * exp(-past / k->settle);
        return slow + (free_run - slow) * up;
    } else {
        const double left = 1 - fmax(0, t - .07) / k->halt;
        return left > 0 ? IDLE * pow(left, .85) * (1 - .25 * (1 - left) * push)
                        : 0;
    }
}

/* Whether the cylinders burn at t, and how well: 0 none. */
static double burns(const KEY *k, int starting, double t)
{
    return starting ? (t < k->catches ? 0 : .7 + .3 * smooth(0, .2, t - k->catches))
                    : (t < .15 ? .8 - 4 * fmax(0, t - .05) : 0); /* the last ones weak */
}

static void blow(double *x, int n, int at, int width, double size)
{
    for (int i = 0; i < width && at + i < n; i++)
        if (at + i >= 0)
            x[at + i] += size * sin(PI * i / width);
}

/* The motor of the starter, and its pinion thrown back when the engine runs. */
static void whine(double *out, int n, RNG *r, const KEY *k, const double *rpm)
{
    double *x = zeros(n), *air = white(r, n), *y = zeros(n), ph = 0;
    const double off = k->catches + .07;
    for (int i = 0; i < n; i++) {
        const double t = (double)i / SR, past = fmax(0, t - off),
                     speed = t < off && rpm[i] < 1.5 * k->crank
                                 ? rpm[i]
                                 : 1.5 * k->crank * exp(-past / .16),
                     e = smooth(.018, .05, t) * exp(-past / .07);
        double s = 0;
        ph += speed * k->teeth / 60 / SR;
        ph -= floor(ph);
        for (int h = 1; h <= 7; h++)
            s += sin(2 * PI * h * ph + h * h) / pow(h, .9);
        x[i] = e * s * (1 + .25 * air[i] * .2);
        air[i] *= e * (.6 + .4 * speed / k->crank);
    }
    memcpy(y, x, (size_t)n * sizeof *y);
    filter(x, n, biquad(BP, 620, .8, SR), 1);
    filter(y, n, biquad(BP, 1500, 1.2, SR), 1);
    filter(air, n, biquad(BP, 1300, .6, SR), 1);
    for (int i = 0; i < n; i++)
        x[i] += .6 * y[i];
    mix_rms(x, air, n, 20 * log10(rms(x, n)) - 9);
    filter(x, n, biquad(LP, 3200, .6, SR), 1);
    mix_rms(out, x, n, k->whine_db);
    free(x);
    free(y);
    free(air);
}

int main(int argc, char **argv)
{
    const KEY *k = NULL;
    const ENGINE *e = NULL;
    int starting, n;
    RNG r;

    for (int i = 0; i < 4 && argc > 3; i++)
        if (!strcmp(argv[3], keys[i].name))
            k = &keys[i];
    if (!k)
        return 1;
    for (int i = 0; i < 3; i++)
        if (!strcmp(k->engine, engines[i].name))
            e = &engines[i];
    starting = !strcmp(argv[2], "start");
    r.s = 9000 + 131 * (uint64_t)(k - keys) + (uint64_t)starting;
    n = (int)((starting ? k->catches + .75 : k->halt + .38) * OUT_RATE) * OVER;

    double *rpm = zeros(n), *exhaust = zeros(n), *intake = zeros(n),
           *mech = zeros(n), *block = zeros(n), *out = zeros(n),
           *hiss = white(&r, n), *gas[4], angle = starting ? 60 : 100;
    int last_push = 0;
    for (int c = 0; c < 4; c++)
        gas[c] = zeros(n);
    for (int i = 0; i < n; i++) {
        const double t = (double)i / SR, was = angle;
        rpm[i] = k->trim * turn(k, starting, t, angle);
        angle += rpm[i] * 6 / SR;
        if (rpm[i] < 1)
            continue;
        const double deg = SR / (6 * fmax(rpm[i], 60)), /* samples a degree */
                     burn = burns(k, starting, t),
                     idle = fmin(1, rpm[i] / IDLE);
        for (int c = 0; c < 4; c++) {
            /* the exhaust valve opens: burnt gas, or only the air it held */
            if (floor((was - e->fire[c] - 130) / 720) !=
                floor((angle - e->fire[c] - 130) / 720)) {
                const double a = (1 + character.uneven * (e->strength[c] - 1)) *
                                 (1 + (.1 + .1 * starting) * gauss(&r)),
                             push = burn > 0 ? burn : .14 + .30 * idle,
                             rise = (burn > 0 ? .0004 : .0025) * SR,
                             fall = fmin(.012 * SR, fmax(.0016 * SR, 34 * deg));
                const int hump = (int)fmin(200 * deg, .09 * SR),
                          len = (int)(fall * 8) + hump;
                for (int j = 0; j < len && i + j < n; j++) {
                    const double p = push * (1 - exp(-j / rise)) * exp(-j / fall);
                    gas[c][i + j] +=
                        a * (p * (1 + .15 * hiss[i + j]) +
                             (j < hump ? .16 * push * sin(PI * j / hump) : 0));
                }
            }
            /* the piston pulls air in */
            if (floor((was - e->fire[c] - 370) / 720) !=
                floor((angle - e->fire[c] - 370) / 720)) {
                const int hump = (int)fmin(190 * deg, .08 * SR);
                for (int j = 0; j < hump && i + j < n; j++) {
                    const double s = sin(PI * j / hump);
                    intake[i + j] -= idle * s * s * (1 + .3 * hiss[i + j]);
                }
            }
            for (int v = 0; v < 3; v++) { /* two valves shut, the piston slaps */
                static const double when[3] = {345, 590, 8};
                if (floor((was - e->fire[c] - when[v]) / 720) !=
                    floor((angle - e->fire[c] - when[v]) / 720))
                    blow(mech, n, i, (int)((v < 2 ? .00012 : .0003) * SR),
                         sqrt(idle) * (1 + .35 * gauss(&r)));
            }
            /* over the top: the burn, or the push of the air, on the block */
            if (floor((was - e->fire[c]) / 720) !=
                floor((angle - e->fire[c]) / 720)) {
                blow(block, n, i, (int)((burn > 0 ? .004 : .009) * SR),
                     burn > 0 ? .5 + .3 * burn : .35);
                last_push = i;
            }
        }
    }

    for (int c = 0; c < 4; c++) {
        const int late = (int)(character.pipes * character.uneven *
                               e->runner[c] / 520 / k->trim * SR);
        pipe_ring(gas[c], n,
                  (int)(2 * character.pipes * e->runner[c] / 520 / k->trim * SR),
                  -.35 * character.reflect, 3500, 1);
        for (int i = late; i < n; i++)
            exhaust[i] += gas[c][i - late];
    }
    for (int i = 0; i < n; i++)
        exhaust[i] = tanh(character.squash * exhaust[i]);
    pipe_ring(exhaust, n,
              (int)(2 * character.pipes * e->front / 470 / k->trim * SR),
              -.55 * character.reflect, 1800, 1);
    double *box = zeros(n);
    memcpy(box, exhaust, (size_t)n * sizeof *box);
    filter(box, n, biquad(LP, e->muffler_cut * character.muffler * k->trim, .6, SR), 1);
    for (int m = 0; m < 3; m++) {
        double *room = zeros(n);
        memcpy(room, exhaust, (size_t)n * sizeof *room);
        filter(room, n,
               biquad(BP, e->chamber[m] * character.rooms * k->trim, 3, SR), 1);
        for (int i = 0; i < n; i++)
            box[i] += .9 * room[i];
        free(room);
    }
    for (int i = 0; i < n; i++)
        exhaust[i] = box[i] + .16 * exhaust[i];
    pipe_ring(exhaust, n,
              (int)(2 * character.pipes * e->tail / 420 / k->trim * SR),
              -.45 * character.reflect, 2500, 1);
    filter(exhaust, n, biquad(HP, character.bass, .5, SR), 1);
    mix_rms(out, exhaust, n, 0);

    for (int m = 0; m < 2; m++) {
        double *room = zeros(n);
        memcpy(room, intake, (size_t)n * sizeof *room);
        filter(room, n,
               biquad(BP, e->intake[m] * character.rooms * k->trim, 2.5, SR), 1);
        mix_rms(out, room, n, e->intake_db[0] + character.intake_db - 1);
        free(room);
    }
    {
        static const double head[5][3] = {{870, .010, .8}, {1320, .008, .9},
                                          {1910, .006, 1}, {2740, .005, .8},
                                          {3650, .004, .5}};
        static const double body[4][3] = {
            {74, .10, 1}, {128, .07, .9}, {205, .05, .7}, {430, .03, .4}};
        double *tick = zeros(n), *thump = zeros(n);
        for (int m = 0; m < 5; m++)
            ring_mode(mech, tick, n, head[m][0], head[m][1], head[m][2], 0, 1, 1);
        for (int m = 0; m < 4; m++)
            ring_mode(block, thump, n, body[m][0], body[m][1], body[m][2], 0, 1, 1);
        mix_rms(out, tick, n, e->mech_db[0] + character.mech_db + 1);
        mix_rms(out, thump, n, e->block_db[0] + character.block_db + 2);
        free(tick);
        free(thump);
    }

    /* what is not the engine: the solenoid or the key, and the last rocking */
    {
        double *click = zeros(n), *x = zeros(n);
        static const double iron[5][3] = {{190, .05, 1}, {420, .035, .9},
                                          {760, .025, .8}, {1350, .016, .6},
                                          {2300, .010, .35}};
        blow(click, n, (int)(.002 * SR), (int)(.0009 * SR), 1);
        if (starting)
            blow(click, n, (int)(.019 * SR), (int)(.0007 * SR), .7);
        for (int m = 0; m < 5; m++)
            ring_mode(click, x, n, iron[m][0], iron[m][1], iron[m][2], 0, 1, 1);
        mix_rms(out, x, n, starting ? -14 : -20);
        if (starting) {
            whine(out, n, &r, k, rpm);
        } else { /* it swings on its mounts: two dull knocks, the second less */
            double *rock = zeros(n);
            memset(x, 0, (size_t)n * sizeof *x);
            blow(rock, n, last_push + (int)(.045 * SR), (int)(.007 * SR), 1);
            blow(rock, n, last_push + (int)(.135 * SR), (int)(.008 * SR), .45);
            ring_mode(rock, x, n, 68 * k->trim, .16, 1, 0, 1, 1);
            ring_mode(rock, x, n, 121 * k->trim, .10, .9, 0, 1, 1);
            ring_mode(rock, x, n, 243 * k->trim, .06, .6, 0, 1, 1);
            ring_mode(rock, x, n, 515 * k->trim, .03, .3, 0, 1, 1);
            mix_rms(out, x, n, -9 + k->shake_db);
            free(rock);
        }
        free(click);
        free(x);
    }
    if (starting) /* it leaves the idle to the loop */
        for (int i = 0; i < n; i++)
            out[i] *= 1 - smooth(k->catches + .30, k->catches + .74, (double)i / SR);
    for (int i = 0; i < n; i++) /* and nothing before the key */
        out[i] *= smooth(0, .002, (double)i / SR);
    finish_shot(argv[1], out, n, -2.2);
    if (starting)
        printf("  the first burn at %.2f s\n", k->catches);
    return 0;
}
