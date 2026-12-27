/* The round: where its stops are, and loading, delivering and coming back. */
#include <math.h>
#include <string.h>

#include "check.h"
#include "pc/world.h"

#include "world_internal.h"

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world, other;
static char text[PC_MAX_LEVEL_BYTES];

static void load(PC_WORLD *w)
{
    char error[128] = "";
    FILE *file = fopen(PC_MAP_FILE, "rb");
    size_t size = 0;

    CHECK(file != NULL);
    if (file != NULL) {
        size = fread(text, 1, sizeof(text) - 1, file);
        fclose(file);
    }
    text[size] = '\0';
    CHECK(pc_parse_level(&level, text, error, sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
    pc_init_world(w);
    CHECK(pc_apply_level(w, &level, &network) == NULL);
}

/* Standing at a place for so many steps. */
static void stand(PC_WORLD *w, const PC_VEC2 at, int steps)
{
    static const PC_CONTROLS held = {.handbrake = true};
    const PC_VEC2 east = {1.0f, 0.0f};
    int i;

    _pc_stand_vehicle(&w->car, PC_PLAYER_KIND, at, east);
    for (i = 0; i < steps; i++) {
        pc_step_world(w, &held);
    }
}

static void test_stops(void)
{
    load(&world);
    CHECK(world.stops.base_count == 4);
    CHECK(world.stops.address_count == 256);
    CHECK(world.delivery.state == PC_JOB_TO_BASE);
}

static void test_round(void)
{
    const PC_DELIVERY *d = &world.delivery;
    const float *base;
    PC_VEC2 away, target;
    int i, j;

    load(&world);
    base = world.stops.bases[0].at;
    stand(&world, base, 2);
    CHECK(d->state == PC_JOB_LOADING);
    CHECK(d->pizzas == PC_VAN_PIZZAS);
    away[0] = base[0] + 100.0f;
    away[1] = base[1];
    stand(&world, away, 2);
    CHECK(d->state == PC_JOB_DELIVERING);
    CHECK(d->order_count == PC_VAN_PIZZAS);
    CHECK(pc_get_delivery_target(&world, target));
    for (i = 0; i < d->order_count; i++) {
        for (j = 0; j < i; j++) {
            CHECK(d->orders[i].address != d->orders[j].address);
        }
    }
    /* The same seed and the same way there: the same orders. */
    load(&other);
    stand(&other, base, 2);
    stand(&other, away, 2);
    for (i = 0; i < d->order_count; i++) {
        CHECK(other.delivery.orders[i].address == d->orders[i].address);
    }
    for (i = d->order_count - 1; i >= 0; i--) {
        stand(&world, world.stops.addresses[d->orders[i].address].at, 300);
        CHECK(d->delivered == PC_VAN_PIZZAS - i);
    }
    CHECK(d->pizzas == 0);
    CHECK(d->state == PC_JOB_TO_BASE);
}

int main(void)
{
    test_stops();
    test_round();
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
