/* How a vehicle goes down: the rules of the sea and their picture. */
#include <string.h>

#include "check.h"
#include "pc/tracks.h"

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world;
static PC_PLAYER *const player = &world.players[0];
static PC_TRACKS tracks;

#define ISLAND                                                                \
    "sea\nisland grass\n-1200 -1200 60\n1200 -1200 60\n1200 1200 60\n"        \
    "-1200 1200 60\nclose\n"

static void put(float x, float y)
{
    PC_VEHICLE *v = &player->car;
    PC_VEC2 at = {x, y};

    v->chassis.position[0] = x / v->ppu;
    v->chassis.position[1] = y / v->ppu;
    v->velocity[0] = v->velocity[1] = v->angular_velocity = 0.0f;
    pc_set_polygon_position(&v->collider, at);
    player->car_z = pc_get_height(&world.heights, x, y);
}

static void load(const char *text)
{
    char error[128] = "";

    CHECK(pc_parse_level(&level, text, error, sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
    pc_init_world(&world);
    CHECK(pc_apply_level(&world, &level, &network) == NULL);
    pc_init_tracks(&tracks);
}

static void step(const PC_CONTROLS *controls, int steps)
{
    int i;

    for (i = 0; i < steps; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = *controls});
        pc_step_tracks(&tracks, &world, &level, &network, controls);
    }
}

static int count_rows(PC_SPRAY_ROW row)
{
    int i, n = 0;

    for (i = 0; i < PC_MAX_SPRAY; i++) {
        n += tracks.puffs[i].life > 0.0f && tracks.puffs[i].row == row;
    }
    return n;
}

static void test_cuts(void)
{
    PC_SINK_CUT tail, nose;
    int i;

    pc_get_sink_cut(0.0f, 0, &tail);
    CLOSE(tail.alpha, 1.0, 0.0);
    CLOSE(tail.x, -0.5, 1e-6);
    pc_get_sink_cut(0.4f, 0, &tail);
    pc_get_sink_cut(0.4f, PC_SINK_CUTS - 1, &nose);
    CHECK(nose.alpha < tail.alpha && nose.red < tail.red);
    for (i = 0; i < PC_SINK_CUTS; i++) {
        pc_get_sink_cut(PC_SINK_GONE, i, &nose);
        CLOSE(nose.alpha, 0.0, 1e-6);
    }
}

/* Half sunk it cannot drive out, and out in time it comes back whole. */
static void test_controls(void)
{
    static const PC_CONTROLS none = {0}, go = {.throttle = 1.0f, .steering = 1.0f};

    load(ISLAND);
    put(1700.0f, 0.0f);
    step(&go, 30);
    CHECK(player->throttle == 1.0f && player->car.velocity[0] > 0.0);
    step(&go, PC_SEA_CONTROL_STEPS);
    CHECK(player->sea_steps > PC_SEA_CONTROL_STEPS && player->throttle == 0.0f);
    CHECK(tracks.sinking[0].count == player->sea_steps);
    put(0.0f, 0.0f);
    step(&go, 1);
    step(&go, 1);
    CHECK(player->throttle == 1.0f);
    step(&none, 60);
    CHECK(tracks.sinking[0].count == 0);
}

static void test_box(void)
{
    static const PC_CONTROLS none = {0};

    load(ISLAND);
    put(1700.0f, 0.0f);
    step(&none, 1);
    CHECK(count_rows(PC_SPRAY_SPLASH) > 0 && count_rows(PC_SPRAY_RING) == 1);
    step(&none, PC_SINK_STEPS - 2);
    CHECK(count_rows(PC_SPRAY_BOX) == 1);
    CHECK(pc_get_sink_progress(&tracks.sinking[0]) > PC_SINK_GONE);
    step(&none, 2);
    CHECK(player->car.collider.center[0] < 1300.0f);
    step(&none, 1);
    CHECK(tracks.sinking[0].count == 0);
}

int main(void)
{
    test_cuts();
    test_controls();
    test_box();
    return report();
}
