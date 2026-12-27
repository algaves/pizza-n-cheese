/* The delivery vehicles' numbers, and the player changing between them. */
#include <math.h>
#include <string.h>

#include "pc/van.h"

#include "check.h"
#include "world_internal.h"

static PC_WORLD world;

static const PC_FLEET_KIND kinds[4] = {
    PC_FLEET_DELIVERY_A, PC_FLEET_DELIVERY_B, PC_FLEET_DELIVERY_C,
    PC_FLEET_DELIVERY_D};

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
        float length = 0.0f;
        int k;

        pc_init_world(&world);
        _pc_stand_vehicle(&world.car, PC_PLAYER_KIND, at, way);
        CHECK(pc_set_player_van(&world, kinds[i]));
        CHECK(world.car_damage.kind == kinds[i]);
        CHECK(van->pizzas == pizzas[i]);
        CHECK(world.handling.mass == size->mass);
        CHECK(world.handling.engine_power == van->engine_power);
        CHECK(fabsf(world.car.collider.center[0] - at[0]) < 0.01f);
        CHECK(fabsf(world.car.collider.center[1] - at[1]) < 0.01f);
        CHECK(fabsf(world.car.collider.angle - 90.0f) < 0.01f);
        for (k = 0; k < world.car.collider.count; k++) {
            length = fmaxf(length, fabsf(world.car.collider.y[k] - at[1]));
        }
        CHECK(fabsf(length - size->length / 2.0f) < 0.01f);

        drive.throttle = 1.0f;
        for (k = 0; k < 120; k++) {
            pc_step_world(&world, &drive);
        }
        CHECK(world.car.collider.center[1] > at[1] + 1.0f);
        CHECK(fabsf(1.0f - world.fuel - 1.0f / van->tank_seconds) < 1e-4f);

        _pc_tow_player(&world);
        CHECK(world.car_damage.kind == kinds[i]);
        CHECK(world.handling.mass == size->mass);
    }
    CHECK(!pc_set_player_van(&world, PC_FLEET_HATCHBACK));
    CHECK(world.car_damage.kind == PC_FLEET_DELIVERY_D);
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
    test_aboard();

    return report();
}
