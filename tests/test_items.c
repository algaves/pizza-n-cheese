/* The items: how a level places them, who takes them and what they give. */
#include <string.h>

#include "check.h"
#include "pc/world.h"
#include "read_level.h"

#include "world_internal.h"

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world;
static PC_PLAYER *const player = &world.players[0];

static const PC_CONTROLS idle;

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

static void put_player(float x, float y)
{
    const PC_VEC2 at = {x, y}, way = {1.0f, 0.0f};

    _pc_stand_vehicle(&player->car, PC_PLAYER_KIND, at, way);
}

static void step(int steps)
{
    int i;

    for (i = 0; i < steps; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
    }
}

static void test_lines(void)
{
    static const char *const bad[] = {"item", "item fuel 1", "item cake 1 2",
                                      "item fuel 1 2 3", "item fuel x 2"};
    static char many[2048];
    char error[128];
    int i;

    for (i = 0; i < COUNT(bad); i++) {
        CHECK(!pc_parse_level(&level, bad[i], error, sizeof(error)));
    }
    /* A new statement also ends a road that was left open. */
    CHECK(!pc_parse_level(&level, "road 80\n0 0\n9 9\nitem fuel 1 2", error,
                          sizeof(error)));
    load("item fuel 700 -10\nitem wrench 800 20.5");
    CHECK(world.item_count == 2);
    CHECK(world.items[1].kind == PC_ITEM_WRENCH && world.items[1].wait == 0);
    CHECK(world.items[1].at[0] == 800.0f && world.items[1].at[1] == 20.5f);

    many[0] = '\0';
    for (i = 0; i < PC_MAX_ITEMS; i++) {
        strcat(many, "item fuel 900 900\n");
    }
    CHECK(pc_parse_level(&level, many, error, sizeof(error)));
    strcat(many, "item fuel 900 900\n");
    CHECK(!pc_parse_level(&level, many, error, sizeof(error)));
}

static void test_taking(void)
{
    int i;

    load("item fuel 700 600\nitem wrench 900 600");
    player->fuel = 0.25f;
    put_player(660.0f, 600.0f); /* its nose at 680.5: not yet */
    step(10);
    CHECK(world.items[0].wait == 0 && player->fuel == 0.25f);
    put_player(671.0f, 600.0f);
    step(1);
    CHECK(world.items[0].wait > 0 && player->fuel == 0.75f);
    step(60); /* once */
    CHECK(player->fuel == 0.75f);
    for (i = 0; i < 7300 && world.items[0].wait > 1; i++) {
        step(1);
    }
    CHECK(i > 7000 && player->fuel == 0.75f);
    step(2); /* there again, and he is still on it */
    CHECK(player->fuel == 1.0f);

    player->car_damage.zones[PC_ZONE_LEFT] = 0.75f;
    player->car_damage.engine = 0.25f;
    put_player(900.0f, 617.0f); /* beside it */
    step(1);
    CLOSE(player->car_damage.zones[PC_ZONE_LEFT], 0.25, 1e-6);
    CHECK(player->car_damage.engine == 0.0f);
}

/* From below, on the water under a bridge, nothing is taken. */
static void test_heights(void)
{
    load("sea\nisland grass\n-1200 -1200\n1200 -1200\n1200 1200\n"
         "-1200 1200\nclose\nitem fuel 1700 0\nitem fuel 700 0");
    player->fuel = 0.25f;
    player->sails = true;
    put_player(1700.0f, 0.0f);
    player->car_z = -world.heights.drop;
    step(5);
    CHECK(player->fuel == 0.25f);
    put_player(700.0f, 0.0f);
    player->car_z = player->car_vz = 0.0f;
    step(5);
    CHECK(player->fuel == 0.75f);
}

/* A minute afloat; then it sinks as any other. */
static void test_helm(void)
{
    int i;

    load("sea\nisland grass\n-1200 -1200\n1200 -1200\n1200 1200\n"
         "-1200 1200\nclose\nitem helm 700 0\nitem helm 700 600");
    put_player(700.0f, 0.0f);
    step(1);
    CHECK(player->sails && player->sail_steps == PC_SAIL_STEPS);
    step(100);
    CHECK(player->sail_steps == PC_SAIL_STEPS - 100);
    put_player(700.0f, 600.0f); /* another one starts it again */
    step(1);
    CHECK(player->sail_steps == PC_SAIL_STEPS);
    put_player(1700.0f, 0.0f);
    player->car_z = -world.heights.drop;
    step(PC_SAIL_STEPS - 1);
    CHECK(player->sails && player->sea_steps == 0);
    step(1);
    CHECK(!player->sails && player->sail_steps == 0);
    for (i = 0; i < 2 * PC_SINK_STEPS && !player->sunk; i++) {
        step(1);
    }
    CHECK(player->sunk);

    /* The B key's has no end, and an item does not give it one. */
    player->sails = true;
    world.items[0].wait = 0;
    put_player(700.0f, 0.0f);
    step(2);
    CHECK(world.items[0].wait > 0 && player->sails && player->sail_steps == 0);
}

/* Those of the shipped level lie clear of what is solid. */
static void test_map(void)
{
    PC_HIT_REF hit;
    int kinds[PC_ITEM_KINDS] = {0};
    int i;

    load(read_level_text(PC_MAP_FILE));
    for (i = 0; i < world.item_count; i++) {
        kinds[world.items[i].kind]++;
        CHECK(_pc_find_obstacles(&world, world.items[i].at, 8.0f, &hit, 1) ==
              0);
        CHECK(pc_get_height(&world.heights, world.items[i].at[0],
                            world.items[i].at[1]) == 0.0f);
    }
    for (i = 0; i < PC_ITEM_KINDS; i++) {
        CHECK(kinds[i] >= 8);
    }
}

int main(void)
{
    test_lines();
    test_taking();
    test_heights();
    test_helm();
    test_map();

    return report();
}
