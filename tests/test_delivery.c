/* The round: where its stops are, and loading, delivering and coming back. */
#include <math.h>
#include <string.h>

#include "check.h"
#include "pc/customer.h"
#include "pc/van.h"
#include "pc/world.h"

#include "mark_fade.h"
#include "world_internal.h"

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world, other;
static PC_CUSTOMERS customers;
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
    CHECK(d->money >= 3 * 14 && d->money <= 3 * 19);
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
/* px/s that an order's limit asks for along the streets, without its spare. */
#define ASKED 115.0f

/*
 * A door that is near in a straight line may be far by the streets: its order
 * is given the time to drive there.
 */
static void test_long_way(void)
{
    PC_DELIVERY *d = &world.delivery;
    const float *from;
    float farthest = 0.0f;
    int i, far = 0;

    load(&world);
    from = world.stops.bases[0].at;
    for (i = 0; i < world.stops.address_count; i++) {
        const float *at = world.stops.addresses[i].at;
        const float straight = hypotf(at[0] - from[0], at[1] - from[1]);
        const float drive = _pc_get_drive(&world.traffic.map, from, at);

        CHECK(drive > straight * 0.95f && drive < 20000.0f);
        if (straight > 600.0f && drive / straight > farthest) {
            farthest = drive / straight;
            far = i;
        }
    }
    CHECK(farthest > 2.5f);
    d->base = 0;
    d->order_count = d->pizzas = 1;
    d->orders[0] = (PC_ORDER){.address = far, .open = true};
    _pc_set_round(&world);
    CHECK((float)d->orders[0].limit / 120.0f >
          _pc_get_drive(&world.traffic.map, from,
                        world.stops.addresses[far].at) / ASKED);
}

/*
 * People walk by a pizzeria's door, but not over the pizzas. The second's is
 * by a corner, where most pass.
 */
static void test_clear_door(void)
{
    static const PC_INPUT idle;
    const PC_STOP *stop = &world.stops.bases[1];
    int step, i, passed = 0, over = 0;

    load(&world);
    stand(&world, stop->at, 1);
    pc_snap_view(&world);
    for (step = 0; step < 120 * 180; step++) {
        bool near = false, on = false;

        pc_step_world(&world, &idle);
        for (i = 0; i < PC_MAX_PEOPLE; i++) {
            const PC_PERSON *p = &world.people.all[i];
            const float away = hypotf(p->place[0] - stop->door[0],
                                      p->place[1] - stop->door[1]);

            near = near || (p->alive && away < 30.0f);
            on = on || (p->alive && away < 14.0f);
        }
        passed += near;
        over += on;
    }
    CHECK(passed > 600);
    CHECK(over < passed / 20);
}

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

/* The world and the customers, which read it. */
static void step_customers(const PC_CONTROLS *input, int steps)
{
    while (steps-- > 0) {
        pc_step_world(&world, &(PC_INPUT){.controls = *input});
        pc_step_customers(&customers, &world);
    }
}

static const PC_CUSTOMER *find_customer(const PC_VEC2 door)
{
    int i;

    for (i = 0; i < PC_MAX_CUSTOMERS; i++) {
        const PC_PERSON *p = &customers.all[i].person;

        if (p->alive && p->place[0] == door[0] && p->place[1] == door[1]) {
            return &customers.all[i];
        }
    }
    return NULL;
}

/* The first house, park or beach: the three groups of customers. */
static const PC_STOP *order_kind(int group)
{
    PC_ORDER *order;
    int i = 0;

    if (group > 0) { /* the level's stops are there since the last test */
        while (i < world.stops.beach_count &&
               world.stops.beaches[i].park != (group == 1)) {
            i++;
        }
    }
    order = order_open(i);
    order->beach = group > 0;
    order->left = order->limit = 1000000;
    memset(&customers, 0, sizeof(customers));
    return pc_get_order_stop(&world.stops, order);
}

/*
 * The box thrown to a house, a park or a beach is caught there, though it is
 * the round's last; the catcher holds it until out of sight.
 */
static void test_catch(int group)
{
    static const PC_CONTROLS held = {.handbrake = true},
                             horn = {.handbrake = true, .horn = true};
    const PC_VEC2 east = {1.0f, 0.0f};
    const PC_DELIVERY *d = &world.delivery;
    const PC_CUSTOMER *c;
    const PC_STOP *stop;
    int i, last = 2, waved = 0;
    float heading, dx, dy;

    stop = order_kind(group);
    step_customers(&held, 1);
    c = find_customer(stop->door);
    CHECK(c != NULL);
    if (c == NULL) {
        return;
    }
    CHECK(c->state == PC_CUSTOMER_WAITING && (c->towel >= 0) == (group == 2));
    CHECK(c->column == 0); /* the van is far */
    CHECK(pc_is_bather(&c->person) == (group == 2));

    _pc_stand_vehicle(&world.car, PC_PLAYER_KIND, stop->at, east);
    for (i = 0; i < 480; i++) {
        step_customers(&held, 1);
        waved += c->column == 1;
        CHECK(c->column < 2);
    }
    CHECK(hypotf(stop->at[0] - stop->door[0], stop->at[1] - stop->door[1]) >
              200.0f ||
          waved > 100);

    step_customers(&horn, 1);
    CHECK(d->tosses[0].steps >= 48 && d->state == PC_JOB_TO_BASE);
    CHECK(c->state == PC_CUSTOMER_CATCHING && c->column == 2);
    dx = d->tosses[0].from[0] - stop->door[0];
    dy = d->tosses[0].from[1] - stop->door[1];
    heading = c->person.heading;
    CLOSE(heading, atan2f(dy, dx) * 57.29578f, 0.01);
    while (d->tosses[0].steps > 0) {
        const int left = d->tosses[0].steps - d->tosses[0].age;

        CHECK(c->column == (left <= 16 ? 3 : 2));
        step_customers(&held, 1);
    }
    CHECK(d->rang && c->state == PC_CUSTOMER_HOLDING);
    for (i = 0; i < 400; i++) { /* 4, 5, 6 and 7, and 6 again */
        CHECK(c->column == (i < 10    ? 4
                            : i < 30  ? 5
                            : i < 210 ? 6
                            : i < 390 ? 7
                                      : 6));
        last = c->column;
        step_customers(&held, 1);
    }
    CHECK(last == 6 && c->person.alive && c->person.heading == heading);
    CHECK(d->delivered == 1);

    world.view.position[0] = stop->door[0] + 5000.0f;
    pc_step_customers(&customers, &world);
    CHECK(find_customer(stop->door) == NULL);
}

/* He walks up, stops short of who waits, and gives the box to them. */
static void test_hand_over(int group)
{
    static const PC_CONTROLS idle;
    const PC_DELIVERY *d = &world.delivery;
    const PC_PERSON *p = &world.walker.person;
    const PC_CUSTOMER *c;
    const PC_STOP *stop;
    PC_VEC2 from;
    float far;
    int i;

    stop = order_kind(group);
    far = hypotf(stop->at[0] - stop->door[0], stop->at[1] - stop->door[1]);
    from[0] = stop->door[0] + (stop->at[0] - stop->door[0]) * 28.0f / far;
    from[1] = stop->door[1] + (stop->at[1] - stop->door[1]) * 28.0f / far;
    wait_at(&world, from, 1);
    step_customers(&idle, 1);
    c = find_customer(stop->door);
    CHECK(c != NULL);
    if (c == NULL) {
        return;
    }
    CHECK(c->column == 2 && c->state == PC_CUSTOMER_WAITING);
    for (i = 0; i < 160; i++) { /* on and on toward them */
        const float dx = stop->door[0] - p->place[0];
        const float dy = stop->door[1] - p->place[1];
        const float a = world.view.angle * 0.01745329f, r = hypotf(dx, dy);
        const PC_CONTROLS on = {.walk_x = (cosf(a) * dx - sinf(a) * dy) / r,
                                .walk_y = -(sinf(a) * dx + cosf(a) * dy) / r};

        step_customers(&on, 1);
    }
    far = hypotf(p->place[0] - stop->door[0], p->place[1] - stop->door[1]);
    CHECK(far >= 11.0f && far <= 12.0f);
    CHECK(c->column == 2 && d->delivered == 0);
    for (i = 0; i < 180 && d->delivered == 0; i++) {
        step_customers(&idle, 1);
    }
    CHECK(d->delivered == 1 && c->state == PC_CUSTOMER_HOLDING);
    CHECK(c->column == 5); /* from hand to hand: nothing flew */
    step_customers(&idle, 20);
    CHECK(c->column == 6);
}

/* Out of time there is no box; they stay while they are seen. */
static void test_unserved(void)
{
    static const PC_CONTROLS held = {.handbrake = true};
    const PC_CUSTOMER *c;
    const PC_STOP *stop;

    stop = order_kind(0);
    step_customers(&held, 1);
    c = find_customer(stop->door);
    CHECK(c != NULL);
    if (c == NULL) {
        return;
    }
    world.delivery.orders[0].left = 1;
    world.view.position[0] = stop->door[0];
    world.view.position[1] = stop->door[1];
    _pc_run_clocks(&world.delivery);
    pc_step_customers(&customers, &world);
    CHECK(c->person.alive && c->state == PC_CUSTOMER_UNSERVED &&
          c->column == 0);
    world.view.position[0] += 5000.0f;
    pc_step_customers(&customers, &world);
    CHECK(!c->person.alive);
}

int main(void)
{
    int group;

    test_stops();
    test_round();
    test_open(false);
    test_open(true);
    test_park_drawn();
    test_mark_fade();
    test_long_way();
    test_clear_door();
    test_late();
    test_loss();
    test_oven();
    test_smaller_van(false);
    test_smaller_van(true);
    test_smaller_van_on_foot(false);
    test_smaller_van_on_foot(true);
    for (group = 0; group < 3; group++) {
        test_catch(group);
        test_hand_over(group);
    }
    test_unserved();
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
