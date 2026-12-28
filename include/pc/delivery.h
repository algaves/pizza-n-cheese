/*
 * The game's round: the player takes pizzas at a pizzeria and carries each to
 * a door (docs/plans/gameplay.md). World pixels, y down. No SDL.
 */
#ifndef PC_DELIVERY_H
#define PC_DELIVERY_H

#include <stdbool.h>
#include <stdint.h>

#include "pc/service.h"
#include "pc/types.h"

#define PC_MAX_BASES 8
#define PC_MAX_ADDRESSES 512
#define PC_MAX_PIZZAS 8
#define PC_MAX_BEACH_ORDERS 128
#define PC_OVEN_READY_STEPS 360 /* the sign blinks on once the batch is cooked */

/*
 * Where a van stands for a building: before its door, out to a lane. Pizzas
 * are taken on foot at the door.
 */
typedef struct PC_STOP {
    PC_SERVICE area; /* its kind is not used */
    PC_VEC2 at;      /* on that lane: where the guide leads */
    PC_VEC2 door;    /* just outside it: where one on foot stands */
    bool park;       /* of those in the open: on a park's or square's ground */
} PC_STOP;

/*
 * The pizzerias, the houses and the places in the open that order, found when
 * the level is applied. Those in the open are in `beaches`: the towels on the
 * beaches first, then the places in parks and squares (park). Their door is
 * where one waits, their at on the lane that one walks from, and their area is
 * not used.
 */
typedef struct PC_STOPS {
    int base_count, address_count;
    PC_STOP bases[PC_MAX_BASES];
    PC_STOP addresses[PC_MAX_ADDRESSES];
    int beach_count;
    PC_STOP beaches[PC_MAX_BEACH_ORDERS];
} PC_STOPS;

typedef enum PC_JOB_STATE {
    PC_JOB_NONE,      /* the level has no pizzeria or no address */
    PC_JOB_TO_BASE,   /* no pizzas: a pizzeria is where to go */
    PC_JOB_LOADING,   /* aboard, not yet gone from the pizzeria */
    PC_JOB_DELIVERING
} PC_JOB_STATE;

typedef struct PC_ORDER {
    int address; /* in PC_STOPS.addresses, or in beaches */
    bool beach;  /* in the open: to a towel, or into a park or square */
    bool open;
    int limit, left; /* steps: all it is given, and what remains */
} PC_ORDER;

/* A box thrown from the van, in the air; steps 0: none. */
typedef struct PC_TOSS {
    PC_VEC2 from, to;
    float from_z, to_z; /* px from the land */
    int age, steps;
    bool beach;
} PC_TOSS;

typedef struct PC_DELIVERY {
    PC_JOB_STATE state;
    int base;   /* the one loaded at last */
    int pizzas; /* aboard */
    int order_count;
    PC_ORDER orders[PC_MAX_PIZZAS];
    int drop_order, drop_steps; /* the one being handed over, and since when */
    int delivered, money;       /* since the start */
    /* The batch's steps in the oven, and those it needs: cooked from there. */
    int oven_age, oven_steps;
    uint32_t random;            /* of the orders alone */
    bool loaded, dropped, late, lost; /* in the last step */
    bool tossed;                      /* thrown from the van in it */
    bool rang, on_beach; /* one arrived in the last step, and where */
    bool horn;           /* was held */
    PC_TOSS tosses[PC_MAX_PIZZAS];
} PC_DELIVERY;

static inline const PC_STOP *pc_get_order_stop(const PC_STOPS *stops,
                                               const PC_ORDER *order)
{
    return order->beach ? &stops->beaches[order->address]
                        : &stops->addresses[order->address];
}

/*
 * No round, or one whose other pizzas wait in a van that he left: a pizzeria
 * gives, and the guide leads to one.
 */
static inline bool pc_is_empty_handed(const PC_DELIVERY *d)
{
    return d->state == PC_JOB_TO_BASE ||
           (d->state == PC_JOB_DELIVERING && d->pizzas == 0);
}

/* The open order with the least time left, or -1 if none is. */
int pc_get_delivery_order(const PC_DELIVERY *d);

#endif
