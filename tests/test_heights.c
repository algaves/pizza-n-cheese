/* The land, the sand, the ramps and the sea; falling and climbing. */
#include <math.h>

#include "check.h"
#include "pc/collision.h"
#include "pc/world.h"

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world;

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
    PC_VEHICLE *v = &world.car;
    PC_VEC2 at = {x, y};
    PC_VEC2 move = {x - v->collider.center[0], y - v->collider.center[1]};

    pc_translate_polygon(&world.sensor, move);
    pc_set_polygon_position(&v->collider, at);
    v->chassis.position[0] = x / v->ppu;
    v->chassis.position[1] = y / v->ppu;
    v->chassis.angle = -heading;
    pc_set_polygon_angle(&v->collider, heading);
    v->velocity[0] = speed / v->ppu;
    v->velocity[1] = v->angular_velocity = 0.0f;
    world.car_z = z;
    world.car_vz = 0.0f;
}

static void step(int count)
{
    static const PC_CONTROLS none = {0};
    int i;

    for (i = 0; i < count; i++) {
        pc_step_world(&world, &none);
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
    pc_get_slope(&world.heights, 1495.0f, 0.0f, downhill);
    CHECK(downhill[0] > 0.0f);
    CLOSE(downhill[1], 0.0, 1e-6);
}

static void test_fall(void)
{
    load(ISLAND);
    put(-1800.0f, 0.0f, 0.0f, 180.0f, 0.0f);
    step(10);
    CHECK(world.car_z < 0.0f && world.car_z > -PC_SEA_DROP);
    step(110);
    CLOSE(world.car_z, -PC_SEA_DROP, 0.1);
}

static void test_wall_from_below(void)
{
    load(ISLAND);
    put(-1600.0f, 0.0f, -PC_SEA_DROP, 0.0f, 150.0f);
    step(PC_SINK_STEPS / 2);
    CHECK(world.car.collider.center[0] < -1495.0f);
    CHECK(world.car_z < -PC_SEA_DROP / 2.0f);
}

int main(void)
{
    test_ground();
    test_no_sea();
    test_ramp();
    test_fall();
    test_wall_from_below();
    return report();
}
