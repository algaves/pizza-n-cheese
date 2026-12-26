/* Garages and filling stations: where they are, and what they do. */
#include <string.h>

#include "check.h"
#include "pc/world.h"

#include "world_internal.h"

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world;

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

    _pc_stand_vehicle(&world.car, PC_PLAYER_KIND, at, way);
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
    const PC_CONTROLS go = {1.0f, 0.0f, false, 0.0f, false};
    int i, k;
    bool hit = false;

    load("building gas_station 0 900");
    put_player(-110.0f, 1000.0f, 0.0f);
    for (i = 0; i < 360; i++) {
        pc_step_world(&world, &go);
        for (k = 0; k < world.hit_count; k++) {
            hit = hit || world.hits[k].a.type == PC_HIT_PUMPS ||
                  world.hits[k].b.type == PC_HIT_PUMPS;
        }
        CHECK(world.car.collider.center[0] < -60.0f);
    }
    CHECK(hit);
    for (k = 0; k < 2; k++) {
        load("building gas_station 0 900");
        put_player(-110.0f, 1000.0f + sides[k], 0.0f);
        for (i = 0; i < 600 && world.car.collider.center[0] < 110.0f; i++) {
            pc_step_world(&world, &go);
            CHECK(!world.touching);
        }
        CHECK(world.car.collider.center[0] >= 110.0f);
    }
}

int main(void)
{
    test_places();
    test_pumps();

    return report();
}
