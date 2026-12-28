/* Vehicles that follow lanes and each other, on the shipped level. */
#include <string.h>

#include "check.h"
#include "pc/timestep.h"
#include "pc/world.h"
#include "read_level.h"

#define SECOND 120 /* steps */

static const PC_CONTROLS idle;
static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world, other;
static PC_PLAYER *const player = &world.players[0];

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
    pc_step_world(&world, &(PC_INPUT){.controls = idle});
}

static void read_file(void)
{
    CHECK(parse(read_level_text(PC_LEVEL_FILE)));
    CHECK(pc_build_road_network(&network, &level));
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

        pc_step_world(&world, &(PC_INPUT){.controls = idle});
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
    PC_VEHICLE *blocker = &player->car;
    PC_VEC2 at, way;

    pc_get_track_point(&world.traffic.map, car->route[0],
                       car->along + distance, at, way);
    blocker->chassis.position[0] = at[0] / blocker->ppu;
    blocker->chassis.position[1] = at[1] / blocker->ppu;
    blocker->chassis.angle = 90.0 - atan2f(way[1], way[0]) * 57.29578f;
    pc_set_polygon_position(&blocker->collider, at);
    pc_set_polygon_angle(&blocker->collider, (float)-blocker->chassis.angle);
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
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
    }
    CHECK(i < 60 * SECOND);
    block_way(330.0f);
    for (i = 0; i < 12 * SECOND; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        hits += count_hits(&world);
    }
    CHECK(hits == 0);
    CHECK(get_speed(car) < 0.5f);
    stood[0] = car->vehicle.collider.center[0];
    stood[1] = car->vehicle.collider.center[1];
    CHECK(hypotf(player->car.collider.center[0] - stood[0],
                 player->car.collider.center[1] - stood[1]) < 60.0f);
    for (i = 0; i < 10 * SECOND; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
    }
    CHECK(hypotf(car->vehicle.collider.center[0] - stood[0],
                 car->vehicle.collider.center[1] - stood[1]) < 0.5f);
    player->car.chassis.position[0] += aside[0];
    pc_translate_polygon(&player->car.collider, aside);
    for (i = 0; i < 3 * SECOND; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
    }
    CHECK(get_speed(car) > 30.0f);
}

/* The world is its state and nothing else: two runs, and a copy, agree. */
static void test_repeating(void)
{
    const PC_CONTROLS drive = {.throttle = 0.6f, .steering = 0.1f};
    static PC_WORLD copy;
    int i;

    start(&world, 40);
    start(&other, 40);
    for (i = 0; i < 20 * SECOND; i++) {
        if (i == 10 * SECOND) {
            copy = world;
        }
        pc_step_world(&world, &(PC_INPUT){.controls = drive});
        pc_step_world(&other, &(PC_INPUT){.controls = drive});
    }
    for (i = 0; i < 10 * SECOND; i++) {
        pc_step_world(&copy, &(PC_INPUT){.controls = drive});
    }
    for (i = 0; i < world.traffic.count; i++) {
        const PC_POLYGON *a = &world.traffic.cars[i].vehicle.collider;
        const PC_POLYGON *b = &other.traffic.cars[i].vehicle.collider;
        const PC_POLYGON *c = &copy.traffic.cars[i].vehicle.collider;

        CHECK(memcmp(a, b, sizeof(*a)) == 0);
        CHECK(memcmp(a, c, sizeof(*a)) == 0);
    }
}

/* Streets each way, 600 px apart, all over the map. */
static void read_grid(void)
{
    static char text[8192] = "traffic 48\n";
    size_t used = strlen(text);
    int i;

    for (i = -6; i <= 6; i++) {
        used += (size_t)snprintf(
            text + used, sizeof(text) - used,
            "road 100\n%d -3900\n%d 3900\nend\n"
            "road 100\n-3900 %d\n3900 %d\nend\n",
            i * 600, i * 600, i * 600, i * 600);
    }
    CHECK(parse(text));
    CHECK(pc_build_road_network(&network, &level));
}

static void put_player(PC_WORLD *w, float x, float y)
{
    PC_VEC2 at = {x, y};

    w->players[0].car.chassis.position[0] = x / w->players[0].car.ppu;
    w->players[0].car.chassis.position[1] = y / w->players[0].car.ppu;
    pc_set_polygon_position(&w->players[0].car.collider, at);
    pc_init_camera(&w->players[0].view, &w->players[0].car);
}

static int count_near(const PC_WORLD *w, float ahead, float reach)
{
    int i, count = 0;

    for (i = 0; i < w->traffic.count; i++) {
        const float *at = w->traffic.cars[i].vehicle.collider.center;
        const float x = at[0] - w->players[0].view.position[0];

        count += x > ahead &&
                 hypotf(x, at[1] - w->players[0].view.position[1]) < reach;
    }
    return count;
}

/*
 * The player crosses the map at full speed between two streets, again and
 * again: the traffic goes with him, and he sees none come or go.
 */
static void test_moving_camera(void)
{
    const PC_CONTROLS drive = {.throttle = 1.0f};
    int i, k, moved = 0, ahead = 0, hits = 0;

    read_grid();
    start(&world, PC_MAX_TRAFFIC);
    start(&other, PC_MAX_TRAFFIC);
    CHECK(world.traffic.count == PC_MAX_TRAFFIC);
    CHECK(count_near(&world, -1e6f, 1610.0f) == PC_MAX_TRAFFIC);
    for (i = 0; i < 56 * SECOND; i++) {
        PC_VEC2 before[PC_MAX_TRAFFIC], view;

        if (i % (14 * SECOND) == 0) {
            put_player(&world, -2900.0f, 300.0f);
            put_player(&other, -2900.0f, 300.0f);
        }
        memcpy(view, player->view.position, sizeof(view));
        for (k = 0; k < PC_MAX_TRAFFIC; k++) {
            memcpy(before[k], world.traffic.cars[k].vehicle.collider.center,
                   sizeof(before[k]));
        }
        /* With his health gone he would be towed onto a lane, among them. */
        memset(player->car_damage.zones, 0, sizeof(player->car_damage.zones));
        memset(other.players[0].car_damage.zones, 0,
               sizeof(other.players[0].car_damage.zones));
        pc_step_world(&world, &(PC_INPUT){.controls = drive});
        pc_step_world(&other, &(PC_INPUT){.controls = drive});
        hits += count_hits(&world);
        for (k = 0; k < PC_MAX_TRAFFIC; k++) {
            const float *at = world.traffic.cars[k].vehicle.collider.center;

            if (hypotf(at[0] - before[k][0], at[1] - before[k][1]) > 20.0f) {
                const float away = hypotf(at[0] - view[0], at[1] - view[1]);

                moved++;
                CHECK(hypotf(before[k][0] - view[0], before[k][1] - view[1]) >
                      2200.0f);
                CHECK(away > 995.0f && away < 1605.0f);
            }
        }
        if (i % (14 * SECOND) == 13 * SECOND) {
            ahead += count_near(&world, 0.0f, 1700.0f);
        }
    }
    printf("crossing: %d moved, %d ahead, %d hits\n", moved, ahead / 4, hits);
    CHECK(moved > 40);
    CHECK(ahead / 4 >= 10);
    CHECK(hits == 0);
    for (k = 0; k < PC_MAX_TRAFFIC; k++) {
        CHECK(memcmp(&world.traffic.cars[k].vehicle.collider,
                     &other.traffic.cars[k].vehicle.collider,
                     sizeof(PC_POLYGON)) == 0);
    }

    /* Where the ring holds no lane, nothing moves. */
    memcpy(&other, &world, sizeof(other));
    for (k = 0; k < PC_MAX_TRAFFIC; k++) {
        other.traffic.cars[k].state = PC_TRAFFIC_STUCK;
    }
    put_player(&other, 9000.0f, 9000.0f);
    for (i = 0; i < SECOND; i++) {
        pc_step_world(&other, &(PC_INPUT){.controls = idle});
    }
    CHECK(count_near(&other, -1e6f, 3000.0f) == 0);
}

/* A level whose roads are all far from the start gets its traffic. */
static void test_far_roads(void)
{
    static PC_LEVEL far_level;
    static PC_ROAD_NETWORK far_network;
    static PC_WORLD far_world;
    char error[128];

    CHECK(pc_parse_level(&far_level,
                         "traffic 4\n"
                         "road 80\n2200 -900\n2200 900\nend\n"
                         "road 80\n3000 -900\n3000 900\nend\n"
                         "road 80\n1900 -600\n3300 -600\nend\n"
                         "road 80\n1900 600\n3300 600\nend\n",
                         error, sizeof(error)));
    CHECK(pc_build_road_network(&far_network, &far_level));
    pc_init_world(&far_world);
    CHECK(pc_apply_level(&far_world, &far_level, &far_network) == NULL);
    CHECK(far_world.traffic.count == 4);
}

int main(void)
{
    test_statement();
    read_file();
    test_placing();
    test_following();
    test_stopping();
    test_repeating();
    test_moving_camera();

    test_far_roads();

    return report();
}
