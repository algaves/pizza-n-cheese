/*
 * What happens to the pizzas, and the doors of the vans, once each.
 * delivery <out.wav> <load|deliver|lost|lost_sea|late|open|close|door_bell|
 * hand_bell|toss> <variant 1..>
 *
 * All of it is things that are really there: boxes of thick cardboard, coins,
 * the counter's bell, a kitchen timer, a latch, a door of sheet metal, the
 * chime of a house and a brass hand bell.
 * Cardboard is a dull, hollow knock with little over 2 kHz: more is dry paper.
 */
#include "noise.h"

typedef struct {
    double f, t60, gain;
} MODE;

/* One contact of `ms` on a thing that rings in these modes. */
static void strike(double *out, double at, double ms, double size,
                   const MODE *modes, int count, double pitch)
{
    double *force = zeros(n);
    const int from = (int)(at * SR), width = (int)(ms * .001 * SR) + 2;
    for (int i = 0; i < width && from + i < n; i++)
        force[from + i] = size * sin(PI * i / width);
    for (int k = 0; k < count; k++)
        ring_mode(force, out, n, modes[k].f * pitch * uni(&r, .97, 1.03),
                  modes[k].t60 * uni(&r, .85, 1.15), modes[k].gain, 0, 1, 1);
    free(force);
}

/* Noise of one colour that rises in `up` s and dies with `down` s. */
static void puff(double *out, double at, double f, double q, double up,
                 double down, double size)
{
    BQ colour = biquad(BP, f, q, SR), dull = biquad(LP, 2.5 * f, .6, SR);
    const int from = (int)(at * SR);
    for (int i = 0; from + i < n && i < (up + 7 * down) * SR; i++) {
        const double t = (double)i / SR;
        out[from + i] += size * run(&dull, run(&colour, gauss(&r))) *
                         fmin(1, t / up) * exp(-fmax(0, t - up) / down);
    }
}

/* A flat box of thick cardboard, with a pizza in it, comes down on another. */
static void box(double *out, double at, double size, double pitch)
{
    static const MODE card[] = {{118, .085, 1.0}, {187, .070, 1.0},
                                {305, .050, .8},  {470, .036, .6},
                                {760, .022, .4},  {1240, .014, .22}};
    double *x = zeros(n);
    strike(x, at, 3.2, 1, card, 6, pitch);
    mix_rms(out, x, n, 20 * log10(size) - 20);
    free(x);
    puff(out, at, 420 * pitch, .6, .002, .020, 1.6 * size); /* air under it */
    puff(out, at + .004, 1300 * pitch, .7, .001, .007, .5 * size);
}
/* A box pushed along the floor or another box. */
static void slide(double *out, double at, double length, double size)
{
    puff(out, at, uni(&r, 520, 640), .8, .6 * length, .22 * length, size);
}

/* The bell of a counter: a small steel dome, hardly out of tune. */
static void bell(double *out, double at, double note, double size, double ring)
{
    const MODE dome[] = {{note, ring, 1.0},
                         {note * 1.006, ring * .9, .5}, /* it beats slowly */
                         {note * 2.71, ring * .45, .45},
                         {note * 5.15, ring * .18, .16}};
    double *x = zeros(n);
    strike(x, at, .35, 1, dome, 4, 1);
    mix_rms(out, x, n, 20 * log10(size) - 20);
    free(x);
}

/* A coin on others or on a palm: thin, inharmonic, soon still. */
static void coin(double *out, double at, double size, double pitch)
{
    static const double part[5][3] = {{2350, .10, .9}, {3480, .12, 1.0},
                                      {4870, .08, .7}, {6400, .05, .35},
                                      {8300, .03, .15}};
    const int from = (int)(at * SR);
    for (int k = 0; k < 5; k++) {
        const double w = 2 * PI * part[k][0] * pitch * uni(&r, .96, 1.04) / SR,
                     d = part[k][1] * uni(&r, .5, 1.3) / 6.9 * SR * 2,
                     a = size * part[k][2] * uni(&r, .5, 1);
        for (int i = 0; from + i < n && i < 7 * d; i++)
            out[from + i] += a * sin(w * i) * exp(-i / d) * fmin(1, i / 15.);
    }
}

/* Something hard and small in a latch. */
static void click(double *out, double at, double size, double pitch)
{
    static const MODE iron[] = {{330, .035, .8},  {610, .030, 1.0},
                                {1120, .022, .8}, {1830, .016, .6},
                                {2900, .010, .35}};
    double *x = zeros(n);
    strike(x, at, .8, 1, iron, 5, pitch);
    mix_rms(out, x, n, 20 * log10(size) - 20);
    free(x);
}

/* --- the events --- */
static void load_pizzas(double *out)
{
    double at = .003;
    for (int k = 0; k < 3; k++) { /* each on a taller stack: a little higher */
        box(out, at, 1 - .12 * k, 1 + .07 * k);
        if (k < 2)
            slide(out, at + .055, .07, .22);
        at += uni(&r, .15, .19);
    }
    bell(out, at + .06, 1568, .85, .75);
}
static void deliver(double *out, int v)
{
    const int coins = 9 + 2 * (v % 2);
    double at = .20, *x = zeros(n);
    box(out, .003, .9, v > 1 ? .96 : 1.10); /* into the customer's hands */
    slide(out, .05, .09, .2);
    for (int k = 0; k < coins; k++) { /* poured, then the last few alone */
        coin(x, at, (k ? .55 : .9) + .4 * rnd(&r), uni(&r, .86, 1.12));
        at += k < coins - 3 ? uni(&r, .022, .055) : uni(&r, .07, .12);
    }
    filter(x, n, biquad(LP, 6000, .6, SR), 1);
    mix_rms(out, x, n, -21);
    free(x);
    for (int k = 0; k < 3; k++) /* the palm under them */
        puff(out, .20 + .11 * k, 480, .8, .003, .018, .25);
}
static void lose(double *out, int v)
{
    double *x = zeros(n), at = .003;
    for (int k = 0; k < 3; k++) { /* it tumbles over its corners */
        box(out, at, .75 - .15 * k + .1 * rnd(&r), uni(&r, .95, 1.3));
        puff(out, at + .01, 850, .7, .004, .025, .35);
        at += (v > 1 ? .118 : .13) + .02 * k;
    }
    /* and the pizza lands on its face: a wet slap with a dull floor */
    puff(out, at, 260, .7, .002, .034, 4.2);
    puff(out, at + .003, 900, .6, .002, .020, 2.2);
    puff(out, at + .035, 620, .9, .025, .045, .9); /* the cheese lets go */
    for (int k = 0; k < 7; k++)
        bubble(x, (int)((at + .03 + .16 * pow(rnd(&r), 1.5)) * SR),
               uni(&r, 3, 7), .1, uni(&r, .3, 1), 0);
    mix_rms(out, x, n, -32);
    free(x);
}
static void lose_at_sea(double *out)
{
    double *x = zeros(n);
    for (int k = 0; k < 3; k++) { /* boxes flop on the water, one by one */
        const double at = .003 + .21 * k + (k ? uni(&r, -.03, .03) : 0),
                     size = 1 - .22 * k;
        puff(out, at, 230, .7, .003, .045, 2.0 * size);
        puff(out, at + .006, 1150, .5, .006, .050, .75 * size);
        puff(out, at + .05, 1500, .5, .050, .090, .22 * size); /* drops */
        bubble(x, (int)((at + .07) * SR), 17 - 2.5 * k, .35, size, 0);
        for (int j = 0; j < 6; j++)
            bubble(x, (int)((at + .10 + .30 * rnd(&r)) * SR), uni(&r, 4, 10),
                   .2, .45 * size * rnd(&r), 0);
    }
    mix_rms(out, x, n, -23);
    free(x);
}
static void run_out(double *out)
{
    /* the kitchen timer: its last ticks, then a small bell that a hammer
     * rattles while the spring lasts, muffled by the case */
    static const MODE tin[] = {{540, .03, 1.0}, {1180, .02, .7}, {2100, .01, .3}};
    double *x = zeros(n), *y = zeros(n), at = .29;
    for (int k = 0; k < 2; k++)
        strike(x, .003 + .13 * k, .6, 1, tin, 3, k ? .92 : 1);
    mix_rms(out, x, n, -30);
    for (int k = 0; k < 13; k++) {
        const double note = k % 2 ? 988 : 932, a = 1 - .055 * k;
        const MODE small[] = {{note, .16, 1.0}, {note * 2.4, .09, .40},
                              {note * 4.3, .04, .12}};
        strike(y, at, .5, a * uni(&r, .85, 1.1), small, 3, 1);
        at += .038 + .0022 * k; /* the spring runs down */
    }
    mix_rms(out, y, n, -20);
    puff(out, at + .03, 210, .8, .002, .030, 1.4); /* and stops, dull */
    free(x);
    free(y);
}
static const MODE door[] = {{72, .13, .25},  {104, .12, .30}, {171, .10, 1.0},
                            {232, .075, 1.0}, {330, .055, .9}, {515, .038, .7},
                            {790, .026, .5},  {1260, .017, .3}};
static void open_door(double *out)
{
    double *x = zeros(n);
    click(out, .003, .55, 1.03);            /* the handle */
    click(out, .075, 1.0, .89);      /* the latch lets go */
    strike(x, .078, 5, 1, door, 8, 1.39); /* and the panel springs */
    mix_rms(out, x, n, -21);
    puff(out, .085, 520, .6, .020, .050, .50); /* the seal */
    slide(out, .16, .16, .16);                 /* the hinge, greased */
    click(out, .40, .30, .64);         /* its stop */
    free(x);
}
static void close_door(double *out)
{
    double *x = zeros(n);
    puff(out, .001, 330, .6, .003, .018, .9); /* the air before it */
    strike(x, .005, 3.6, 1, door, 8, 1.03);
    strike(x, .029, 3, .35, door, 8, 1.24); /* it bounces in its seal */
    mix_rms(out, x, n, -13);
    puff(out, .005, 260, .7, .002, .036, 2.2);
    click(out, .010, .75, .82);
    click(out, .046, .45, .98); /* the second tooth */
    for (int k = 0; k < 4; k++)         /* the window in its frame */
        click(out, .070 + .028 * k + .006 * rnd(&r), .10 / (1 + k), 1.3);
    free(x);
}

/* The chime of a house: a hammer on one bar, then on a lower one. */
static void door_bell(double *out)
{
    bell(out, .003, 659.3, .9, .75);
    bell(out, .34, 523.3, 1.0, .95);
}
/* A brass bell swung by its handle: the clapper hits one side, then the other. */
static void hand_bell(double *out)
{
    double at = .003;
    for (int k = 0; k < 7; k++) {
        const double note = k % 2 ? 1188 : 1175, size = .9 - .07 * k;
        const MODE brass[] = {{note, .42, 1.0},        {note * 1.012, .36, .6},
                              {note * 2.32, .24, .65}, {note * 3.86, .11, .3},
                              {note * 5.4, .05, .12}};
        double *x = zeros(n);
        strike(x, at, .3, 1, brass, 5, 1);
        mix_rms(out, x, n, 20 * log10(size * uni(&r, .8, 1.1)) - 20);
        free(x);
        at += uni(&r, .095, .12);
    }
}

/* A box thrown: the air it cuts, rising as it leaves and falling as it goes. */
static void toss(double *out)
{
    double *x = zeros(n);
    BQ dull = biquad(LP, 3200, .6, SR);
    BQ air = biquad(BP, 400, 1.4, SR);
    for (int i = 0; i < n; i++) {
        const double t = (double)i / n;
        if (i % 64 == 0) { /* the pitch moves, the filter's state stays */
            const BQ next = biquad(BP, 380 + 1500 * sin(PI * t), 1.4, SR);
            air.b0 = next.b0, air.b1 = next.b1, air.b2 = next.b2;
            air.a1 = next.a1, air.a2 = next.a2;
        }
        x[i] = run(&dull, run(&air, gauss(&r))) * pow(sin(PI * pow(t, .7)), 2);
    }
    mix_rms(out, x, n, -18);
    free(x);
    box(out, .001, .45, 1.35); /* it leaves the hand */
}

int main(int argc, char **argv)
{
    static const struct {
        const char *name;
        double seconds, drive;
        double top; /* Hz, a low-pass over it all */
    } events[] = {{"load", 1.35, 1.3, 7000},    {"deliver", 1.15, 1.3, 7000},
                  {"lost", .75, 1.6, 4500},     {"lost_sea", 1.20, 1.4, 4500},
                  {"late", 1.20, 1.2, 5000},    {"open", .60, 1.3, 5000},
                  {"close", .50, 1.6, 5000},
                  {"door_bell", 1.20, 1.2, 6000}, {"hand_bell", 1.10, 1.2, 7000},
                  {"toss", .40, 1.0, 5000}};
    int e = 0, v;
    double *out, most = 0;
    if (argc < 4)
        return 1;
    while (e < 10 && strcmp(argv[2], events[e].name))
        e++;
    if (e == 10)
        return 1;
    v = atoi(argv[3]);
    r.s = 12000 + 97 * (uint64_t)e + 7919 * (uint64_t)v;
    n = (int)(events[e].seconds * OUT_RATE) * OVER;
    out = zeros(n);
    switch (e) {
    case 0: load_pizzas(out); break;
    case 1: deliver(out, v); break;
    case 2: lose(out, v); break;
    case 3: lose_at_sea(out); break;
    case 4: run_out(out); break;
    case 5: open_door(out); break;
    case 6: close_door(out); break;
    case 7: door_bell(out); break;
    case 8: hand_bell(out); break;
    default: toss(out);
    }
    filter(out, n, biquad(LP, events[e].top, .6, SR), 1);
    for (int i = 0; i < n; i++)
        most = fmax(most, fabs(out[i]));
    for (int i = 0; i < n; i++)
        out[i] = tanh(events[e].drive * out[i] / most);
    finish_shot(argv[1], out, n, -2.2);
    return 0;
}
