/* Garages and filling stations: where they are, and what they do. */
#include <string.h>

#include "check.h"
#include "pc/world.h"

#include "world_internal.h"

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world;
static PC_PLAYER *const player = &world.players[0];

static const PC_CONTROLS idle, go = {.throttle = 1.0f},
                          back = {.throttle = -1.0f};

static void load(const char *text)
{
    char error[128] = "";

    if (!pc_parse_level(&level, text, error, sizeof(error))) {
        printf("%s\n", error);
        failures++;
    }
    CHECK(pc_build_road_network(&network, &level));
    pc_init_world(&world);
    CHECK(pc_apply_level(&world, &level, &network) == NULL);
}

/* Standing there, facing along degrees, clockwise from east. */
static void put_player(float x, float y, float degrees)
{
    const PC_VEC2 at = {x, y};
    const PC_VEC2 way = {cosf(degrees / 57.29578f), sinf(degrees / 57.29578f)};

    _pc_stand_vehicle(&player->car, PC_PLAYER_KIND, at, way);
}

static void step(const PC_CONTROLS *input, int steps)
{
    int i;

    for (i = 0; i < steps; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = *input});
    }
}

static void test_places(void)
{
    static char many[1024];
    char error[128];
    PC_VEC2 at;
    PC_HIT_REF hit;
    int i;

    load("building garage 1000 0 angle 90\nbuilding house 1500 0\n"
         "building gas_station 0 900");
    CHECK(world.service_count == 2);
    CHECK(world.services[0].kind == PC_SERVICE_REPAIR &&
          world.services[1].kind == PC_SERVICE_FUEL);
    /* At 90 it faces west. */
    pc_get_service_place(&world.services[0], 50.0f, 0.0f, at);
    CLOSE(at[0], 950.0, 1e-2);
    CLOSE(at[1], 0.0, 1e-2);
    pc_get_service_offset(&world.services[0], (PC_VEC2){950.0f, -20.0f}, at);
    CLOSE(at[0], 50.0, 1e-2);
    CLOSE(at[1], -20.0, 1e-2);

    /* The island is 100 px south of the shop's middle. */
    CHECK(_pc_find_obstacles(&world, (PC_VEC2){49.0f, 1009.0f}, 0.0f, &hit,
                             1) == 1);
    CHECK(hit.type == PC_HIT_PUMPS && hit.index == 1);
    CHECK(_pc_find_obstacles(&world, (PC_VEC2){0.0f, 1010.0f}, 0.0f, &hit,
                             1) == 0);
    CHECK(_pc_find_obstacles(&world, (PC_VEC2){51.0f, 1000.0f}, 0.0f, &hit,
                             1) == 0);

    many[0] = '\0';
    for (i = 0; i <= PC_MAX_SERVICES; i++) {
        snprintf(many + strlen(many), sizeof(many) - strlen(many),
                 "building garage %d 900\n", i * 200 - 2000);
    }
    CHECK(pc_parse_level(&level, many, error, sizeof(error)));
    pc_init_world(&world);
    CHECK(pc_apply_level(&world, &level, &network) != NULL);
    CHECK(world.service_count == PC_MAX_SERVICES);
}

/* A car stops at the island, and passes on both sides of it. */
static void test_pumps(void)
{
    static const float sides[2] = {-25.0f, 25.0f};
    int i, k;
    bool hit = false;

    load("building gas_station 0 900");
    put_player(-110.0f, 1000.0f, 0.0f);
    for (i = 0; i < 360; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = go});
        for (k = 0; k < world.hit_count; k++) {
            hit = hit || world.hits[k].a.type == PC_HIT_PUMPS ||
                  world.hits[k].b.type == PC_HIT_PUMPS;
        }
        CHECK(player->car.collider.center[0] < -60.0f);
    }
    CHECK(hit);
    for (k = 0; k < 2; k++) {
        load("building gas_station 0 900");
        put_player(-110.0f, 1000.0f + sides[k], 0.0f);
        for (i = 0; i < 600 && player->car.collider.center[0] < 110.0f; i++) {
            pc_step_world(&world, &(PC_INPUT){.controls = go});
            CHECK(!player->touching);
        }
        CHECK(player->car.collider.center[0] >= 110.0f);
    }
}

/* Empty, it crawls both ways and still brakes. */
static void test_empty(void)
{
    float speed;

    load("building gas_station 0 900");
    put_player(-900.0f, 700.0f, 0.0f);
    player->fuel = 0.0f;
    step(&go, 600);
    speed = pc_get_player_speed(player);
    CHECK(speed > 3.0f && speed < 7.5f);
    CHECK(player->car.collider.center[0] > -900.0f + 20.0f);
    step(&back, 600);
    speed = pc_get_player_speed(player);
    CHECK(speed > 3.0f && speed < 7.5f && player->car.velocity[0] < 0.0f);

    put_player(-900.0f, 700.0f, 0.0f);
    player->car.velocity[0] =
        10.0f * player->handling.pixels_per_meter / player->car.ppu;
    step(&go, 60); /* it rolls on, and is not driven */
    CHECK(pc_get_player_speed(player) < 36.0f);
    speed = pc_get_player_speed(player);
    step(&back, 60);
    CHECK(pc_get_player_speed(player) < speed - 8.0f);
    CHECK(player->fuel == 0.0f);
}

static void test_filling(void)
{
    load("building gas_station 0 900");
    put_player(0.0f, 970.0f, 0.0f);
    player->fuel = 0.0f;
    step(&idle, 240);
    CLOSE(player->fuel, 0.5, 0.02);
    step(&idle, 360);
    CHECK(player->fuel == 1.0f);

    /* Not from the street, nor in passing. */
    put_player(0.0f, 1060.0f, 0.0f);
    player->fuel = 0.5f;
    step(&idle, 120);
    CHECK(player->fuel == 0.5f);
    put_player(-70.0f, 970.0f, 0.0f);
    player->car.velocity[0] =
        8.0f * player->handling.pixels_per_meter / player->car.ppu;
    step(&idle, 30);
    CHECK(player->fuel == 0.5f);
}

static void set_damage(float zones, float engine)
{
    int i;

    for (i = 0; i < PC_DAMAGE_ZONES; i++) {
        player->car_damage.zones[i] = zones;
    }
    player->car_damage.engine = engine;
}

static void test_garage(void)
{
    load("building garage 600 600");
    CLOSE(pc_get_player_health(player), 1.0, 1e-6);
    /* The wall is at 655 and the street at 681. */
    put_player(600.0f, 668.0f, 180.0f);
    set_damage(0.5f, 0.25f);
    CLOSE(pc_get_player_health(player), 1.0 - 2.5 / 3.0, 1e-5);
    step(&idle, 120);
    CLOSE(player->car_damage.zones[PC_ZONE_LEFT], 0.25, 0.01);
    CLOSE(player->car_damage.engine, 0.0, 0.01);
    step(&idle, 180);
    CLOSE(pc_get_player_health(player), 1.0, 1e-6);
    /* Nose in is enough; beside it is not. */
    put_player(600.0f, 685.0f, 270.0f);
    set_damage(0.5f, 0.0f);
    step(&idle, 60);
    CHECK(player->car_damage.zones[PC_ZONE_REAR] < 0.45f);
    put_player(700.0f, 668.0f, 270.0f);
    set_damage(0.5f, 0.0f);
    step(&idle, 60);
    CHECK(player->car_damage.zones[PC_ZONE_REAR] == 0.5f);
}

/* Towed with a view cut, to the nearest garage that has room. */
static void test_tow(void)
{
    load("building garage 600 600\nbuilding garage -1500 600 angle 90\n"
         "building gas_station 300 -600");
    put_player(300.0f, 100.0f, 0.0f);
    player->view.zoom_factor = 1.5f;
    player->fuel = 0.25f;
    set_damage(0.25f, 0.99f);
    step(&idle, 1);
    CHECK(!player->sunk); /* something is left */
    set_damage(0.25f, 1.0f);
    step(&idle, 1);
    CHECK(player->sunk);
    CLOSE(player->car.collider.center[0], 600.0, 1e-2);
    CLOSE(player->car.collider.center[1], 668.0, 1e-2);
    CLOSE(fabsf(remainderf(player->car.collider.angle, 360.0f)), 180.0, 1e-2);
    CLOSE(player->view.position[0], 600.0, 1.0);
    CLOSE(player->view.zoom_factor, 1.5, 1e-6);
    CLOSE(pc_get_player_health(player), 1.0, 1e-6);
    CLOSE(player->fuel, 0.25, 1e-6); /* it is no filling station */
    step(&idle, 1);
    CHECK(!player->sunk && !player->touching);

    /* With a crate there, the other one; it faces west. */
    pc_set_polygon_position(&world.bodies[PC_WORLD_CRATE].shape,
                            (PC_VEC2){600.0f, 672.0f});
    put_player(300.0f, 100.0f, 0.0f);
    set_damage(1.0f, 1.0f);
    step(&idle, 1);
    CHECK(player->sunk);
    CLOSE(player->car.collider.center[0], -1568.0, 1e-2);
    CLOSE(player->car.collider.center[1], 600.0, 1e-2);

    /* No garage and no lanes: where the game starts. */
    load("building gas_station 300 -600");
    put_player(300.0f, 100.0f, 0.0f);
    set_damage(1.0f, 1.0f);
    step(&idle, 1);
    CHECK(player->sunk && pc_get_player_health(player) == 1.0f);
    CLOSE(player->car.collider.center[0], 0.0, 1e-2);
}

int main(void)
{
    test_places();
    test_pumps();
    test_empty();
    test_filling();
    test_garage();
    test_tow();

    return report();
}
