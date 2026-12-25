/* Vehicles that follow lanes and each other, on the shipped level. */
#include <string.h>

#include "check.h"
#include "pc/timestep.h"
#include "pc/world.h"

#define SECOND 120 /* steps */

static const PC_CONTROLS idle;
static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world, other;

static bool parse(const char *text)
{
    char error[128];

    return pc_parse_level(&level, text, error, sizeof(error));
}

static void start(PC_WORLD *w, int count)
{
    level.traffic_count = count;
    pc_init_world(w);
    pc_apply_level(w, &level, &network);
}

static void test_statement(void)
{
    CHECK(parse("traffic 48") && level.traffic_count == 48);
    CHECK(parse("traffic 0") && level.traffic_count == 0);
    CHECK(parse("") && level.traffic_count == 0);
    CHECK(!parse("traffic"));
    CHECK(!parse("traffic 49"));
    CHECK(!parse("traffic -1"));
    CHECK(!parse("traffic 1.5"));
    CHECK(!parse("traffic 1 2"));
    CHECK(!parse("road 80\n0 0\ntraffic 1"));

    /* Without tracks there is no traffic, and all goes on. */
    CHECK(parse("traffic 5\nroad 80\n-500 300\n500 300\nend"));
    pc_build_road_network(&network, &level);
    start(&world, 5);
    CHECK(world.traffic.count == 0);
    pc_step_world(&world, &idle);
}

static void read_file(void)
{
    static char text[16384];
    FILE *file = fopen(PC_LEVEL_FILE, "rb");

    CHECK(file != NULL);
    if (file != NULL) {
        text[fread(text, 1, sizeof(text) - 1, file)] = '\0';
        fclose(file);
        CHECK(parse(text));
        pc_build_road_network(&network, &level);
    }
}

static float get_speed(const PC_TRAFFIC_CAR *car)
{
    return hypotf(car->vehicle.velocity[0], car->vehicle.velocity[1]) *
           car->vehicle.ppu;
}

/* Pixels between the vehicle's middle and its track. */
static float get_offset(const PC_WORLD *w, const PC_TRAFFIC_CAR *car)
{
    const float *center = car->vehicle.collider.center;
    PC_VEC2 point, way;

    pc_get_track_point(&w->traffic.map, car->route[0], car->along, point, way);
    return hypotf(center[0] - point[0], center[1] - point[1]);
}

/* Hits that a vehicle of the traffic took part in, in the last step. */
static int count_hits(const PC_WORLD *w)
{
    int i, count = 0;

    for (i = 0; i < w->hit_count; i++) {
        count += w->hits[i].a.type == PC_HIT_TRAFFIC ||
                 w->hits[i].b.type == PC_HIT_TRAFFIC;
    }
    return count;
}

static void test_placing(void)
{
    int i, k;

    start(&world, PC_MAX_TRAFFIC);
    CHECK(world.traffic.count == PC_MAX_TRAFFIC);
    for (i = 0; i < world.traffic.count; i++) {
        const PC_TRAFFIC_CAR *car = &world.traffic.cars[i];
        const float *at = car->vehicle.collider.center;

        CHECK(car->route[0] < world.traffic.map.lane_count);
        CHECK(get_offset(&world, car) < 0.1f);
        CHECK(world.traffic_damage[i].kind == car->kind);
        CHECK(car->paint >= 0 && car->paint < PC_PAINTS);
        CHECK(car->paint == 0 || pc_fleet[car->kind].paints[car->paint - 1]);
        for (k = 0; k < i; k++) {
            const float *near = world.traffic.cars[k].vehicle.collider.center;

            CHECK(hypotf(at[0] - near[0], at[1] - near[1]) > 60.0f);
        }
    }
}

/* One alone, everywhere it goes: on its lane, and standing only at a line. */
static void test_following(void)
{
    float worst = 0.0f, fastest = 0.0f;
    int i;

    start(&world, 1);
    for (i = 0; i < 180 * SECOND; i++) {
        const PC_TRAFFIC_CAR *car = &world.traffic.cars[0];

        pc_step_world(&world, &idle);
        worst = fmaxf(worst, get_offset(&world, car));
        fastest = fmaxf(fastest, get_speed(car));
        CHECK(count_hits(&world) == 0);
        CHECK(get_speed(car) > 20.0f ||
              (car->route[0] < world.traffic.map.lane_count &&
               world.traffic.map.tracks[car->route[0]].length - car->along <
                   60.0f) ||
              car->route[0] >= world.traffic.map.lane_count);
    }
    CHECK(worst < 3.0f);
    CHECK(fastest > 100.0f && fastest < 140.0f);
}

/* The player's car across the lane, distance ahead of the first vehicle. */
static void block_way(float distance)
{
    const PC_TRAFFIC_CAR *car = &world.traffic.cars[0];
    PC_VEHICLE *player = &world.car;
    PC_VEC2 at, way;

    pc_get_track_point(&world.traffic.map, car->route[0],
                       car->along + distance, at, way);
    player->chassis.position[0] = at[0] / player->ppu;
    player->chassis.position[1] = at[1] / player->ppu;
    player->chassis.angle = 90.0 - atan2f(way[1], way[0]) * 57.29578f;
    pc_set_polygon_position(&player->collider, at);
    pc_set_polygon_angle(&player->collider, (float)-player->chassis.angle);
}

/* It stops short of what is in its way, stays there, and goes on after. */
static void test_stopping(void)
{
    const PC_TRAFFIC_CAR *car = &world.traffic.cars[0];
    PC_VEC2 stood, aside = {5000.0f, 0.0f};
    int i, hits = 0;

    start(&world, 1);
    for (i = 0; i < 60 * SECOND; i++) { /* at speed on a long lane */
        if (car->route[0] < world.traffic.map.lane_count &&
            world.traffic.map.tracks[car->route[0]].length - car->along >
                400.0f &&
            get_speed(car) > 85.0f) {
            break;
        }
        pc_step_world(&world, &idle);
    }
    CHECK(i < 60 * SECOND);
    block_way(330.0f);
    for (i = 0; i < 12 * SECOND; i++) {
        pc_step_world(&world, &idle);
        hits += count_hits(&world);
    }
    CHECK(hits == 0);
    CHECK(get_speed(car) < 0.5f);
    stood[0] = car->vehicle.collider.center[0];
    stood[1] = car->vehicle.collider.center[1];
    CHECK(hypotf(world.car.collider.center[0] - stood[0],
                 world.car.collider.center[1] - stood[1]) < 60.0f);
    for (i = 0; i < 10 * SECOND; i++) {
        pc_step_world(&world, &idle);
    }
    CHECK(hypotf(car->vehicle.collider.center[0] - stood[0],
                 car->vehicle.collider.center[1] - stood[1]) < 0.5f);
    world.car.chassis.position[0] += aside[0];
    pc_translate_polygon(&world.car.collider, aside);
    for (i = 0; i < 3 * SECOND; i++) {
        pc_step_world(&world, &idle);
    }
    CHECK(get_speed(car) > 30.0f);
}

/* The world is its state and nothing else: two runs, and a copy, agree. */
static void test_repeating(void)
{
    const PC_CONTROLS drive = {0.6f, 0.1f, false, 0.0f};
    static PC_WORLD copy;
    int i;

    start(&world, 40);
    start(&other, 40);
    for (i = 0; i < 20 * SECOND; i++) {
        if (i == 10 * SECOND) {
            copy = world;
        }
        pc_step_world(&world, &drive);
        pc_step_world(&other, &drive);
    }
    for (i = 0; i < 10 * SECOND; i++) {
        pc_step_world(&copy, &drive);
    }
    for (i = 0; i < world.traffic.count; i++) {
        const PC_POLYGON *a = &world.traffic.cars[i].vehicle.collider;
        const PC_POLYGON *b = &other.traffic.cars[i].vehicle.collider;
        const PC_POLYGON *c = &copy.traffic.cars[i].vehicle.collider;

        CHECK(memcmp(a, b, sizeof(*a)) == 0);
        CHECK(memcmp(a, c, sizeof(*a)) == 0);
    }
}

int main(void)
{
    test_statement();
    read_file();
    test_placing();
    test_following();
    test_stopping();
    test_repeating();

    return report();
}
