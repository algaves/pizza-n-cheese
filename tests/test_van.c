/* The delivery vehicles' numbers, and the player changing between them. */
#include <math.h>
#include <string.h>

#include "pc/van.h"

#include "check.h"
#include "world_internal.h"

static PC_WORLD world;
static PC_PLAYER *const player = &world.players[0];

static const PC_FLEET_KIND kinds[4] = {
    PC_FLEET_DELIVERY_A, PC_FLEET_DELIVERY_B, PC_FLEET_DELIVERY_C,
    PC_FLEET_DELIVERY_D};

/* Of the collider's first side, which lies along the vehicle. */
static float get_length(void)
{
    const PC_POLYGON *p = &player->car.collider;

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
    player->car_damage.kind = kind; /* La Bola's size and engine */
    drive.throttle = 1.0f;
    for (i = 0; i < 360 && player->car_damage.zones[PC_ZONE_FRONT] == 0.0f;
         i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = drive});
    }
    for (i = 0; i < 12; i++) { /* the whole crash */
        pc_step_world(&world, &(PC_INPUT){.controls = drive});
    }
    return player->car_damage.zones[PC_ZONE_FRONT];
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
    before = player->handling;
    CHECK(before.mass == 1200.0f && before.inertia == 1800.0f);
    CHECK(before.engine_force == 6000.0f && before.engine_power == 110000.0f);
    CHECK(before.drag == 0.9f && before.friction == 1.0f);
    CHECK(before.center_height == 0.5f && before.brake_force == 11000.0f);
    CHECK(pc_get_van(PC_FLEET_DELIVERY_A)->tank_seconds == 300.0f);
    CHECK(pc_get_van(PC_FLEET_DELIVERY_A)->armour == 1.0f);
    CHECK(pc_set_player_van(player, PC_FLEET_DELIVERY_B));
    CHECK(pc_set_player_van(player, PC_FLEET_DELIVERY_A));
    CHECK(memcmp(&before, &player->handling, sizeof(before)) == 0);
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
        _pc_stand_vehicle(&player->car, PC_PLAYER_KIND, at, way);
        CHECK(pc_set_player_van(player, kinds[i]));
        CHECK(player->car_damage.kind == kinds[i]);
        CHECK(van->pizzas == pizzas[i]);
        CHECK(van->price >= 10);
        CHECK(player->handling.mass == size->mass);
        CHECK(player->handling.engine_power == van->engine_power);
        CHECK(fabsf(player->car.collider.center[0] - at[0]) < 0.01f);
        CHECK(fabsf(player->car.collider.center[1] - at[1]) < 0.01f);
        CHECK(fabsf(player->car.collider.angle - 90.0f) < 0.01f);
        CHECK(fabsf(get_length() - size->length) < 0.01f);

        drive.throttle = 1.0f;
        for (k = 0; k < 120; k++) {
            pc_step_world(&world, &(PC_INPUT){.controls = drive});
        }
        CHECK(player->car.collider.center[1] > at[1] + 1.0f);
        CHECK(fabsf(1.0f - player->fuel - 1.0f / van->tank_seconds) < 1e-4f);

        _pc_tow_player(&world, player);
        CHECK(player->car_damage.kind == kinds[i]);
        CHECK(player->handling.mass == size->mass);
        CHECK(fabsf(get_length() - size->length) < 0.01f);
    }
    CHECK(!pc_set_player_van(player, PC_FLEET_HATCHBACK));
    CHECK(player->car_damage.kind == PC_FLEET_DELIVERY_D);
}

static void test_aboard(void)
{
    PC_VEHICLE boat;

    pc_init_world(&world);
    world.boats.count = 1;
    player->aboard = 1;
    player->van = player->handling;
    boat = player->car;
    CHECK(pc_set_player_van(player, PC_FLEET_DELIVERY_C));
    CHECK(memcmp(&boat, &player->car, sizeof(boat)) == 0);
    CHECK(player->van.mass == 1800.0f);
    CHECK(player->handling.mass == 1200.0f);
    CHECK(player->car_damage.kind == PC_FLEET_DELIVERY_C);
}

int main(void)
{
    test_bola();
    test_each();
    test_armour();
    test_aboard();

    return report();
}
