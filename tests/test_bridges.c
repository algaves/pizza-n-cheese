/* Roads over the sea: where the bridges are, and that nobody leaves them. */
#include <string.h>

#include "check.h"
#include "pc/world.h"

#include "level_internal.h"
#include "world_internal.h"

#define SECOND 120 /* steps */

static const PC_CONTROLS idle;
static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD fresh, world;
static PC_PLAYER *const player = &world.players[0];

/*
 * Two islands with a street on each, a curved bridge and a straight one from
 * one to the other, and a street between the two that never touches land. All
 * of it clear of the boulder's way.
 */
static const char text[] =
    "sea\nisland paving\n-1500 -1300\n-200 -1300\n0 1300\n-1500 1300\nclose\n"
    "island grass\n2900 -1300\n1400 -1300\n1500 0 80\n1600 1300\n2900 1300\n"
    "close\n"
    "road 104\n-700 -900\n-700 900\nend\nroad 104\n2100 -900\n2100 900\nend\n"
    "road 104\n-850 -600\n-300 -600\n200 -630\n700 -700\n1200 -630\n"
    "1700 -600\n2250 -600\nend\n"
    "road 104\n-850 600\n2250 600\nend\nroad 80\n700 -690\n700 590\nend\n";

static void read(const char *source)
{
    char error[128] = "";

    if (!pc_parse_level(&level, source, error, sizeof(error))) {
        printf("%s\n", error);
        failures++;
    }
    CHECK(pc_build_road_network(&network, &level));
}

static bool is_water(float x, float y)
{
    return _pc_is_water(&level, &network, x, y);
}

/* The rails' pieces within reach of the point. */
static int count_rails(float x, float y, float reach)
{
    const PC_VEC2 point = {x, y};
    PC_HIT_REF found[_PC_MAX_OBSTACLES];
    int i, count = 0;
    const int all = _pc_find_obstacles(&fresh, point, reach, found,
                                       _PC_MAX_OBSTACLES);

    for (i = 0; i < all; i++) {
        count += found[i].type == PC_HIT_RAIL;
    }
    return count;
}

static void test_places(void)
{
    static const int expected[] = {0, 0, 1, 1, 1};
    int i, k, side, open = 0, dry = 0;
    PC_SPOT spot;

    CHECK(network.count == 5);
    for (i = 0; i < network.count; i++) {
        const PC_ROAD_PATH *path = &network.paths[i];
        const float length = path->samples[path->count - 1].distance;

        CHECK(path->bridge_count == expected[i]);
        /* Along each side: a rail where there is water, and only there. */
        for (side = -1; side <= 1; side += 2) {
            for (k = 0; k < (int)length; k += 3) {
                const float half = path->width / 2.0f;
                PC_ROAD_HIT road;
                PC_VEC2 at, before, after;

                _pc_get_road_place(path, (float)k, side * (half + 2.0f), at);
                pc_find_road(&road, &network, at[0], at[1]);
                if (road.roads > 0 || road.other < 14.0f) { /* a corner */
                    continue;
                }
                _pc_get_road_place(path, k - 40.0f, side * (half + 2.0f),
                                   before);
                _pc_get_road_place(path, k + 40.0f, side * (half + 2.0f),
                                   after);
                pc_get_level_spot(&spot, &level, &network, at[0], at[1]);
                if (is_water(at[0], at[1])) {
                    open += count_rails(at[0], at[1], 0.5f) == 0 ||
                            !spot.bridge;
                } else if (!is_water(before[0], before[1]) &&
                           !is_water(after[0], after[1])) {
                    dry += count_rails(at[0], at[1], 0.0f) + spot.bridge;
                }
            }
        }
    }
    CHECK(open == 0);
    CHECK(dry == 0);

    /* The rail of the curved bridge opens for the street, not across it. */
    CHECK(count_rails(700.0f, -700.0f + 55.0f, 2.0f) == 0);
    CHECK(count_rails(700.0f, -700.0f - 55.0f, 2.0f) > 0);
    CHECK(count_rails(820.0f, -690.0f + 55.0f, 2.0f) > 0);

    pc_get_level_spot(&spot, &level, &network, 1000.0f, 610.0f);
    CHECK(spot.bridge && spot.surface == PC_SURFACE_CONCRETE && !spot.shadow);
    CHECK(spot.terrain == PC_TERRAIN_ASPHALT);
    pc_get_level_spot(&spot, &level, &network, 1000.0f, 600.0f + 64.0f);
    CHECK(!spot.bridge && spot.shadow && spot.terrain == PC_TERRAIN_SEA);
    pc_get_level_spot(&spot, &level, &network, 1000.0f, 600.0f - 64.0f);
    CHECK(!spot.bridge && !spot.shadow && spot.terrain == PC_TERRAIN_SEA);
    pc_get_level_spot(&spot, &level, &network, 1900.0f, 600.0f);
    CHECK(!spot.bridge && spot.surface == PC_SURFACE_ASPHALT);
}

/* The tiles too: a wheel at the rail does not feel the sea. */
static void test_grip(void)
{
    const PC_TERRAIN_MAP map = pc_get_world_map(&fresh);
    int x, y, wet = 0;

    for (x = -600; x < 2000; x += 3) {
        for (y = -780; y < 700; y += 3) {
            PC_TERRAIN_TYPE terrain;
            PC_ROAD_HIT road;

            pc_find_road(&road, &network, (float)x, (float)y);
            terrain = pc_get_terrain_at(&map, (float)x, (float)y);
            wet += road.edge < -1.5f && (terrain == PC_TERRAIN_WATER ||
                                         terrain == PC_TERRAIN_SEA);
        }
    }
    CHECK(wet == 0);
}

/* Vehicles pass clear of the rails. */
static void test_lanes(void)
{
    const PC_TRAFFIC_MAP *map = &fresh.traffic.map;
    int i;

    CHECK(map->junction_count == 6);
    for (i = 0; i < map->point_count; i++) {
        CHECK(!count_rails(map->points[i].x, map->points[i].y, 12.0f));
    }
}

static void put_player(float x, float y, float angle, float speed)
{
    PC_VEHICLE *v = &player->car;
    PC_VEC2 at = {x, y};

    memcpy(&world, &fresh, sizeof(world));
    world.traffic.count = 0;
    v->chassis.position[0] = x / v->ppu;
    v->chassis.position[1] = y / v->ppu;
    v->chassis.angle = -angle;
    v->velocity[0] = speed / v->ppu;
    pc_set_polygon_position(&v->collider, at);
    pc_set_polygon_angle(&v->collider, angle);
    pc_init_camera(&player->view, v);
}

/*
 * Full throttle from there for some seconds: true if it never is off the
 * bridge over the water. rails counts the hits on them.
 */
static bool stays_on(float x, float y, float angle, float steering, int steps,
                     int *rails)
{
    const PC_CONTROLS drive = {.throttle = 1.0f, .steering = steering};
    int i, k;

    put_player(x, y, angle, 430.0f);
    for (i = 0; i < steps; i++) {
        const float *car = player->car.collider.center;
        PC_ROAD_HIT road;

        pc_step_world(&world, &(PC_INPUT){.controls = drive});
        pc_find_road(&road, &network, car[0], car[1]);
        if (road.roads == 0 && is_water(car[0], car[1])) {
            printf("left at %.0f %.0f from %.0f %.0f, %.0f degrees\n", car[0],
                   car[1], x, y, angle);
            return false;
        }
        for (k = 0; k < world.hit_count; k++) {
            *rails += world.hits[k].a.type == PC_HIT_RAIL;
        }
    }
    return true;
}

/* At any angle, on the curve, the straight, the junctions and near the ends. */
static void test_leaving(void)
{
    const PC_ROAD_PATH *path;
    int i, k, turn, rails = 0;

    for (i = 2; i < 5; i++) {
        path = &network.paths[i];
        for (k = 0; k < 14; k++) {
            const PC_BRIDGE *bridge = &path->bridges[0];
            const float along = bridge->from + 60.0f +
                                (bridge->to - bridge->from - 120.0f) *
                                    (float)k / 13.0f;
            PC_VEC2 at;

            _pc_get_road_place(path, along, 0.0f, at);
            for (turn = 0; turn < 360; turn += 24) {
                CHECK(stays_on(at[0], at[1], (float)(turn + k), 0.0f,
                               SECOND / 2, &rails));
            }
        }
    }
    CHECK(rails > 100);
}

/* It slides along the pieces without stopping at where they meet. */
static void test_scraping(void)
{
    int rails = 0;

    CHECK(stays_on(100.0f, 625.0f, 6.0f, 0.1f, 5 * SECOND / 2, &rails));
    CHECK(rails > 0 && player->car.collider.center[0] > 800.0f);
    CHECK(player->car.velocity[0] * player->car.ppu > 150.0f);

    /* The outer side of the curve, which turns it on */
    CHECK(stays_on(140.0f, -650.0f, -8.0f, -0.1f, 5 * SECOND / 2, &rails));
    CHECK(player->car.collider.center[0] > 800.0f);
    CHECK(player->car.velocity[0] * player->car.ppu > 150.0f);
}

/* Standing on it for long, nothing sinks. */
static void test_standing(void)
{
    int i;

    put_player(1000.0f, 640.0f, 0.0f, 0.0f);
    for (i = 0; i < 2 * PC_SINK_STEPS; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        CHECK(player->sea_steps == 0);
    }
    CLOSE(player->car.collider.center[0], 1000.0, 1.0);
}

/* The traffic crosses, without touching anything. */
static void test_traffic(void)
{
    bool on[PC_MAX_TRAFFIC] = {false};
    int i, k, crossed = 0, hits = 0;

    memcpy(&world, &fresh, sizeof(world));
    CHECK(world.traffic.count == 30);
    for (i = 0; i < 90 * SECOND; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        for (k = 0; k < world.hit_count; k++) {
            hits += world.hits[k].a.type == PC_HIT_TRAFFIC ||
                    world.hits[k].b.type == PC_HIT_TRAFFIC;
        }
        for (k = 0; k < world.traffic.count; k++) {
            const float x =
                world.traffic.cars[k].vehicle.collider.center[0] - 700.0f;

            if (fabsf(x) > 1300.0f) {
                on[k] = false;
            } else if (fabsf(x) < 700.0f && !on[k]) {
                on[k] = true;
                crossed++;
            }
        }
    }
    printf("%d on the bridges, %d hits\n", crossed, hits);
    CHECK(crossed > 40 && hits == 0);
}

/* How far north the sailing van gets from south of the straight bridge. */
static float sail_north(int *hits)
{
    const PC_CONTROLS drive = {.throttle = 1.0f};
    int i;

    put_player(1000.0f, 800.0f, -90.0f, 0.0f);
    player->sails = true;
    player->car_z = -world.heights.drop;
    for (i = 0; i < 12 * SECOND && player->car.collider.center[1] > 400.0f;
         i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = drive});
        CHECK(player->car_z < -world.heights.drop / 2.0f);
        *hits += world.hit_count;
    }
    return player->car.collider.center[1];
}

/*
 * Under a clear span one passes, touching nothing of what is up on it, where
 * one still stands and drives; a bridge on supports stops him.
 */
static void test_spans(void)
{
    static char source[2048];
    int hits = 0;

    CHECK(!network.paths[3].bridges[0].clear);
    CHECK(sail_north(&hits) > 600.0f);

    snprintf(source, sizeof(source), "%sspan 1000 600\n", text);
    read(source);
    pc_init_world(&fresh);
    CHECK(pc_apply_level(&fresh, &level, &network) == NULL);
    CHECK(network.paths[3].bridges[0].clear);
    CHECK(!network.paths[2].bridges[0].clear);
    CHECK(pc_has_span(&fresh.heights, 1000.0f, 600.0f));
    CHECK(pc_get_height(&fresh.heights, 1000.0f, 600.0f) == 0.0f);
    CHECK(pc_get_height_below(&fresh.heights, 1000.0f, 600.0f) ==
          -fresh.heights.drop);
    CHECK(pc_get_height_below(&fresh.heights, 200.0f, -630.0f) == 0.0f);
    hits = 0;
    CHECK(sail_north(&hits) <= 400.0f);
    CHECK(hits == 0);
    test_standing();

    /* On no bridge: on land, on a road there, and on the open sea */
    snprintf(source, sizeof(source), "%sspan -700 0\n", text);
    read(source);
    pc_init_world(&world);
    CHECK(network.span_lost);
    CHECK(pc_apply_level(&world, &level, &network) != NULL);
    snprintf(source, sizeof(source), "%sspan 1000 300\n", text);
    read(source);
    CHECK(network.span_lost);
}

/* What does not fit is told; without a sea nothing is a bridge. */
static void test_none(void)
{
    static char many[8192] = "sea\nroad 60\n-4000 0\n4000 0\nend\n";
    size_t used = strlen(many);
    int i;

    for (i = 0; i <= PC_MAX_BRIDGES + 1; i++) {
        const int x = -3900 + i * 400;

        used += (size_t)snprintf(
            many + used, sizeof(many) - used,
            "island grass\n%d -100\n%d -100\n%d 100\n%d 100\nclose\n", x,
            x + 200, x + 200, x);
    }
    read(many);
    pc_init_world(&world);
    CHECK(network.bridges_full);
    CHECK(pc_apply_level(&world, &level, &network) != NULL);

    read(strstr(text, "road"));
    pc_init_world(&world);
    CHECK(pc_apply_level(&world, &level, &network) == NULL);
    CHECK(world.rail_count == 0);
}

int main(void)
{
    static char source[2048];

    snprintf(source, sizeof(source), "%straffic 30\n", text);
    read(source);
    pc_init_world(&fresh);
    CHECK(pc_apply_level(&fresh, &level, &network) == NULL);
    printf("%d pieces of rail\n", fresh.rail_count);
    test_places();
    test_grip();
    test_lanes();
    test_leaving();
    test_scraping();
    test_standing();
    test_traffic();
    test_spans();
    test_none();

    return report();
}
