/* The boats: how a level gives them, how they sail, and what they run into. */
#include <math.h>
#include <string.h>

#include "boat_internal.h"
#include "check.h"
#include "pc/van.h"
#include "pc/tracks.h"
#include "read_level.h"

#define SECOND 120 /* steps */
#define DT (1.0f / 120.0f)

/* An island in the west, its coast straight at x -400 from y -300 to 300, and a ring of a route in the open sea. */
#define ISLAND                                                                \
    "sea\nisland grass\n-1200 -600 0\n-400 -600 0\n-400 -300 0\n"           \
    "-400 300 0\n-400 600 0\n-1200 600 0\nclose\n"
#define RING                                                                  \
    "300 0\n388 -212\n600 -300\n812 -212\n900 0\n812 212\n600 300\n388 212\n" \
    "close\n"

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world, twin;
static PC_PLAYER *const player = &world.players[0];
static PC_TRACKS tracks;

static const char *load(const char *from)
{
    char error[128] = "";

    CHECK(pc_parse_level(&level, from, error, sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
    pc_init_world(&world);
    return pc_apply_level(&world, &level, &network);
}

static bool is_refused(const char *from, const char *why)
{
    char error[128] = "";

    return !pc_parse_level(&level, from, error, sizeof(error)) &&
           strstr(error, why) != NULL;
}

static void test_level(void)
{
    CHECK(load(ISLAND "route boat_speed 3\n" RING
                      "prop boat -300 0 90\nprop ship -300 300 0\n"
                      "prop crane -420 0 0\nprop boat -800 0\n") == NULL);
    CHECK(level.route_count == 1 && level.routes[0].count == 8);
    CHECK(world.boats.route_count == 1 && world.boats.count == 5);
    CHECK(world.boats.crane_count == 1);
    CHECK(world.boats.ashore == 1); /* the last is on the island */
    CHECK(world.boats.items[2].state == PC_BOAT_SAILING);
    CHECK(world.boats.items[3].state == PC_BOAT_MOORED);
    CHECK(world.boats.items[3].kind < PC_BOAT_PATROL);
    CHECK(world.boats.items[4].kind >= PC_BOAT_CARGO);
    CHECK(world.props.count == 0);

    CHECK(is_refused("route\n", "expected: route"));
    CHECK(is_refused("route boat_speed 9\n", "expected: route"));
    CHECK(is_refused("route canoe 1\n", "unknown boat"));
    CHECK(is_refused("route ship_cargo 1\n", "unknown boat"));
    CHECK(is_refused("route boat_speed 1\n0 0\n", "unterminated"));
    CHECK(is_refused("route boat_speed 1\n0 0\nsea\n", "unterminated"));
    CHECK(is_refused("route boat_speed 1\n0 0\n9 9\nclose\n", "three"));
    CHECK(is_refused("route boat_speed 1\n0 zero\n", "expected: <x> <y>"));
    /* A ring too small for a way. */
    CHECK(load(ISLAND "route boat_speed 1\n0 0\n5 0\n0 5\nclose\n") != NULL);
    CHECK(pc_find_boat("boat_cutter") == PC_BOAT_CUTTER);
}

/* Down where the boats are: under a clear span, not on its deck. */
static bool is_wet(const PC_WORLD *w, float x, float y)
{
    const PC_TERRAIN_TYPE t = pc_get_world_terrain(w, x, y, true);

    return t == PC_TERRAIN_WATER || t == PC_TERRAIN_SEA;
}

/*
 * Each goes round its way for six minutes: every side of it over water, near
 * the way, never still for long, and touching nothing.
 */
static void test_shipped_level(void)
{
    static float done[PC_MAX_BOATS];
    int i, k, step, sailing = 0;

    CHECK(load(read_level_text(PC_MAP_FILE)) == NULL);
    CHECK(world.boats.ashore == 0);
    CHECK(world.boats.crane_count > 0);
    while (world.boats.items[sailing].state == PC_BOAT_SAILING) {
        sailing++;
    }
    CHECK(sailing >= 10 && world.boats.count > sailing + 80);
    for (step = 0; step < 360 * SECOND; step++) {
        world.hit_count = 0;
        _pc_step_boats(&world, &player->car, DT);
        CHECK(world.hit_count == 0);
        for (i = 0; i < sailing; i++) {
            const PC_BOAT *b = &world.boats.items[i];
            const PC_POLYGON *p = &b->vehicle.collider;
            const PC_SEA_PLACE *at =
                _pc_get_sea_place(&world.boats.routes[b->route],
                                  (int)(b->along / PC_SEA_STEP));

            done[i] += b->vehicle.velocity[0] * b->vehicle.ppu * DT;
            if (step % 30 != 0) {
                continue;
            }
            for (k = 0; k < p->count; k++) {
                CHECK(is_wet(&world, p->x[k], p->y[k]));
            }
            CHECK(hypotf(p->center[0] - at->x, p->center[1] - at->y) < 30.0f);
            CHECK(b->still < 2 * SECOND);
        }
    }
    for (i = 0; i < sailing; i++) {
        /* All go round at least once; the slowest at some 3 m/s. */
        CHECK(done[i] > 6000.0f);
    }
}

/* One lies across the way: the others pass it and do not touch it. */
static void test_obstacle(void)
{
    int step;
    float turned = 0.0f, before;
    PC_BOAT *b = &world.boats.items[0];
    PC_BOAT *lies = &world.boats.items[1];
    const PC_VEC2 at = {600.0f, 300.0f};

    CHECK(load(ISLAND "route boat_speed 1\n" RING "prop boat 100 0\n") ==
          NULL);
    _pc_place_boat(&lies->vehicle, (PC_BOAT_KIND)lies->kind, at, 0.0f);
    before = b->vehicle.collider.angle;
    for (step = 0; step < 120 * SECOND; step++) {
        world.hit_count = 0;
        _pc_step_boats(&world, &player->car, DT);
        CHECK(world.hit_count == 0);
        turned += fabsf(b->vehicle.collider.angle - before);
        before = b->vehicle.collider.angle;
    }
    CHECK(turned > 720.0f);
}

/* Two worlds do the same to the bit. */
static void test_twins(void)
{
    int step;

    CHECK(load(ISLAND "route boat_fishing 3\n" RING "prop boat 610 290 45\n") ==
          NULL);
    twin = world;
    for (step = 0; step < 60 * SECOND; step++) {
        _pc_step_boats(&world, &player->car, DT);
        _pc_step_boats(&twin, &twin.players[0].car, DT);
    }
    CHECK(memcmp(&world, &twin, sizeof(world)) == 0);
}

/* A boat told to run at the island stops there, and can go astern. */
static void test_shore(void)
{
    PC_BOAT *b = &world.boats.items[0];
    PC_CONTROLS ahead = {.throttle = 1.0f};
    PC_VEHICLE before;
    int i, k;

    CHECK(load(ISLAND "prop boat -200 0 180\n") == NULL);
    for (i = 0; i < 20 * SECOND; i++) {
        before = b->vehicle;
        _pc_drive_boat(&b->vehicle, PC_BOAT_SPEED, &ahead, DT);
        _pc_keep_afloat(&world, &b->vehicle, &before);
        for (k = 0; k < b->vehicle.collider.count; k++) {
            CHECK(is_wet(&world, b->vehicle.collider.x[k],
                         b->vehicle.collider.y[k]));
        }
    }
    CHECK(b->vehicle.collider.center[0] < -330.0f);
    ahead.throttle = -1.0f;
    for (i = 0; i < 5 * SECOND; i++) {
        before = b->vehicle;
        _pc_drive_boat(&b->vehicle, PC_BOAT_SPEED, &ahead, DT);
        _pc_keep_afloat(&world, &b->vehicle, &before);
    }
    CHECK(b->vehicle.collider.center[0] > -300.0f);
}

/* In open water: near its top speed, and round in the circle it is said to. */
static void test_motion(void)
{
    PC_CONTROLS controls = {.throttle = 1.0f};
    const PC_VEC2 at = {0.0f, 0.0f};
    int kind, i;

    for (kind = 0; kind < PC_BOAT_CARGO; kind++) {
        PC_VEHICLE v;

        _pc_place_boat(&v, (PC_BOAT_KIND)kind, at, 0.0f);
        controls.steering = 0.0f;
        for (i = 0; i < 60 * SECOND; i++) {
            _pc_drive_boat(&v, (PC_BOAT_KIND)kind, &controls, DT);
        }
        CHECK(v.velocity[0] * v.ppu / 9.0f > 0.7f * pc_boats[kind].top);
        CHECK(v.velocity[0] * v.ppu / 9.0f <= pc_boats[kind].top);
        CLOSE(v.collider.center[1], 0.0, 1.0);
        controls.steering = 1.0f;
        _pc_drive_boat(&v, (PC_BOAT_KIND)kind, &controls, DT);
        CHECK(v.angular_velocity > 0.0); /* to the right, on screen */
    }
}

/* The sailing van and a moored boat: solid, heard and felt. */
static void test_player(void)
{
    const PC_CONTROLS throttle = {.throttle = 1.0f};
    const PC_VEC2 at = {300.0f, 0.0f};
    PC_HIT found = {{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}};
    int i;

    CHECK(load(ISLAND "prop boat 500 0 90\n") == NULL);
    player->car.collider.angle = 0.0f;
    player->car.chassis.position[0] = at[0] / player->car.ppu;
    player->car.chassis.position[1] = at[1] / player->car.ppu;
    pc_set_polygon_position(&player->car.collider, (PC_VEC2){at[0], at[1]});
    player->car_z = -world.heights.drop;
    player->sails = true;
    for (i = 0; i < 15 * SECOND; i++) {
        int k;

        pc_step_world(&world, &(PC_INPUT){.controls = throttle});
        for (k = 0; k < world.hit_count; k++) {
            if (found.severity[0] == 0.0f && /* the first */
                (world.hits[k].b.type == PC_HIT_BOAT ||
                 world.hits[k].a.type == PC_HIT_BOAT)) {
                found = world.hits[k];
            }
        }
    }
    CHECK(found.a.type == PC_HIT_CAR && found.b.type == PC_HIT_BOAT);
    CHECK(found.zone[0] == PC_ZONE_FRONT && found.zone[1] == -1);
    CHECK(found.severity[0] >= PC_LEAST_HIT && found.severity[1] == 0.0f);
    CHECK(world.boats.items[0].vehicle.collider.center[0] == 500.0f);
}

/* The nearest two leave a wake at the sea's height, and no others. */
static void test_wakes(void)
{
    static const PC_CONTROLS idle;
    int i;

    CHECK(load(ISLAND "route boat_speed 4\n" RING) == NULL);
    pc_init_tracks(&tracks);
    player->view.position[0] = 600.0f;
    player->view.position[1] = 0.0f;
    for (i = 0; i < 4 * SECOND; i++) {
        _pc_step_boats(&world, &player->car, DT);
        pc_step_tracks(&tracks, &world, &level, &network, &idle);
    }
    CHECK(tracks.boats[0].boat > 0 && tracks.boats[1].boat > 0);
    CHECK(tracks.boats[0].boat != tracks.boats[1].boat);
    CHECK(tracks.wave_count > 8);
    CLOSE(tracks.waves[0].z, -world.heights.drop, 1e-4);
    player->view.position[0] = -4000.0f;
    pc_step_tracks(&tracks, &world, &level, &network, &idle);
    CHECK(tracks.boats[0].boat == 0 && tracks.boats[1].boat == 0);
}

/* Puts the van at a place, standing, east. */
static void put_van(float x, float y)
{
    pc_init_world(&world);
    CHECK(pc_apply_level(&world, &level, &network) == NULL);
    player->car.chassis.position[0] = x / player->car.ppu;
    player->car.chassis.position[1] = y / player->car.ppu;
    pc_set_polygon_position(&player->car.collider, (PC_VEC2){x, y});
}

static void ask(void)
{
    pc_step_world(&world, &(PC_INPUT){.seat = true});
}

/* On a boat from the quay, out to sea, and back on land with the van. */
static void test_boarding(void)
{
    static const PC_CONTROLS idle;
    PC_CONTROLS astern = {.throttle = -1.0f};
    float mass, fuel, left;
    int i;

    CHECK(load(ISLAND "prop boat -370 0 180\nprop ship -340 300 90\n") ==
          NULL);
    put_van(-900.0f, 0.0f); /* far from it */
    ask();
    CHECK(!pc_is_aboard(&world));
    put_van(-430.0f, 300.0f); /* a ship is not for him */
    ask();
    CHECK(!pc_is_aboard(&world));

    put_van(-430.0f, 0.0f);
    mass = player->handling.mass;
    player->car_damage.engine = 0.5f;
    fuel = player->fuel;
    ask();
    CHECK(pc_is_aboard(&world) && pc_is_afloat(&world));
    CHECK(world.boats.items[0].state == PC_BOAT_BOARDED);
    CLOSE(player->car.collider.center[0], -370.0, 2.0);
    CLOSE(player->car_z, -world.heights.drop, 1e-4);
    for (i = 0; i < 20 * SECOND; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = astern});
        CHECK(player->sea_steps == 0 && !player->sunk);
    }
    CHECK(player->car.collider.center[0] > -300.0f);
    CLOSE(player->car.collider.center[0],
          world.boats.items[0].vehicle.collider.center[0], 1e-3);
    CHECK(player->fuel == fuel && player->car_damage.engine == 0.5f);

    /* Far from land, and too fast near it, he stays aboard. */
    ask();
    CHECK(pc_is_aboard(&world));
    astern.throttle = 1.0f;
    for (i = 0; i < 60 * SECOND && player->car.collider.center[0] > -345.0f;
         i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = astern});
    }
    CHECK(player->car.collider.center[0] <= -345.0f);
    for (i = 0; i < 40 * SECOND && pc_get_player_speed(&world) > 1.0f; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
    }
    left = player->car.collider.center[0];
    ask();
    CHECK(!pc_is_aboard(&world));
    CHECK(world.boats.items[0].state == PC_BOAT_MOORED);
    CLOSE(world.boats.items[0].vehicle.collider.center[0], left, 2.0);
    CHECK(player->car.collider.count == 4 && player->handling.mass == mass);
    CHECK(player->car.collider.center[0] < -400.0f && player->car_z == 0.0f);
    for (i = 0; i < SECOND; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
    }
    CHECK(player->car_z == 0.0f && player->sea_steps == 0);

    /* The same boat can be taken again. */
    ask();
    CHECK(pc_is_aboard(&world));

    /* Another van, chosen meanwhile, is the one that he gets off with. */
    CHECK(pc_set_player_van(&world, PC_FLEET_DELIVERY_C));
    ask();
    CHECK(!pc_is_aboard(&world));
    CHECK(player->car_damage.kind == PC_FLEET_DELIVERY_C);
    CHECK(player->handling.mass == 1800.0f);
    CLOSE(hypotf(player->car.collider.x[1] - player->car.collider.x[0],
                 player->car.collider.y[1] - player->car.collider.y[0]),
          38.0, 0.01);
}

int main(void)
{
    test_level();
    test_motion();
    test_shore();
    test_obstacle();
    test_twins();
    test_player();
    test_boarding();
    test_wakes();
    test_shipped_level();

    return report();
}
