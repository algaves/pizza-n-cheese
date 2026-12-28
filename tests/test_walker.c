/*
 * The player on foot, on the shipped level: out of the van and back in, what
 * stops him, the traffic, a hit, and a boat that is asked for far from land.
 */
#include <math.h>

#include "check.h"
#include "pc/world.h"

#include "walker_internal.h"

#define SECOND 120

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world;
static PC_PLAYER *const player = &world.players[0];
static char text[PC_MAX_LEVEL_BYTES];

static void load(void)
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
    pc_init_world(&world);
    CHECK(pc_apply_level(&world, &level, &network) == NULL);
}

static void run(const PC_CONTROLS *controls, int steps)
{
    int i;

    for (i = 0; i < steps; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = *controls});
    }
}

static void ask(void)
{
    pc_step_world(&world, &(PC_INPUT){.seat = true});
}

static void test_seat(void)
{
    static const PC_CONTROLS ahead = {
        .throttle = 1.0f, .walk_y = 1.0f, .sprint = true};
    const float *car = player->car.collider.center;
    const float *him = player->walker.person.place;
    PC_VEC2 at;

    load();
    CHECK(!pc_is_on_foot(player)); /* the world starts in the van */
    ask();
    CHECK(pc_is_on_foot(player));
    CHECK(him[1] < car[1] - 8.0f); /* the driver's side, heading east */
    at[0] = car[0];
    run(&ahead, 2 * SECOND);
    CHECK(car[0] == at[0]); /* the van does not answer */
    CHECK(player->walker.person.move == PC_MOVE_RUN);

    load();
    ask();
    ask();
    CHECK(!pc_is_on_foot(player));
    at[0] = car[0];
    run(&ahead, PC_START_STEPS - 2);
    CHECK(car[0] == at[0]);
    run(&ahead, 2 * SECOND);
    CHECK(car[0] > at[0] + 10.0f);
    ask(); /* it moves */
    CHECK(!pc_is_on_foot(player));
}

/* Where a second of walking that way takes him, from the van's side. */
static float walk_for_a_second(float x, float y, PC_VEC2 way)
{
    const PC_CONTROLS held = {.walk_x = x, .walk_y = y};
    const float *him = player->walker.person.place;
    PC_VEC2 from;

    load();
    ask();
    from[0] = him[0];
    from[1] = him[1];
    run(&held, SECOND);
    CHECK(player->walker.person.move == PC_MOVE_WALK); /* no key to sprint */
    way[0] = him[0] - from[0];
    way[1] = him[1] - from[1];
    return hypotf(way[0], way[1]);
}

/* The way held is the way gone, and the view does not turn. */
static void test_walking(void)
{
    PC_VEC2 way;
    float straight, aslant;

    /* The van heads east, so left on the screen is north, away from it. */
    straight = walk_for_a_second(-1.0f, 0.0f, way);
    CHECK(straight > 10.0f && way[1] < 0.0f && fabsf(way[0]) < 0.5f);
    CHECK(player->view.angle == -90.0f);
    aslant = walk_for_a_second(-1.0f, 1.0f, way);
    CHECK(aslant < straight + 0.5f);
}

/* Every door has room to stand near enough. */
static bool has_room(const PC_STOP *stop, const _PC_MOVERS *none)
{
    int x, y;

    for (y = -12; y <= 12; y++) {
        for (x = -12; x <= 12; x++) {
            const PC_VEC2 at = {stop->door[0] + (float)x,
                                stop->door[1] + (float)y};

            if (x * x + y * y <= 144 &&
                _pc_can_walk(&world, player, none, at, at)) {
                return true;
            }
        }
    }
    return false;
}

static void test_doors(void)
{
    static const _PC_MOVERS none;
    int i;

    load();
    player->walker.person.kind = PC_PERSON_COURIER_WOMAN;
    for (i = 0; i < world.stops.base_count; i++) {
        CHECK(has_room(&world.stops.bases[i], &none));
    }
    for (i = 0; i < world.stops.address_count; i++) {
        CHECK(has_room(&world.stops.addresses[i], &none));
    }
}

/* Up from the towels, over the beach's wall, without crossing the sea. */
static void test_walls(void)
{
    static const _PC_MOVERS none;
    const PC_TERRAIN_MAP map = pc_get_world_map(&world);
    int i, k, up = 0, tried = 0;

    load();
    player->walker.person.kind = PC_PERSON_COURIER_WOMAN;
    for (i = 0; i < world.people.beach.count; i += 8, tried++) {
        const PC_BEACH_SPOT *s = &world.people.beach.spots[i];
        PC_VEC2 at = {s->at[0], s->at[1]};

        for (k = 0; k < 600; k++) {
            const PC_VEC2 to = {at[0] - s->way[0] * 0.4f,
                                at[1] - s->way[1] * 0.4f};

            if (!_pc_can_walk(&world, player, &none, at, to)) {
                break;
            }
            at[0] = to[0];
            at[1] = to[1];
            CHECK(pc_get_terrain_at(&map, at[0], at[1]) != PC_TERRAIN_SEA);
            if (pc_get_height(&world.heights, at[0], at[1]) == 0.0f) {
                up++;
                break;
            }
        }
    }
    CHECK(up * 10 >= tried * 8);
}

/* East from land that ends over the sea, he does not get down. */
static void test_sea_walls(void)
{
    static const _PC_MOVERS none;
    const PC_TERRAIN_MAP map = pc_get_world_map(&world);
    float x, y;
    int k, tried = 0;

    load();
    player->walker.person.kind = PC_PERSON_COURIER_WOMAN;
    for (y = -4400.0f; y < 4400.0f && tried < 40; y += 37.0f) {
        for (x = -4400.0f; x < 4400.0f && tried < 40; x += 37.0f) {
            PC_VEC2 at = {x, y};

            /* Beside a deck the sea counts as high as the deck. */
            if (pc_get_height(&world.heights, x, y) != 0.0f ||
                pc_get_terrain_at(&map, x, y) == PC_TERRAIN_SEA ||
                pc_get_terrain_at(&map, x + 30.0f, y) != PC_TERRAIN_SEA ||
                pc_get_height(&world.heights, x + 30.0f, y) > -30.0f) {
                continue;
            }
            tried++;
            for (k = 0; k < 80; k++) {
                const PC_VEC2 to = {at[0] + 0.4f, at[1]};

                if (!_pc_can_walk(&world, player, &none, at, to)) {
                    break;
                }
                at[0] = to[0];
            }
            CHECK(pc_get_terrain_at(&map, at[0], at[1]) != PC_TERRAIN_SEA);
        }
    }
    CHECK(tried > 0);
}

/* Nor off a pier or a bridge onto the shallows beside it. */
static void test_decks(void)
{
    static const _PC_MOVERS none;
    static const float ways[4][2] = {
        {0.4f, 0.0f}, {-0.4f, 0.0f}, {0.0f, 0.4f}, {0.0f, -0.4f}};
    const PC_TERRAIN_MAP map = pc_get_world_map(&world);
    float x, y;
    int i, k, tried = 0, off = 0;

    load();
    player->walker.person.kind = PC_PERSON_COURIER_WOMAN;
    for (y = -4400.0f; y < 4400.0f; y += 20.0f) {
        for (x = -4400.0f; x < 4400.0f; x += 20.0f) {
            const PC_TERRAIN_TYPE on = pc_get_terrain_at(&map, x, y);

            if (!pc_has_deck(&world.heights, x, y) ||
                on == PC_TERRAIN_WATER || on == PC_TERRAIN_SEA) {
                continue;
            }
            for (i = 0; i < 4; i++) {
                PC_VEC2 at = {x, y};

                for (k = 0; k < 50; k++) {
                    const PC_VEC2 to = {at[0] + ways[i][0],
                                        at[1] + ways[i][1]};

                    if (!_pc_can_walk(&world, player, &none, at, to)) {
                        break;
                    }
                    at[0] = to[0];
                    at[1] = to[1];
                }
                tried++;
                off += pc_has_deck(&world.heights, at[0], at[1]) &&
                       pc_get_terrain_at(&map, at[0], at[1]) ==
                           PC_TERRAIN_WATER;
            }
        }
    }
    CHECK(tried > 1000);
    CHECK(off == 0);
}

static void test_hit(void)
{
    static const PC_CONTROLS idle;
    PC_DELIVERY *d = &player->delivery;
    PC_PERSON *p = &player->walker.person;
    int i;

    load();
    ask();
    d->state = PC_JOB_DELIVERING;
    d->pizzas = d->order_count = 3;
    for (i = 0; i < 3; i++) {
        d->orders[i] = (PC_ORDER){.address = i * 50, .open = true,
                                  .limit = 60 * SECOND, .left = 60 * SECOND};
    }
    player->car.chassis.position[0] = (p->place[0] - 40.0f) / player->car.ppu;
    player->car.chassis.position[1] = p->place[1] / player->car.ppu;
    pc_set_polygon_position(&player->car.collider,
                            (PC_VEC2){p->place[0] - 40.0f, p->place[1]});
    player->car.velocity[0] = 8.0f;
    for (i = 0; i < SECOND && p->state == PC_PERSON_WALKING; i++) {
        run(&idle, 1);
    }
    CHECK(p->state == PC_PERSON_FALLEN);
    CHECK(d->pizzas == 2);
    CHECK((int)d->orders[0].open + d->orders[1].open + d->orders[2].open == 2);
    run(&idle, 5 * SECOND);
    CHECK(p->state == PC_PERSON_WALKING);
    CHECK(d->pizzas == 2);
}

static void test_traffic(void)
{
    static const PC_CONTROLS idle;
    PC_PERSON *p = &player->walker.person;
    int i, k;

    load();
    ask();
    run(&idle, 3 * SECOND);
    for (i = 0; i < world.traffic.count; i++) {
        const PC_TRAFFIC_CAR *car = &world.traffic.cars[i];
        const float *at = car->vehicle.collider.center;
        const float angle = car->vehicle.collider.angle / 57.29578f;

        if (car->state != PC_TRAFFIC_DRIVING ||
            car->vehicle.velocity[0] < 3.0f) {
            continue;
        }
        p->place[0] = p->before[0] = at[0] + cosf(angle) * 130.0f;
        p->place[1] = p->before[1] = at[1] + sinf(angle) * 130.0f;
        for (k = 0; k < 4 * SECOND; k++) {
            run(&idle, 1);
        }
        CHECK(p->state == PC_PERSON_WALKING);
        return;
    }
    CHECK(false); /* nothing drove */
}

/* The nearest parked one of a kind, and him beside it. */
static int stand_by(PC_FLEET_KIND kind)
{
    int i;

    for (i = 0; i < world.parked_count; i++) {
        const PC_BODY *van = &world.parked[i];
        const float a = van->shape.angle * 3.14159265f / 180.0f;

        if (world.parked_damage[i].kind == kind) {
            player->walker.person.place[0] =
                van->shape.center[0] + sinf(a) * 14;
            player->walker.person.place[1] =
                van->shape.center[1] - cosf(a) * 14;
            player->walker.z = 0.0f;
            return i;
        }
    }
    return -1;
}

/* Into another delivery vehicle and back: each keeps what was its own. */
static void test_swap(void)
{
    PC_VEC2 first;
    int slot, count;

    load();
    count = world.parked_count;
    player->fuel = 0.75f;
    player->car_damage.engine = 0.25f;
    first[0] = player->car.collider.center[0];
    first[1] = player->car.collider.center[1];
    ask(); /* out */
    player->delivery.pizzas = 3;
    slot = stand_by(PC_FLEET_DELIVERY_D);
    CHECK(slot >= 0);
    ask();
    CHECK(!pc_is_on_foot(player));
    CHECK(world.parked_count == count);
    CHECK(player->car_damage.kind == PC_FLEET_DELIVERY_D);
    CHECK(player->car_damage.engine == 0.0f && player->fuel == 1.0f);
    CHECK(player->delivery.pizzas == 2 && world.parked_pizzas[slot] == 1);
    CHECK(world.parked_damage[slot].kind == PC_FLEET_DELIVERY_A);
    ask(); /* out, and back to the first */
    CHECK(stand_by(PC_FLEET_DELIVERY_A) >= 0);
    player->walker.person.place[0] = first[0];
    player->walker.person.place[1] = first[1] - 14.0f;
    ask();
    CHECK(player->car_damage.kind == PC_FLEET_DELIVERY_A);
    CHECK(player->car_damage.engine == 0.25f && player->fuel == 0.75f);
    CHECK(player->delivery.pizzas == 3 && world.parked_pizzas[slot] == 0);
    CHECK(world.parked_damage[slot].kind == PC_FLEET_DELIVERY_D);

    /* No other vehicle can be taken. */
    ask();
    CHECK(stand_by(PC_FLEET_WAGON) >= 0);
    ask();
    CHECK(pc_is_on_foot(player));
}

/* Steps until he is at the wheel or on foot; -1 if never. */
static int run_sequence(const PC_CONTROLS *controls)
{
    int steps;

    for (steps = 0; steps < 10 * SECOND; steps++) {
        if (player->walker.seat == PC_SEAT_DRIVING ||
            player->walker.seat == PC_SEAT_ON_FOOT) {
            return steps;
        }
        run(controls, 1);
    }
    return -1;
}

/* With a door to show: it takes its time, and nothing is driven meanwhile. */
static void test_sequence(void)
{
    static const PC_CONTROLS ahead = {
        .throttle = 1.0f, .walk_y = 1.0f, .sprint = true};
    const float *car = player->car.collider.center;
    float x;

    load();
    player->walker.doors = 1u << PC_FLEET_DELIVERY_A;
    x = car[0];
    ask();
    CHECK(player->walker.seat == PC_SEAT_GETTING_OUT);
    ask(); /* again: not heard */
    CHECK(player->walker.seat == PC_SEAT_GETTING_OUT);
    CHECK(run_sequence(&ahead) > SECOND);
    CHECK(player->walker.seat == PC_SEAT_ON_FOOT);
    CHECK(player->walker.door == 0 && car[0] == x);

    ask();
    CHECK(player->walker.seat == PC_SEAT_GETTING_IN);
    CHECK(run_sequence(&ahead) > SECOND);
    CHECK(!pc_is_on_foot(player) && !player->walker.person.alive);
    CHECK(player->walker.door == 0 && car[0] == x);
    /* The engine started as the door began to close. */
    CHECK(player->walker.start_steps > 0 &&
          player->walker.start_steps < PC_START_STEPS);
    run(&ahead, 2 * SECOND);
    CHECK(car[0] > x + 10.0f);
}

/* A vehicle beside a door: the other one; beside both: he stays. */
static void test_blocked_doors(void)
{
    static const PC_CONTROLS idle;
    int i;

    for (i = 1; i <= 2; i++) {
        PC_VEC2 at;

        load();
        player->walker.doors = 1u << PC_FLEET_DELIVERY_A;
        at[0] = player->car.collider.center[0];
        at[1] = player->car.collider.center[1] - 18.0f;
        pc_set_polygon_position(&world.parked[0].shape, at);
        if (i == 2) {
            at[1] += 36.0f;
            pc_set_polygon_position(&world.parked[1].shape, at);
        }
        ask();
        if (i == 1) {
            CHECK(player->walker.seat == PC_SEAT_GETTING_OUT);
            CHECK(player->walker.side == 1);
            CHECK(run_sequence(&idle) > 0);
        } else {
            CHECK(!pc_is_on_foot(player));
        }
    }
}

int main(void)
{
    test_sequence();
    test_blocked_doors();
    test_seat();
    test_walking();
    test_doors();
    test_walls();
    test_sea_walls();
    test_decks();
    test_hit();
    test_traffic();
    test_swap();
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
