/*
 * Who waits at each order and catches the box (DESIGN.md, "The customers"). A
 * picture only: it reads the world after each step, and the world never reads
 * it. No SDL.
 */
#ifndef PC_CUSTOMER_H
#define PC_CUSTOMER_H

#include "pc/people.h"
#include "pc/world.h"

/* The open orders, and those served that are still in sight. */
#define PC_MAX_CUSTOMERS (2 * PC_MAX_PIZZAS)
#define PC_CUSTOMER_REACH 6.5f /* px from the feet to the box that lands */

typedef enum PC_CUSTOMER_STATE {
    PC_CUSTOMER_WAITING,
    PC_CUSTOMER_CATCHING, /* a box is on its way */
    PC_CUSTOMER_HOLDING,
    PC_CUSTOMER_UNSERVED /* the order closed without a pizza */
} PC_CUSTOMER_STATE;

typedef struct PC_CUSTOMER {
    PC_PERSON person; /* its place, heading and kind; not alive: no one */
    PC_CUSTOMER_STATE state;
    bool beach;  /* with address, the order's place */
    int address;
    int towel;   /* in PC_BEACH.spots, whose own bather is not shown, or -1 */
    int steps;   /* holding the box, or with the player near */
    int column;  /* of person_<name>_catch.png */
} PC_CUSTOMER;

typedef struct PC_CUSTOMERS {
    PC_CUSTOMER all[PC_MAX_CUSTOMERS];
} PC_CUSTOMERS;

/* Once after each step of the world. Zero it to start. */
void pc_step_customers(PC_CUSTOMERS *customers, const PC_WORLD *w);

#endif
