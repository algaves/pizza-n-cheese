/* The orders' clocks, and what a pizza in time pays. */
#include "world_internal.h"

#define PRICE 10 /* for each pizza in time */
#define TIP 5    /* at most, by the share of the limit that was left */

int pc_get_delivery_order(const PC_DELIVERY *d)
{
    int i, least = -1;

    for (i = 0; i < d->order_count; i++) {
        if (d->orders[i].open &&
            (least < 0 || d->orders[i].left < d->orders[least].left)) {
            least = i;
        }
    }
    return least;
}

/* Out of time, an order closes and pays nothing: its pizza stays aboard. */
void _pc_run_clocks(PC_DELIVERY *d)
{
    int i;

    for (i = 0; i < d->order_count; i++) {
        PC_ORDER *order = &d->orders[i];

        if (order->open && --order->left <= 0) {
            order->open = false;
            d->late = true;
        }
    }
}

void _pc_pay_order(PC_DELIVERY *d, int order)
{
    PC_ORDER *o = &d->orders[order];

    o->open = false;
    d->money += PRICE + (o->limit > 0 ? TIP * o->left / o->limit : 0);
    d->pizzas--;
    d->delivered++;
    d->dropped = true;
}
