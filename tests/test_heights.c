/* The land, the sand, the ramps and the sea; falling and climbing. */
#include <math.h>

#include "check.h"
#include "pc/collision.h"
#include "pc/world.h"

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world;
static PC_PLAYER *const player = &world.players[0];

/* A square island: a sea wall in the west, a beach in the east. */
#define ISLAND                                                                \
    "sea\nisland grass\n-1200 -1200 0\n1200 -1200 100\n1200 1200 100\n"       \
    "-1200 1200 0\nclose\n"

static void load(const char *text)
{
    char error[128] = "";

    CHECK(pc_parse_level(&level, text, error, sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
    pc_init_world(&world);
    CHECK(pc_apply_level(&world, &level, &network) == NULL);
}

static float height(float x, float y)
{
    return pc_get_height(&world.heights, x, y);
}

/* Heading degrees clockwise from east, at speed in pixels/s. */
static void put(float x, float y, float z, float heading, float speed)
{
    PC_VEHICLE *v = &player->car;
    PC_VEC2 at = {x, y};
    PC_VEC2 move = {x - v->collider.center[0], y - v->collider.center[1]};

    pc_translate_polygon(&player->sensor, move);
    pc_set_polygon_position(&v->collider, at);
    v->chassis.position[0] = x / v->ppu;
    v->chassis.position[1] = y / v->ppu;
    v->chassis.angle = -heading;
    pc_set_polygon_angle(&v->collider, heading);
    v->velocity[0] = speed / v->ppu;
    v->velocity[1] = v->angular_velocity = 0.0f;
    player->car_z = z;
    player->car_vz = 0.0f;
}

static void step(int count)
{
    static const PC_CONTROLS none = {0};
    int i;

    for (i = 0; i < count; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = none});
    }
}

static void test_ground(void)
{
    float z;

    load(ISLAND);
    CLOSE(world.heights.drop, PC_SEA_DROP, 1e-6);
    CLOSE(height(0.0f, 0.0f), 0.0, 1e-6);
    CLOSE(height(-1500.0f, 0.0f), -PC_SEA_DROP, 1e-6);
    /* The sand, between its wall and the water. */
    z = height(1450.0f, 0.0f);
    CHECK(z > -PC_SEA_DROP && z < -PC_SEA_DROP + PC_SAND_FALL);
}

static void test_no_sea(void)
{
    load("zone grass 0 0 100 100\n");
    CLOSE(world.heights.drop, 0.0, 1e-6);
    CLOSE(height(5000.0f, 5000.0f), 0.0, 1e-6);
}

static void test_ramp(void)
{
    PC_VEC2 downhill;
    float along, top, middle, end;

    load(ISLAND "ramp 1395 0 0 200 90\n");
    CHECK(pc_find_ramp(&world.heights, 1495.0f, 0.0f, &along) != NULL);
    CLOSE(along, 0.5, 0.01);
    CHECK(pc_find_ramp(&world.heights, 1495.0f, 60.0f, &along) == NULL);
    top = height(1396.0f, 0.0f);
    middle = height(1495.0f, 0.0f);
    end = height(1594.0f, 0.0f);
    CHECK(top > -2.0f && middle < top && end < middle);
    pc_get_slope(&world.heights, 1495.0f, 0.0f, false, downhill);
    CHECK(downhill[0] > 0.0f);
    CLOSE(downhill[1], 0.0, 1e-6);
}

static void test_fall(void)
{
    load(ISLAND);
    put(-1800.0f, 0.0f, 0.0f, 180.0f, 0.0f);
    step(10);
    CHECK(player->car_z < 0.0f && player->car_z > -PC_SEA_DROP);
    step(110);
    CLOSE(player->car_z, -PC_SEA_DROP, 0.1);
}

static void test_wall_from_below(void)
{
    load(ISLAND);
    put(-1600.0f, 0.0f, -PC_SEA_DROP, 0.0f, 150.0f);
    step(PC_SINK_STEPS / 2);
    CHECK(player->car.collider.center[0] < -1495.0f);
    CHECK(player->car_z < -PC_SEA_DROP / 2.0f);
}

/* A slow roll off a wall lands half over it, and can drive on. */
static void test_slow_drop(void)
{
    static const PC_CONTROLS go = {.throttle = 1.0f};
    float x;
    int i;

    load(ISLAND);
    put(-1500.0f, 0.0f, 0.0f, 180.0f, 30.0f);
    for (i = 0; i < 600 && player->car_z > -PC_SEA_DROP + 1.0f; i++) {
        step(1);
    }
    x = player->car.collider.center[0];
    for (i = 0; i < 100; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = go});
    }
    CHECK(player->car.collider.center[0] < x - 5.0f);
}

/* A pier narrower than a cell is at the land's height all along. */
static void test_pier(void)
{
    float t;

    load(ISLAND "path 26 planks\n1400 7\n1900 263\nend\n");
    for (t = 0.0f; t <= 1.0f; t += 0.005f) {
        CLOSE(height(1400.0f + 500.0f * t, 7.0f + 256.0f * t), 0.0, 1e-6);
    }
}

/* From just past its foot, up a ramp again. */
static void test_climb(void)
{
    static const PC_CONTROLS go = {.throttle = 1.0f};
    int i;

    load(ISLAND "ramp 1395 0 0 200 90\n");
    put(1610.0f, 0.0f, -PC_SEA_DROP, 180.0f, 0.0f);
    for (i = 0; i < 600 && player->car.collider.center[0] > 1420.0f; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = go});
    }
    CHECK(player->car.collider.center[0] <= 1420.0f);
    CHECK(player->car_z > -10.0f);
}

/* A mound of sand is climbed as a ramp is. */
static float get_clearance(void)
{
    return player->car_z - pc_get_height(&world.heights,
                                         player->car.collider.center[0],
                                       player->car.collider.center[1]);
}

static void test_jump(void)
{
    static const PC_CONTROLS go = {.throttle = 1.0f};
    static const PC_CONTROLS none = {.throttle = 0.0f};
    float highest = 0.0f, angle;
    int i, steps;

    /* Fast up a ramp: it leaves the top, flies and lands. */
    load(ISLAND "ramp 1395 0 0 150 100\n");
    put(1540.0f, 0.0f, pc_get_height(&world.heights, 1540.0f, 0.0f), 180.0f,
        250.0f);
    for (i = 0; i < 240; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = go});
        highest = fmaxf(highest, player->car_z);
    }
    CHECK(highest > 4.0f);
    CHECK(fabsf(get_clearance()) < 0.5f);

    /* Off a wall it falls as a thing does, turning on as it was. */
    load(ISLAND);
    put(1600.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    player->car.angular_velocity = 2.0;
    angle = (float)player->car.chassis.angle;
    for (steps = 0; steps < 400 && get_clearance() > 0.0f; steps++) {
        pc_step_world(&world, &(PC_INPUT){.controls = none});
    }
    CHECK(steps > 100 && steps < 118); /* 4 m take 0.9 s */
    CHECK(fabsf((float)player->car.chassis.angle - angle) > 60.0f);

    /* Gently down a ramp the tyres stay on it. */
    load(ISLAND "ramp 1395 0 0 150 100\n");
    put(1390.0f, 0.0f, 0.0f, 0.0f, 30.0f);
    highest = 0.0f;
    for (i = 0; i < 480; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = none});
        highest = fmaxf(highest, get_clearance());
    }
    CHECK(highest < 2.0f); /* the tyres hold up to 2 px off the ground */
}

/* What a driver would feel as a jerk, a launch or a lift. */
static void test_no_jerks(void)
{
    static const PC_CONTROLS none = {.throttle = 0.0f};
    float highest = -PC_SEA_DROP, was[2];
    int i;

    /* Fast down a ramp: no step carries it twice as far. */
    load(ISLAND "ramp 1395 0 0 150 100\n");
    put(1360.0f, 0.0f, 0.0f, 0.0f, 200.0f);
    for (i = 0; i < 120; i++) {
        was[0] = player->car.collider.center[0];
        was[1] = player->car.collider.center[1];
        pc_step_world(&world, &(PC_INPUT){.controls = none});
        CHECK(hypotf(player->car.collider.center[0] - was[0],
                     player->car.collider.center[1] - was[1]) < 2.5f);
    }

    /* Across a mound: it is not thrown sky high. */
    load(ISLAND "ramp 1395 0 0 150 100 sand\n");
    put(1410.0f, 130.0f, pc_get_height(&world.heights, 1410.0f, 130.0f),
        270.0f, 130.0f);
    for (i = 0; i < 360; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = none});
        highest = fmaxf(highest, player->car_z);
    }
    CHECK(highest < 20.0f);

    /* Beside it the wall is a wall. */
    put(1470.0f, 60.0f, -PC_SEA_DROP, 180.0f, 120.0f);
    for (i = 0; i < 360; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = none});
        CHECK(player->car_z < -8.0f);
    }
}

static void test_mound(void)
{
    static const PC_CONTROLS go = {.throttle = 1.0f};
    int i;

    load(ISLAND "ramp 1395 0 0 150 100 sand\n");
    CHECK(world.heights.ramps[0].sand);
    put(1560.0f, 0.0f, -PC_SEA_DROP, 180.0f, 0.0f);
    for (i = 0; i < 900 && player->car.collider.center[0] > 1380.0f; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = go});
    }
    CHECK(player->car.collider.center[0] <= 1380.0f);
    CHECK(player->car_z > -8.0f);

    /* No side of it is a wall: from beside it, across its middle. */
    put(1470.0f, 130.0f, pc_get_height(&world.heights, 1470.0f, 130.0f),
        270.0f, 0.0f);
    for (i = 0; i < 900 && player->car.collider.center[1] > -100.0f; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = go});
    }
    CHECK(player->car.collider.center[1] < 0.0f);
}

int main(void)
{
    test_mound();
    test_jump();
    test_no_jerks();
    test_slow_drop();
    test_pier();
    test_climb();
    test_ground();
    test_no_sea();
    test_ramp();
    test_fall();
    test_wall_from_below();
    return report();
}
