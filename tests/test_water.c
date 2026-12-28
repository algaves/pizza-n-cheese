/* The deep sea: who sinks in it, and where they come back. */
#include <string.h>

#include "check.h"
#include "pc/collision.h"
#include "pc/world.h"

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world, twin;
static PC_PLAYER *const player = &world.players[0];

/* A square island with a ring road, a street across it and a pond. */
#define ISLAND                                                                \
    "sea\nisland grass\n-1200 -1200 60\n1200 -1200 60\n1200 1200 60\n"        \
    "-1200 1200 60\nclose\n"                                                  \
    "road 100\n-800 -800\n0 -900\n800 -800\n900 0\n800 800\n0 900\n"          \
    "-800 800\n-900 0\nclose\n"                                               \
    "road 100\n-900 0\n0 0\n900 0\nend\n"                                     \
    "area water\n-500 -500\n500 -500\n500 -150\n-500 -150\nclose\n"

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

static void put(PC_VEHICLE *v, float x, float y)
{
    PC_VEC2 at = {x, y};

    v->chassis.position[0] = x / v->ppu;
    v->chassis.position[1] = y / v->ppu;
    v->velocity[0] = v->velocity[1] = v->angular_velocity = 0.0f;
    pc_set_polygon_position(&v->collider, at);
}

/* And what it detects things with. */
static void put_player(float x, float y)
{
    const float *from = player->car.collider.center;
    PC_VEC2 move = {x - from[0], y - from[1]};

    pc_translate_polygon(&player->sensor, move);
    put(&player->car, x, y);
}

static bool is_under(const PC_VEHICLE *v, PC_TERRAIN_TYPE terrain)
{
    const PC_TERRAIN_MAP map = pc_get_world_map(&world);

    return pc_get_terrain_at(&map, v->collider.center[0],
                             v->collider.center[1]) == terrain;
}

/* Steps until the car sinks; the steps, or -1. */
static int sink(PC_WORLD *w, int limit)
{
    static const PC_CONTROLS none = {0};
    int i;

    w->players[0].car_z =
        pc_get_height(&w->heights, w->players[0].car.collider.center[0],
                      w->players[0].car.collider.center[1]);
    w->players[0].car_vz = 0.0f;
    for (i = 1; i <= limit; i++) {
        pc_step_world(w, &(PC_INPUT){.controls = none});
        if (w->players[0].sunk) {
            return i;
        }
    }
    return -1;
}

/* It stands on a lane, facing along it, with nothing near. */
static void check_back(void)
{
    const PC_TRAFFIC_MAP *map = &world.traffic.map;
    const float *car = player->car.collider.center;
    float nearest = 1e6f, turned = 180.0f;
    int i, k;

    for (i = 0; i < map->lane_count; i++) {
        for (k = 0; k < map->tracks[i].count - 1; k++) {
            const PC_TRACK_POINT *p = &map->points[map->tracks[i].first + k];
            const float away = hypotf(p->x - car[0], p->y - car[1]);

            if (away < nearest) {
                nearest = away;
                turned = remainderf(atan2f(p[1].y - p->y, p[1].x - p->x) *
                                            57.29578f -
                                        player->car.collider.angle,
                                    360.0f);
            }
        }
    }
    CHECK(nearest < 2.0f);
    CLOSE(turned, 0.0, 3.0);
    for (i = 0; i < world.traffic.count; i++) {
        const float *other =
            world.traffic.cars[i].vehicle.collider.center;

        CHECK(hypotf(other[0] - car[0], other[1] - car[1]) > 140.0f);
    }
    CLOSE(player->car.velocity[0], 0.0, 1e-6);
    CLOSE(player->car.velocity[1], 0.0, 1e-6);
    CLOSE(player->view.position[0], car[0], 1.0);
    CLOSE(player->view.position[1], car[1], 1.0);
    CLOSE(player->sensor.center[0],
          car[0] + 50.0f * cosf(player->car.collider.angle / 57.29578f), 1.0);
    CLOSE(player->sensor.center[1],
          car[1] + 50.0f * sinf(player->car.collider.angle / 57.29578f), 1.0);
}

static void test_player(void)
{
    static const PC_CONTROLS none = {0};
    PC_VEC2 first;
    int i;

    load(ISLAND "traffic 20");
    CHECK(world.traffic.count == 20);
    player->view.zoom_factor = 1.5f;
    player->car_damage.zones[0] = 0.25f;
    put_player(1700.0f, 100.0f);
    CHECK(is_under(&player->car, PC_TERRAIN_SEA));
    twin = world;
    CHECK(sink(&world, 400) == PC_SINK_STEPS);
    check_back();
    CLOSE(player->view.zoom_factor, 1.5, 1e-6);
    CLOSE(player->car_damage.zones[0], 0.25, 1e-6); /* it is no repair */
    CHECK(player->car.collider.center[0] > 700.0f); /* near where it was */
    first[0] = player->car.collider.center[0];
    first[1] = player->car.collider.center[1];

    CHECK(sink(&twin, 400) == PC_SINK_STEPS); /* the same again */
    CHECK(twin.players[0].car.collider.center[0] == first[0] &&
          twin.players[0].car.collider.center[1] == first[1]);

    pc_step_world(&world, &(PC_INPUT){.controls = none});
    CHECK(!player->sunk);

    /* Never onto a vehicle: one stands where it would come back. */
    load(ISLAND "traffic 1");
    put(&world.traffic.cars[0].vehicle, first[0], first[1]);
    world.traffic.cars[0].state = PC_TRAFFIC_STUCK;
    put_player(1700.0f, 100.0f);
    CHECK(sink(&world, 400) == PC_SINK_STEPS);
    check_back();

    /* Nor into one parked along the lane, a little ahead of that place. */
    {
        float x, y, way_x, way_y;
        PC_VEC2 at, push;

        load(ISLAND "traffic 1\nparked ambulance 400 -400 0");
        put_player(1700.0f, 100.0f);
        CHECK(sink(&world, 400) == PC_SINK_STEPS);
        x = player->car.collider.center[0];
        y = player->car.collider.center[1];
        way_x = cosf(player->car.collider.angle / 57.29578f);
        way_y = sinf(player->car.collider.angle / 57.29578f);
        at[0] = x + 32.0f * way_x;
        at[1] = y + 32.0f * way_y;
        pc_set_polygon_position(&world.parked[0].shape, at);
        pc_set_polygon_angle(&world.parked[0].shape,
                             player->car.collider.angle);
        put_player(1700.0f, 100.0f);
        CHECK(sink(&world, 400) == PC_SINK_STEPS);
        CHECK(!pc_collide_polygons(&player->car.collider,
                                   &world.parked[0].shape, push));
    }

    /* Out of it in time, the count starts again. */
    put_player(1700.0f, 100.0f);
    CHECK(sink(&world, PC_SINK_STEPS - 1) == -1);
    put_player(1290.0f, 100.0f);
    for (i = 0; i < 3; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = none});
    }
    CHECK(player->sea_steps == 0);
    put_player(1700.0f, 100.0f);
    CHECK(sink(&world, 400) == PC_SINK_STEPS);

    /* Past the map is sea too; and with no lanes there is the start. */
    load(ISLAND);
    put_player(6000.0f, 100.0f);
    CHECK(sink(&world, 400) == PC_SINK_STEPS);
    CLOSE(
        hypotf(player->car.collider.center[0], player->car.collider.center[1]),
        0.0, 1e-3);
}

/* Shallow water, by the shore or in a pond, sinks nothing. */
static void test_shallow(void)
{
    load(ISLAND "traffic 20");
    put_player(0.0f, -300.0f);
    CHECK(is_under(&player->car, PC_TERRAIN_WATER));
    CHECK(sink(&world, 1000) == -1);
    CHECK(is_under(&player->car, PC_TERRAIN_WATER));

    load("zone water -100 -100 600 600"); /* and with no sea at all */
    put_player(200.0f, 200.0f);
    CHECK(is_under(&player->car, PC_TERRAIN_WATER));
    CHECK(sink(&world, 1000) == -1);
    put_player(9000.0f, 0.0f);
    CHECK(sink(&world, 1000) == -1);
}

/* One in the sea is stuck, then taken away though the player looks. */
static void test_traffic(void)
{
    static const PC_CONTROLS none = {0};
    PC_TRAFFIC_CAR *car = &world.traffic.cars[3];
    int i;

    load(ISLAND "traffic 20");
    put(&car->vehicle, -1700.0f, 60.0f);
    for (i = 0; i < 4000 && car->vehicle.collider.center[0] < -1500.0f; i++) {
        put_player(-1300.0f, 100.0f); /* watches it from the shallows */
        player->view.position[0] = -1300.0f;
        player->view.position[1] = 100.0f;
        pc_step_world(&world, &(PC_INPUT){.controls = none});
        if (i == 10) {
            CHECK(car->state == PC_TRAFFIC_STUCK && car->held_count == 0);
        }
    }
    CHECK(i >= PC_SINK_STEPS && i < 2000);
    CHECK(car->state == PC_TRAFFIC_DRIVING && car->sea_steps == 0);
    CHECK(hypotf(car->vehicle.collider.center[0] + 1300.0f,
                 car->vehicle.collider.center[1] - 100.0f) > 890.0f);
}

/* A loose thing stops there and stays. */
static void test_loose(void)
{
    static const PC_CONTROLS none = {0};
    PC_BODY *crate = &world.bodies[PC_WORLD_CRATE];
    PC_VEC2 at = {1700.0f, 300.0f};
    float x = 0.0f;
    int i;

    load(ISLAND);
    pc_set_polygon_position(&crate->shape, at);
    crate->velocity[0] = 200.0f;
    for (i = 0; i < 600; i++) {
        x = crate->shape.center[0];
        pc_step_world(&world, &(PC_INPUT){.controls = none});
    }
    CHECK(x > 1701.0f && x < 1900.0f);
    CLOSE(crate->shape.center[0], x, 0.01);
}

int main(void)
{
    test_player();
    test_shallow();
    test_traffic();
    test_loose();

    return report();
}
