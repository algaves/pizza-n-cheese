/* The van that sails: it does not sink, and what it does to the water. */
#include <string.h>

#include "check.h"
#include "pc/tracks.h"

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world;
static PC_PLAYER *const player = &world.players[0];
static PC_TRACKS tracks;

#define ISLAND                                                                \
    "sea\nisland grass\n-1200 -1200 0\n1200 -1200 0\n1200 1200 0\n"           \
    "-1200 1200 0\nclose\n"

static void load(void)
{
    char error[128] = "";

    CHECK(pc_parse_level(&level, ISLAND, error, sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
    pc_init_world(&world);
    CHECK(pc_apply_level(&world, &level, &network) == NULL);
    pc_init_tracks(&tracks);
}

/* A craft at x, y heading east; it goes at f m/s for so many steps. */
static void sail(PC_CRAFT *c, float x, float y, float f, float yaw, int steps)
{
    int i;

    *c = (PC_CRAFT){{x, y}, {1.0f, 0.0f}, f, 0.0f, yaw, 41.0f, 16.0f};
    for (i = 0; i < steps; i++) {
        tracks.step++;
        c->at[0] += f * 9.0f / 120.0f;
        pc_step_wake(&tracks, &world, &level, &network, c, &pc_van_hull,
                     0.5f);
    }
}

/* How far from the course the waves of a side are, on the whole. */
static float get_spread(int side, float *strength)
{
    float sum = 0.0f, total = 0.0f;
    int i, n = 0;

    for (i = 0; i < PC_MAX_WAVES; i++) {
        PC_QUAD q;

        if (tracks.waves[i].side == side && pc_get_wave(&tracks, i, &q)) {
            sum += fabsf(q.at[0][1]) / (float)(tracks.step -
                                               tracks.waves[i].ends[0].born);
            total += tracks.waves[i].ends[0].strength;
            n++;
        }
    }
    CHECK(n > 0);
    *strength = total / (float)(n > 0 ? n : 1);
    return sum / (float)(n > 0 ? n : 1);
}

static void test_waves(void)
{
    PC_CRAFT c;
    float inner, outer, slow, fast, unused;

    load();
    player->sails = true;
    sail(&c, 1500.0f, 0.0f, 3.0f, 0.0f, 200);
    CHECK(tracks.wave_count > 0 && tracks.next_puff > 0);
    slow = get_spread(1, &unused) / (3.0f * 9.0f);
    load();
    sail(&c, 1500.0f, 0.0f, 10.0f, 0.0f, 200);
    fast = get_spread(1, &unused) / (10.0f * 9.0f);
    CHECK(fast < slow); /* a planing V is narrower */

    load();
    sail(&c, 1500.0f, 0.0f, 6.0f, 1.0f, 100); /* turning right */
    get_spread(1, &inner);
    get_spread(-1, &outer);
    CHECK(outer > inner);
}

static void test_shore(void)
{
    PC_QUAD quads[PC_OUTLINE];
    PC_CRAFT c = {{0}, {1.0f, 0.0f}, 2.0f, 0.0f, 0.0f, 41.0f, 16.0f};
    int i, dry = 0;

    load();
    CHECK(pc_get_collar(&world, &pc_van_hull, &c, 0, quads) == 0.0f);
    c.at[0] = 1600.0f;
    CHECK(pc_get_collar(&world, &pc_van_hull, &c, 0, quads) == 0.0f); /* in the air */
    player->car_z = -world.heights.drop;
    CLOSE(pc_get_collar(&world, &pc_van_hull, &c, 0, quads), 1.0, 1e-5);
    /* half in, across the coast */
    for (c.at[0] = 1100.0f; c.at[0] < 1500.0f &&
                            pc_get_collar(&world, &pc_van_hull, &c, 0, quads) < 0.2f;
         c.at[0] += 2.0f) {
    }
    CHECK(pc_get_collar(&world, &pc_van_hull, &c, 0, quads) > 0.2f);
    for (i = 0; i < PC_OUTLINE; i++) {
        dry += quads[i].strength[0] == 0.0f;
    }
    CHECK(dry > 0 && dry < PC_OUTLINE);
    player->car_z = 0.0f; /* up on a wall or a pier, past its edge */
    CHECK(pc_get_collar(&world, &pc_van_hull, &c, 0, quads) == 0.0f);
}

/* Sailing it neither sinks nor loses its controls; ending it at sea does. */
static void test_power_up(void)
{
    static const PC_CONTROLS go = {.throttle = 1.0f};
    PC_VEC2 at = {1700.0f, 0.0f};
    int i;

    load();
    player->sails = true;
    player->car.chassis.position[0] = at[0] / player->car.ppu;
    player->car.chassis.position[1] = 0.0;
    pc_set_polygon_position(&player->car.collider, at);
    player->car_z = -world.heights.drop;
    for (i = 0; i < 2 * PC_SINK_STEPS; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = go});
        pc_step_tracks(&tracks, &world, &level, &network, &go);
    }
    CHECK(!player->sunk && player->sea_steps == 0 && player->throttle == 1.0f);
    CHECK(tracks.sinking[0].count == 0 && tracks.wave_count > 0);
    printf("top speed afloat: %.1f km/h\n", pc_get_player_speed(&world));
    player->sails = false;
    pc_step_world(&world, &(PC_INPUT){.controls = go});
    pc_step_tracks(&tracks, &world, &level, &network, &go);
    CHECK(tracks.sinking[0].count == 1);
}

int main(void)
{
    test_waves();
    test_shore();
    test_power_up();
    return report();
}
