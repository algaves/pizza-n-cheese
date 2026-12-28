/* What a customer does: waves, holds the hands out, catches and holds a box. */
#include <math.h>

#include "customer_internal.h"

#define NEAR 200.0f       /* px to the player: they wave */
#define WAVE_EVERY 480    /* steps, four waves in each */
#define WAVES (8 * WAVE_STEPS)
#define WAVE_STEPS 36
#define HANDS 30.0f       /* px to the courier on foot: both hands out */
#define AT_DOOR 16.0f     /* px: he has just handed it over there */
#define REACH_STEPS 16    /* the last of the flight, reaching up */
#define CAUGHT_STEPS 10   /* the box at arm's length, */
#define WEIGHT_STEPS 20   /* and its weight taken */
#define LOOK_STEPS 180    /* at the pizza, then at the player */
#define DEGREES (180.0f / 3.14159265f)

static bool has_open_order(const PC_DELIVERY *d, const PC_CUSTOMER *c)
{
    int i;

    for (i = 0; i < d->order_count; i++) {
        if (d->orders[i].open && d->orders[i].beach == c->beach &&
            d->orders[i].address == c->address) {
            return true;
        }
    }
    return false;
}

static const PC_TOSS *find_toss(const PC_DELIVERY *d, const PC_PERSON *p)
{
    int i;

    for (i = 0; i < PC_MAX_PIZZAS; i++) {
        const PC_TOSS *toss = &d->tosses[i];

        if (toss->steps > 0 && toss->to[0] == p->place[0] &&
            toss->to[1] == p->place[1]) {
            return toss;
        }
    }
    return NULL;
}

/* The order closed: a box is on its way, was handed over, or never comes. */
static void close_order(PC_CUSTOMER *c, const PC_WORLD *w, float away)
{
    const PC_DELIVERY *d = &w->delivery;

    c->steps = 0;
    c->state = PC_CUSTOMER_UNSERVED;
    if (find_toss(d, &c->person) != NULL) {
        c->state = PC_CUSTOMER_CATCHING;
    } else if (d->dropped && !d->tossed && pc_is_on_foot(w) &&
               away <= AT_DOOR) {
        c->state = PC_CUSTOMER_HOLDING;
        c->steps = CAUGHT_STEPS; /* from hand to hand */
    }
}

/* Waiting: they wave at who comes, and hold their hands out to the courier. */
static int wait(PC_CUSTOMER *c, const PC_WORLD *w, float away)
{
    int phase;

    if (away > NEAR) {
        c->steps = 0;
        return 0;
    }
    if (pc_is_on_foot(w) && away <= HANDS && w->delivery.pizzas > 0) {
        return 2;
    }
    phase = c->steps++ % WAVE_EVERY;

    return phase < WAVES && phase / WAVE_STEPS % 2 == 0;
}

static int hold(PC_CUSTOMER *c)
{
    const int since = c->steps++ - CAUGHT_STEPS - WEIGHT_STEPS;

    return since < -WEIGHT_STEPS ? 4
           : since < 0           ? 5
                                 : 6 + since / LOOK_STEPS % 2;
}

void _pc_step_customer(PC_CUSTOMER *c, const PC_WORLD *w)
{
    PC_PERSON *p = &c->person;
    const PC_TOSS *toss;
    PC_VEC2 player;
    float dx, dy, away;

    pc_get_player_place(w, player);
    dx = player[0] - p->place[0];
    dy = player[1] - p->place[1];
    away = hypotf(dx, dy);
    if (c->state == PC_CUSTOMER_WAITING &&
        !has_open_order(&w->delivery, c)) {
        close_order(c, w, away);
    }
    /* From the throw on they look where the box came from. */
    if ((c->state == PC_CUSTOMER_WAITING ||
         c->state == PC_CUSTOMER_UNSERVED) &&
        away > 1.0f) {
        p->heading = atan2f(dy, dx) * DEGREES;
    }
    toss = find_toss(&w->delivery, p);
    if (c->state == PC_CUSTOMER_CATCHING && toss == NULL) {
        c->state = PC_CUSTOMER_HOLDING;
    }
    switch (c->state) {
    case PC_CUSTOMER_WAITING:
        c->column = wait(c, w, away);
        break;
    case PC_CUSTOMER_CATCHING:
        p->heading = atan2f(toss->from[1] - toss->to[1],
                            toss->from[0] - toss->to[0]) *
                     DEGREES;
        c->column = toss->steps - toss->age <= REACH_STEPS ? 3 : 2;
        break;
    case PC_CUSTOMER_HOLDING:
        c->column = hold(c);
        break;
    default:
        c->column = 0;
        break;
    }
}
