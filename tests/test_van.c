/* The delivery vehicles' numbers, and the player changing between them. */
#include <math.h>
#include <string.h>

#include "pc/van.h"

#include "check.h"
#include "world_internal.h"

/* A straight coast at x -400, and a boat moored off it. */
#define COAST                                                                 \
    "sea\nisland grass\n-1200 -600 0\n-400 -600 0\n-400 -300 0\n"           \
    "-400 300 0\n-400 600 0\n-1200 600 0\nclose\nprop boat -370 0 180\n"

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world;

static const PC_FLEET_KIND kinds[4] = {
    PC_FLEET_DELIVERY_A, PC_FLEET_DELIVERY_B, PC_FLEET_DELIVERY_C,
    PC_FLEET_DELIVERY_D};

/* Of the collider's first side, which lies along the vehicle. */
static float get_length(void)
{
    const PC_POLYGON *p = &world.car.collider;

    return hypotf(p->x[1] - p->x[0], p->y[1] - p->y[0]);
}

/* The same crash, into a crate that does not give, by a van of each armour. */
static float crash(PC_FLEET_KIND kind)
{
    PC_VEC2 at = {150.0f, 0.0f};
    PC_CONTROLS drive = {0};
    PC_BODY *wall;
    int i;

    pc_init_world(&world);
    wall = &world.bodies[PC_WORLD_HEAVY_CRATE];
    pc_set_polygon_position(&wall->shape, at);
    wall->type = PC_BODY_STATIC;
    wall->inverse_mass = wall->inverse_inertia = 0.0f;
    world.car_damage.kind = kind; /* La Bola's size and engine */
    drive.throttle = 1.0f;
    for (i = 0; i < 360 && world.car_damage.zones[PC_ZONE_FRONT] == 0.0f;
         i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = drive});
    }
    for (i = 0; i < 12; i++) { /* the whole crash */
        pc_step_world(&world, &(PC_INPUT){.controls = drive});
    }
    return world.car_damage.zones[PC_ZONE_FRONT];
}

static void test_armour(void)
{
    const float bola = crash(PC_FLEET_DELIVERY_A);
    const float nonna = crash(PC_FLEET_DELIVERY_B);
    const float sedan = crash(PC_FLEET_DELIVERY_D);

    CHECK(nonna > 0.0f && nonna < bola && bola < sedan && sedan < 1.0f);
}

/* La Bola is the van as it was before there were others. */
static void test_bola(void)
{
    PC_HANDLING before;

    pc_init_world(&world);
    before = world.handling;
    CHECK(before.mass == 1200.0f && before.inertia == 1800.0f);
    CHECK(before.engine_force == 6000.0f && before.engine_power == 110000.0f);
    CHECK(before.drag == 0.9f && before.friction == 1.0f);
    CHECK(before.center_height == 0.5f && before.brake_force == 11000.0f);
    CHECK(pc_get_van(PC_FLEET_DELIVERY_A)->tank_seconds == 300.0f);
    CHECK(pc_get_van(PC_FLEET_DELIVERY_A)->armour == 1.0f);
    CHECK(pc_set_player_van(&world, PC_FLEET_DELIVERY_B));
    CHECK(pc_set_player_van(&world, PC_FLEET_DELIVERY_A));
    CHECK(memcmp(&before, &world.handling, sizeof(before)) == 0);
}

static void test_each(void)
{
    static const int pizzas[4] = {3, 5, 8, 2};
    int i;

    for (i = 0; i < 4; i++) {
        const PC_FLEET_VEHICLE *size = &pc_fleet[kinds[i]];
        const PC_VAN *van = pc_get_van(kinds[i]);
        const PC_VEC2 at = {300.0f, 200.0f}, way = {0.0f, 1.0f};
        PC_CONTROLS drive = {0};
        int k;

        pc_init_world(&world);
        _pc_stand_vehicle(&world.car, PC_PLAYER_KIND, at, way);
        CHECK(pc_set_player_van(&world, kinds[i]));
        CHECK(world.car_damage.kind == kinds[i]);
        CHECK(van->pizzas == pizzas[i]);
        CHECK(van->price >= 10);
        CHECK(world.handling.mass == size->mass);
        CHECK(world.handling.engine_power == van->engine_power);
        CHECK(fabsf(world.car.collider.center[0] - at[0]) < 0.01f);
        CHECK(fabsf(world.car.collider.center[1] - at[1]) < 0.01f);
        CHECK(fabsf(world.car.collider.angle - 90.0f) < 0.01f);
        CHECK(fabsf(get_length() - size->length) < 0.01f);

        drive.throttle = 1.0f;
        for (k = 0; k < 120; k++) {
            pc_step_world(&world, &(PC_INPUT){.controls = drive});
        }
        CHECK(world.car.collider.center[1] > at[1] + 1.0f);
        CHECK(fabsf(1.0f - world.fuel - 1.0f / van->tank_seconds) < 1e-4f);

        _pc_tow_player(&world);
        CHECK(world.car_damage.kind == kinds[i]);
        CHECK(world.handling.mass == size->mass);
        CHECK(fabsf(get_length() - size->length) < 0.01f);
    }
    CHECK(!pc_set_player_van(&world, PC_FLEET_HATCHBACK));
    CHECK(world.car_damage.kind == PC_FLEET_DELIVERY_D);
}

static void put_van(float x, float y)
{
    world.car.chassis.position[0] = x / world.car.ppu;
    world.car.chassis.position[1] = y / world.car.ppu;
    pc_set_polygon_position(&world.car.collider, (PC_VEC2){x, y});
}

static void check_itself(PC_FLEET_KIND kind)
{
    CHECK(world.car_damage.kind == kind);
    CHECK(world.handling.mass == pc_fleet[kind].mass);
    CHECK(fabsf(get_length() - pc_fleet[kind].length) < 0.01f);
    CHECK(world.car_damage.zones[PC_ZONE_FRONT] == 0.25f);
    CHECK(world.car_damage.engine == 0.5f && world.fuel == 0.75f);
}

/* Onto a boat and off it, then into the sea and back. */
static void test_water(void)
{
    char error[128] = "";
    int i, k;

    CHECK(pc_parse_level(&level, COAST, error, sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
    for (i = 0; i < 4; i++) {
        pc_init_world(&world);
        CHECK(pc_apply_level(&world, &level, &network) == NULL);
        put_van(-430.0f, 0.0f);
        CHECK(pc_set_player_van(&world, kinds[i]));
        world.car_damage.zones[PC_ZONE_FRONT] = 0.25f;
        world.car_damage.engine = 0.5f;
        world.fuel = 0.75f;

        pc_step_world(&world, &(PC_INPUT){.seat = true});
        CHECK(pc_is_aboard(&world) && world.car_damage.kind == kinds[i]);
        pc_step_world(&world, &(PC_INPUT){.seat = true});
        CHECK(!pc_is_aboard(&world));
        check_itself(kinds[i]);

        put_van(1700.0f, 700.0f); /* open sea, clear of the crates */
        world.car_z = -world.heights.drop;
        for (k = 0; k < 2 * PC_SINK_STEPS && !world.sunk; k++) {
            pc_step_world(&world, &(PC_INPUT){0});
        }
        CHECK(world.sunk);
        check_itself(kinds[i]);
    }
}

static void test_aboard(void)
{
    PC_VEHICLE boat;

    pc_init_world(&world);
    world.boats.count = 1;
    world.boats.aboard = 1;
    world.boats.van = world.handling;
    boat = world.car;
    CHECK(pc_set_player_van(&world, PC_FLEET_DELIVERY_C));
    CHECK(memcmp(&boat, &world.car, sizeof(boat)) == 0);
    CHECK(world.boats.van.mass == 1800.0f);
    CHECK(world.handling.mass == 1200.0f);
    CHECK(world.car_damage.kind == PC_FLEET_DELIVERY_C);
}

int main(void)
{
    test_bola();
    test_each();
    test_armour();
    test_aboard();
    test_water();

    return report();
}
