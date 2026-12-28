/* The round: where its stops are, and loading, delivering and coming back. */
#include <math.h>
#include <string.h>

#include "check.h"
#include "pc/van.h"
#include "pc/world.h"

#include "mark_fade.h"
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
    w->delivery.oven_age = w->delivery.oven_steps; /* cooked, for the others */
}

/* Standing at a place for so many steps. */
static void stand(PC_WORLD *w, const PC_VEC2 at, int steps)
{
    static const PC_CONTROLS held = {.handbrake = true};
    const PC_VEC2 east = {1.0f, 0.0f};
    int i;

    _pc_stand_vehicle(&w->car, PC_PLAYER_KIND, at, east);
    for (i = 0; i < steps; i++) {
        pc_step_world(w, &(PC_INPUT){.controls = held});
    }
}

/* One press of the horn, the van standing at a place. */
static void honk(PC_WORLD *w, const PC_VEC2 at)
{
    static const PC_CONTROLS horn = {.handbrake = true, .horn = true};
    int i;

    stand(w, at, 1);
    for (i = 0; i < 30; i++) {
        pc_step_world(w, &(PC_INPUT){.controls = horn});
    }
}

/* Out of the van, waiting at a pizzeria's door or an order's. */
static void wait_at(PC_WORLD *w, const PC_VEC2 door, int steps)
{
    static const PC_CONTROLS idle;
    PC_PERSON *p = &w->walker.person;
    int i;

    w->walker.seat = PC_SEAT_ON_FOOT;
    p->alive = true;
    p->kind = PC_PERSON_COURIER_WOMAN;
    p->state = PC_PERSON_WALKING;
    p->place[0] = p->before[0] = door[0];
    p->place[1] = p->before[1] = door[1];
    for (i = 0; i < steps; i++) {
        pc_step_world(w, &(PC_INPUT){.controls = idle});
    }
}

static void test_stops(void)
{
    load(&world);
    CHECK(world.stops.base_count == 4);
    CHECK(world.stops.address_count == 256);
    CHECK(world.stops.beach_count >= 20);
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
    stand(&world, base, 2); /* the van takes none */
    CHECK(d->state == PC_JOB_TO_BASE);
    wait_at(&world, world.stops.bases[0].door, 2);
    CHECK(d->state == PC_JOB_LOADING);
    CHECK(d->pizzas == 3);
    away[0] = base[0] + 200.0f;
    away[1] = base[1];
    world.walker.seat = PC_SEAT_DRIVING;
    world.walker.person.alive = false;
    stand(&world, away, 2);
    CHECK(d->state == PC_JOB_DELIVERING);
    CHECK(d->order_count == 3);
    CHECK(pc_get_delivery_target(&world, target));
    for (i = 0; i < d->order_count; i++) {
        for (j = 0; j < i; j++) {
            CHECK(d->orders[i].address != d->orders[j].address);
        }
    }
    /* The same seed and the same way there: the same orders. */
    load(&other);
    wait_at(&other, other.stops.bases[0].door, 2);
    other.walker.seat = PC_SEAT_DRIVING;
    other.walker.person.alive = false;
    stand(&other, away, 2);
    for (i = 0; i < d->order_count; i++) {
        CHECK(other.delivery.orders[i].address == d->orders[i].address);
        CHECK(i == 0 || d->orders[i].limit > d->orders[i - 1].limit);
    }
    CHECK(pc_get_delivery_order(d) >= 0);
    /* From the van with its horn, and on foot at the door. */
    for (i = d->order_count - 1; i >= 0; i--) {
        const PC_STOP *stop = pc_get_order_stop(&world.stops, &d->orders[i]);

        if (i > 0 && !d->orders[i].beach) {
            world.walker.seat = PC_SEAT_DRIVING;
            world.walker.person.alive = false;
            stand(&world, stop->at, 300);
            CHECK(d->delivered == 2 - i); /* not by standing there */
            honk(&world, away);
            CHECK(d->delivered == 2 - i); /* nor from anywhere */
            honk(&world, stop->at); /* held: one box, which then lands */
            stand(&world, stop->at, 200);
        } else {
            wait_at(&world, stop->door, 300);
        }
        CHECK(d->delivered == 3 - i);
    }
    CHECK(d->money >= 3 * 12 && d->money <= 3 * 17);
    CHECK(d->pizzas == 0);
    CHECK(d->state == PC_JOB_TO_BASE);
}

/* One order alone, to the given place in the open, with the van gone. */
static PC_ORDER *order_open(int address)
{
    PC_ORDER *order = &world.delivery.orders[0];
    PC_VEC2 away;
    int i;

    load(&world);
    wait_at(&world, world.stops.bases[0].door, 2);
    away[0] = world.stops.bases[0].at[0] + 200.0f;
    away[1] = world.stops.bases[0].at[1];
    world.walker.seat = PC_SEAT_DRIVING;
    world.walker.person.alive = false;
    stand(&world, away, 2);
    for (i = 1; i < world.delivery.order_count; i++) {
        world.delivery.orders[i].open = false;
    }
    order->beach = true;
    order->address = address;
    return order;
}

/* A beach's order or a park's: thrown from its lane, or handed over on foot. */
static void test_open(bool park)
{
    const PC_DELIVERY *d = &world.delivery;
    const PC_STOP *stop;
    PC_VEC2 target;
    int i, address = 0;

    load(&world);
    while (address < world.stops.beach_count &&
           world.stops.beaches[address].park != park) {
        address++;
    }
    CHECK(address < world.stops.beach_count);

    stop = pc_get_order_stop(&world.stops, order_open(address));
    stand(&world, stop->at, 300);
    CHECK(d->delivered == 0);
    honk(&world, stop->at);
    CHECK(d->delivered == 1 && d->tosses[0].steps > 0 && d->tosses[0].beach);
    stand(&world, stop->at, 200);
    CHECK(d->tosses[0].steps == 0); /* landed */

    order_open(address);
    world.walker.seat = PC_SEAT_ON_FOOT;
    CHECK(pc_get_delivery_target(&world, target));
    CHECK(target[0] == stop->door[0] && target[1] == stop->door[1]);
    wait_at(&world, stop->door, 300);
    CHECK(park ? fabsf(world.walker.z) < 1.0f : world.walker.z < -9.0f);
    CHECK(d->delivered == 1);
    for (i = 0; park && i < world.stops.beach_count; i++) {
        const PC_STOP *s = &world.stops.beaches[i];

        CHECK(!s->park || hypotf(s->door[0] - s->at[0],
                                 s->door[1] - s->at[1]) <= 400.0f);
    }
}

/* The mark goes while the player is in its ring, and comes back. */
static void test_mark_fade(void)
{
    static const PC_CONTROLS held = {.handbrake = true};
    uint8_t faded[PC_MAX_PIZZAS] = {0};
    const PC_DELIVERY *d = &world.delivery;
    const PC_STOP *stop;
    PC_VEC2 outside;
    int i;

    stop = pc_get_order_stop(&world.stops, order_open(0));
    outside[0] = stop->at[0] + 100.0f;
    outside[1] = stop->at[1];
    stand(&world, stop->at, 1);
    for (i = 1; i <= _PC_FADE_STEPS + 5; i++) {
        _pc_step_mark_fade(faded, &world);
        CHECK(faded[0] == (i < _PC_FADE_STEPS ? i : _PC_FADE_STEPS));
    }
    stand(&world, outside, 1);
    for (i = 0; i < _PC_FADE_STEPS; i++) {
        _pc_step_mark_fade(faded, &world);
    }
    CHECK(faded[0] == 0);

    /* Hidden, the horn throws all the same, and the closed order resets. */
    stand(&world, stop->at, 1);
    for (i = 0; i < _PC_FADE_STEPS; i++) {
        _pc_step_mark_fade(faded, &world);
    }
    honk(&world, stop->at);
    CHECK(d->delivered == 1);
    _pc_step_mark_fade(faded, &world);
    CHECK(faded[0] == 0);

    /* On foot it is the door's ring, not the lane's. */
    order_open(0);
    world.walker.seat = PC_SEAT_ON_FOOT;
    wait_at(&world, stop->at, 1);
    _pc_step_mark_fade(faded, &world);
    CHECK(faded[0] == 0);
    wait_at(&world, stop->door, 1);
    for (i = 0; i < _PC_FADE_STEPS; i++) {
        _pc_step_mark_fade(faded, &world);
    }
    CHECK(faded[0] == _PC_FADE_STEPS);
    for (i = 0; i < 300; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = held});
    }
    CHECK(d->delivered == 1);

}

/* Some rounds have a place in a park or square. */
static void test_park_drawn(void)
{
    int seed, i, parks = 0;

    order_open(0);
    for (seed = 1; seed <= 20; seed++) {
        pc_seed_delivery(&world, (uint32_t)seed);
        world.delivery.pizzas = 3;
        _pc_draw_orders(&world);
        for (i = 0; i < world.delivery.order_count; i++) {
            const PC_ORDER *o = &world.delivery.orders[i];

            parks += o->beach && pc_get_order_stop(&world.stops, o)->park;
        }
    }
    CHECK(parks > 0 && parks < 40);
}

/* Out of time an order closes and pays nothing; its pizza stays aboard. */
static void test_late(void)
{
    const PC_DELIVERY *d = &world.delivery;
    PC_VEC2 away;
    int i, late = 0, limit;

    load(&world);
    wait_at(&world, world.stops.bases[0].door, 2);
    away[0] = world.stops.bases[0].at[0] + 200.0f;
    away[1] = world.stops.bases[0].at[1];
    world.walker.seat = PC_SEAT_DRIVING;
    world.walker.person.alive = false;
    stand(&world, away, 2);
    limit = d->orders[d->order_count - 1].left;
    for (i = 0; i < limit; i++) {
        stand(&world, away, 1);
        late += d->late;
    }
    CHECK(late == 3);
    CHECK(d->state == PC_JOB_TO_BASE);
    CHECK(d->money == 0 && d->pizzas == 3);
}

/* A round under way, and the van into a crate that does not give. */
static int crash(float speed, PC_FLEET_KIND kind)
{
    static const PC_CONTROLS idle;
    const PC_DELIVERY *d = &world.delivery;
    PC_BODY *crate;
    PC_VEC2 at, wall;
    int i, lost = 0;

    load(&world);
    CHECK(pc_set_player_van(&world, kind));
    wait_at(&world, world.stops.bases[0].door, 2);
    at[0] = world.stops.bases[0].at[0] + 200.0f;
    at[1] = world.stops.bases[0].at[1];
    world.walker.seat = PC_SEAT_DRIVING;
    world.walker.person.alive = false;
    stand(&world, at, 2);
    world.traffic.count = world.parked_count = 0;
    wall[0] = at[0] + 60.0f;
    wall[1] = at[1];
    crate = &world.bodies[PC_WORLD_HEAVY_CRATE];
    pc_set_polygon_position(&crate->shape, wall);
    crate->type = PC_BODY_STATIC;
    crate->inverse_mass = crate->inverse_inertia = 0.0f;
    _pc_stand_vehicle(&world.car, kind, at, (PC_VEC2){1.0f, 0.0f});
    world.car.velocity[0] = speed * world.handling.pixels_per_meter /
                            world.car.ppu;
    world.car.knock = 1.0f;
    for (i = 0; i < 120; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        lost += d->lost;
    }
    return lost;
}

static void test_loss(void)
{
    CHECK(crash(4.0f, PC_FLEET_DELIVERY_A) == 0);
    CHECK(crash(8.0f, PC_FLEET_DELIVERY_A) == 1);
    CHECK(world.delivery.pizzas == 2);
    CHECK(!world.delivery.orders[0].open);
    CHECK(crash(7.0f, PC_FLEET_DELIVERY_B) == 0); /* its armour takes it */
    _pc_lose_all(&world);
    CHECK(world.delivery.state == PC_JOB_TO_BASE);
    CHECK(world.delivery.pizzas == 0);
}

/* Nothing to take until the batch is cooked, and the next one cooks away. */
static void test_oven(void)
{
    const PC_DELIVERY *d = &world.delivery;
    PC_VEC2 away;

    load(&world);
    world.delivery.oven_age = 0;
    CHECK(d->oven_steps == 3 * 4 * 120);
    wait_at(&world, world.stops.bases[0].door, d->oven_steps - 2);
    CHECK(d->state == PC_JOB_TO_BASE);
    wait_at(&world, world.stops.bases[0].door, 4);
    CHECK(d->state == PC_JOB_LOADING);
    away[0] = world.stops.bases[0].at[0] + 200.0f;
    away[1] = world.stops.bases[0].at[1];
    world.walker.seat = PC_SEAT_DRIVING;
    world.walker.person.alive = false;
    stand(&world, away, 2);
    CHECK(d->state == PC_JOB_DELIVERING);
    CHECK(d->oven_age < 4);
}

/* In the van and gone from the first pizzeria: the round is given out. */
static void leave_base(PC_WORLD *w)
{
    PC_VEC2 away;

    w->walker.seat = PC_SEAT_DRIVING;
    w->walker.person.alive = false;
    away[0] = w->stops.bases[0].at[0] + 200.0f;
    away[1] = w->stops.bases[0].at[1];
    stand(w, away, 2);
    CHECK(w->delivery.state == PC_JOB_DELIVERING);
}

/* Takes the load at the first pizzeria and drives off with it. */
static void set_out(PC_WORLD *w)
{
    load(w);
    wait_at(w, w->stops.bases[0].door, 2);
    leave_base(w);
}

/* Throws the first open order that there is. */
static void throw_one(PC_WORLD *w)
{
    PC_DELIVERY *d = &w->delivery;
    const int i = pc_get_delivery_order(d);

    CHECK(i >= 0);
    if (i >= 0) {
        honk(w, pc_get_order_stop(&w->stops, &d->orders[i])->at);
    }
}

/*
 * A smaller van leaves a pizza, and its order, in the old one: with the hands
 * empty the pizzeria gives again, or he goes back for it.
 */
static void test_smaller_van(bool back)
{
    const PC_DELIVERY *d = &world.delivery;
    PC_VEC2 target;
    int i, slot = -1;

    set_out(&world);
    for (i = 0; i < world.parked_count; i++) {
        if (world.parked_damage[i].kind == PC_FLEET_DELIVERY_D) {
            slot = i;
        }
    }
    CHECK(slot >= 0);
    if (slot < 0) {
        return;
    }
    _pc_swap_van(&world, slot);
    CHECK(d->pizzas == 2 && world.parked_pizzas[slot] == 1);
    throw_one(&world);
    throw_one(&world);
    CHECK(d->pizzas == 0 && d->delivered == 2);
    CHECK(d->state == PC_JOB_DELIVERING);
    i = pc_get_delivery_order(d);
    CHECK(i >= 0 && d->orders[i].left > 0);
    if (back) {
        _pc_swap_van(&world, slot);
        CHECK(d->pizzas == 1 && world.parked_pizzas[slot] == 0);
        throw_one(&world);
        CHECK(d->delivered == 3);
        CHECK(d->state == PC_JOB_TO_BASE);
        return;
    }
    CHECK(pc_get_delivery_target(&world, target));
    CHECK(target[0] == world.stops.bases[0].at[0] &&
          target[1] == world.stops.bases[0].at[1]);
    world.delivery.oven_age = world.delivery.oven_steps;
    wait_at(&world, world.stops.bases[0].door, 2);
    CHECK(d->state == PC_JOB_LOADING);
    CHECK(d->pizzas == 2 && d->order_count == 0);
    CHECK(world.parked_pizzas[slot] == 0);
    leave_base(&world);
    CHECK(d->order_count == 2 && d->orders[0].open && d->orders[1].open);
}

/* As the last, handed over on foot; then the swap while still at the door. */
static void test_smaller_van_on_foot(bool loading)
{
    const PC_DELIVERY *d = &world.delivery;
    int i, slot = -1;

    load(&world);
    for (i = 0; i < world.parked_count; i++) {
        if (world.parked_damage[i].kind == PC_FLEET_DELIVERY_D) {
            slot = i;
        }
    }
    CHECK(slot >= 0);
    if (slot < 0) {
        return;
    }
    wait_at(&world, world.stops.bases[0].door, 2);
    if (loading) {
        _pc_swap_van(&world, slot);
    }
    leave_base(&world);
    if (!loading) {
        _pc_swap_van(&world, slot);
    }
    CHECK(d->order_count == (loading ? 2 : 3));
    for (i = 0; i < 2; i++) {
        const int order = pc_get_delivery_order(d);

        CHECK(order >= 0);
        if (order >= 0) {
            wait_at(&world,
                    pc_get_order_stop(&world.stops, &d->orders[order])->door,
                    200);
        }
    }
    CHECK(d->pizzas == 0 && d->delivered == 2);
    CHECK(d->state == (loading ? PC_JOB_TO_BASE : PC_JOB_DELIVERING));
    world.delivery.oven_age = world.delivery.oven_steps;
    wait_at(&world, world.stops.bases[0].door, 2);
    CHECK(d->state == PC_JOB_LOADING && d->pizzas == 2);
}

int main(void)
{
    test_stops();
    test_round();
    test_open(false);
    test_open(true);
    test_park_drawn();
    test_mark_fade();
    test_late();
    test_loss();
    test_oven();
    test_smaller_van(false);
    test_smaller_van(true);
    test_smaller_van_on_foot(false);
    test_smaller_van_on_foot(true);
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
