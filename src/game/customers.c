/* The customers of the round: who waits where, and until when. */
#include <math.h>
#include <string.h>

#include "customer_internal.h"

static int choose_kind(const PC_STOP *stop, bool beach, int address)
{
    static const uint8_t doors[3] = {PC_PERSON_SHOPPER, PC_PERSON_PARASOL,
                                     PC_PERSON_STUDENT};

    if (!beach) {
        return doors[address % 3];
    }
    if (stop->park) {
        return address % 2 ? PC_PERSON_SUNHAT : PC_PERSON_STUDENT;
    }
    return address % 2 ? PC_PERSON_STRAWHAT : PC_PERSON_TWOPIECE;
}

static int find_towel(const PC_BEACH *beach, const float *at)
{
    int i;

    for (i = 0; i < beach->count; i++) {
        if (beach->spots[i].at[0] == at[0] && beach->spots[i].at[1] == at[1]) {
            return i;
        }
    }
    return -1;
}

/* The order's own: the one there already, or a new one. */
static void attend(PC_CUSTOMERS *customers, const PC_WORLD *w,
                   const PC_ORDER *order)
{
    const PC_STOP *stop = pc_get_order_stop(&w->stops, order);
    PC_CUSTOMER *c = NULL;
    int i;

    for (i = 0; i < PC_MAX_CUSTOMERS; i++) {
        PC_CUSTOMER *at = &customers->all[i];

        if (at->person.alive && at->beach == order->beach &&
            at->address == order->address) {
            c = at;
            break;
        }
        c = c == NULL && !at->person.alive ? at : c;
    }
    if (c == NULL || (c->person.alive && c->state == PC_CUSTOMER_WAITING)) {
        return;
    }
    memset(c, 0, sizeof(*c)); /* also of one who had ordered before */
    c->beach = order->beach;
    c->address = order->address;
    c->towel = order->beach ? find_towel(&w->people.beach, stop->door) : -1;
    c->person.alive = true;
    c->person.kind = (uint8_t)choose_kind(stop, order->beach, order->address);
    c->person.move = PC_MOVE_STAND;
    c->person.spot = UINT16_MAX; /* a bather without a towel */
    c->person.place[0] = c->person.before[0] = stop->door[0];
    c->person.place[1] = c->person.before[1] = stop->door[1];
}

void pc_step_customers(PC_CUSTOMERS *customers, const PC_WORLD *w)
{
    const PC_DELIVERY *d = &w->delivery;
    const float sight = pc_get_people_sight(&w->view);
    int i;

    for (i = 0; i < d->order_count && d->state == PC_JOB_DELIVERING; i++) {
        if (d->orders[i].open) {
            attend(customers, w, &d->orders[i]);
        }
    }
    for (i = 0; i < PC_MAX_CUSTOMERS; i++) {
        PC_CUSTOMER *c = &customers->all[i];

        if (!c->person.alive) {
            continue;
        }
        _pc_step_customer(c, w);
        /* Served or not, they stay until nobody sees them go. */
        if (c->state != PC_CUSTOMER_WAITING &&
            hypotf(c->person.place[0] - w->view.position[0],
                   c->person.place[1] - w->view.position[1]) > sight) {
            c->person.alive = false;
        }
    }
}
