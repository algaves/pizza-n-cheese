/* What is heard: which sound, when, its variants, pauses and voices. */
#include <math.h>
#include <string.h>

#include "check.h"
#include "read_level.h"
#include "pc/vehicle_sound.h"
#include "sound_internal.h"

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world, twin;
static PC_PLAYER *const player = &world.players[0];
static PC_TRACKS tracks;
static PC_SOUND_MIX mix;
static int heard[PC_SOUNDS];

/* A square island: a sea wall in the west, a beach in the east. */
#define ISLAND                                                                \
    "sea\nisland grass\n-1200 -1200 0\n1200 -1200 100\n1200 1200 100\n"       \
    "-1200 1200 0\nclose\n"

static const PC_CONTROLS none = {0};
static const PC_CONTROLS go = {.throttle = 1.0f};
static const PC_CONTROLS tap = {.horn = true};

static void restart(void)
{
    pc_init_tracks(&tracks);
    pc_init_sound_mix(&mix);
    memset(heard, 0, sizeof(heard));
}

static void load(const char *text)
{
    char error[128] = "";

    CHECK(pc_parse_level(&level, text, error, sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
    pc_init_world(&world);
    CHECK(pc_apply_level(&world, &level, &network) == NULL);
    restart();
}

static void collect(void)
{
    int i;

    for (i = 0; i < mix.shot_count; i++) {
        heard[mix.shots[i].sample]++;
    }
    mix.shot_count = 0;
}

/* The sound alone, on the world as it is. */
static void listen(const PC_CONTROLS *input)
{
    pc_step_sound_mix(&mix, &world, &tracks, input);
    collect();
}

static void step(const PC_CONTROLS *input)
{
    pc_step_world(&world, &(PC_INPUT){.controls = *input});
    pc_step_tracks(&tracks, &world, &level, &network, input);
    listen(input);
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
    pc_init_camera(&player->view, v);
}

static int count(PC_SOUND first, int variants)
{
    int total = 0, i;

    for (i = 0; i < variants; i++) {
        total += heard[first + i];
    }
    return total;
}

static int count_crashes(void)
{
    return count(PC_SOUND_CRASH_LIGHT, 3) + count(PC_SOUND_CRASH_MEDIUM, 3) +
           count(PC_SOUND_CRASH_HEAVY, 2);
}

static void test_files(void)
{
    char path[1024];
    int i;

    for (i = 0; i < PC_SOUNDS; i++) {
        FILE *file;

        snprintf(path, sizeof(path), "%s/%s.ogg", PC_SOUND_DIR,
                 pc_get_sound_name((PC_SOUND)i));
        file = fopen(path, "rb");
        CHECK(file != NULL);
        if (file != NULL) {
            fclose(file);
        }
    }
    CHECK(PC_SOUNDS == 80);
}

static void test_engine_rest(void)
{
    PC_ENGINE_SOUND e;
    float g[PC_VAN_LOOPS];
    int i;

    pc_init_engine_sound(&e, 1);
    for (i = 0; i < 240; i++) {
        pc_step_engine_sound(&e, 0.0f, 0.0f, 1.0f, 0.0f, false);
    }
    pc_get_engine_gains(&e, g);
    CLOSE(g[0], 0.71, 1e-6);
    for (i = 1; i < PC_VAN_LOOPS; i++) {
        CLOSE(g[i], 0.0, 0.0);
    }
}

static void test_engine_run(void)
{
    static const float made_at[5] = {850.0f, 1250.0f, 1850.0f, 2700.0f,
                                     3900.0f};
    PC_ENGINE_SOUND e;
    float f = 0.0f;
    int i, k, gear = 1, changed = -1000, top = 1;

    pc_init_engine_sound(&e, 1);
    for (i = 0; i < 2400; i++) {
        float g[PC_VAN_LOOPS], on, sum = 0.0f;

        f = fminf(f + 3.0f / 120.0f, 38.0f);
        pc_step_engine_sound(&e, f, 1.0f, 1.0f, 0.0f, false);
        pc_get_engine_gains(&e, g);
        CHECK(e.rpm >= 700.0f && e.rpm <= 5400.0f);
        on = 0.4f + 0.6f * pc_get_engine_load(&e);
        for (k = 1; k < 5; k++) {
            sum += g[k] * g[k] / (on * on);
            if (g[k] > 0.0f) {
                CHECK(e.rpm / made_at[k] >= 0.75f &&
                      e.rpm / made_at[k] <= 1.40f);
            }
        }
        CLOSE(g[0] * g[0] / (0.71f * 0.71f) + sum, 1.0, 0.01);
        if (e.gear != gear) {
            CHECK(e.gear == gear + 1);
            CHECK(i - changed >= 42); /* 0.35 s */
            changed = i;
            gear = e.gear;
            top = gear;
        }
    }
    CHECK(top == 4);
}

/* The same drive twice, and no gain that jumps. */
static void test_drive(void)
{
    static float first[600][PC_SOUND_LOOPS];
    int pass, i, k;

    for (pass = 0; pass < 2; pass++) {
        float last[PC_SOUND_LOOPS] = {0.0f};

        load(ISLAND);
        put(-600.0f, 0.0f, 0.0f, 0.0f, 0.0f);
        for (i = 0; i < 600; i++) {
            const PC_CONTROLS drive = {.throttle = i < 400 ? 1.0f : -1.0f, .steering = i > 200 ? 0.5f : 0.0f, .handbrake = i > 300};

            step(&drive);
            for (k = 0; k < PC_SOUND_LOOPS; k++) {
                const bool horn =
                    k == PC_LOOP_HORN || k == PC_LOOP_TRAFFIC_HORN;

                CHECK(horn || fabsf(mix.loops[k].gain - last[k]) <= 0.2f);
                last[k] = mix.loops[k].gain;
                if (pass == 0) {
                    first[i][k] = mix.loops[k].gain;
                } else {
                    CHECK(mix.loops[k].gain == first[i][k]);
                }
            }
        }
    }
}

/* A vehicle of the traffic, standing, heading east. */
static void add_traffic(int i, PC_FLEET_KIND kind, float x, float y)
{
    PC_TRAFFIC_CAR *car = &world.traffic.cars[i];
    const PC_VEC2 at = {x, y}, way = {1.0f, 0.0f};

    memset(car, 0, sizeof(*car));
    _pc_stand_vehicle(&car->vehicle, kind, at, way);
    car->kind = kind;
    car->state = PC_TRAFFIC_DRIVING;
    pc_init_damage(&world.traffic_damage[i], kind);
    if (world.traffic.count <= i) {
        world.traffic.count = i + 1;
    }
}

static void test_damaged_and_sunk(void)
{
    int i;

    load(ISLAND);
    put(0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    add_traffic(0, PC_FLEET_HATCHBACK, 100.0f, 0.0f);
    player->car_damage.engine = 1.0f;
    for (i = 0; i < 360; i++) {
        listen(&none);
        CHECK(mix.engine.rpm >= 700.0f);
    }
    CHECK(mix.loops[PC_LOOP_ENGINE].gain > 0.1f);
    CHECK(mix.loops[PC_LOOP_RATTLE].gain > 0.1f);
    CHECK(mix.loops[PC_LOOP_TRAFFIC_ENGINE].gain > 0.0f);
    world.traffic.cars[0].state = PC_TRAFFIC_STUCK;
    for (i = 0; i < 120; i++) {
        listen(&none);
    }
    CLOSE(mix.loops[PC_LOOP_TRAFFIC_ENGINE].gain, 0.0, 1e-6);
    mix.engine.rpm = 3000.0f;
    player->sunk = true;
    listen(&none);
    CLOSE(mix.engine.rpm, 850.0, 1e-6);
    CLOSE(mix.loops[PC_LOOP_ENGINE].gain, 0.0, 0.0);
    CLOSE(mix.loops[PC_LOOP_RATTLE].gain, 0.0, 0.0);
}

static void test_tyres(void)
{
    int g;

    for (g = 0; g < PC_TYRE_GROUNDS; g++) {
        const PC_SLIP_RULE *rule = &pc_slip_rules[g];
        PC_TYRE_VOICE under, over;

        pc_get_tyre_voice((PC_TYRE_GROUND)g, rule->from - 0.1f, 0.0f, false,
                          &under);
        pc_get_tyre_voice((PC_TYRE_GROUND)g, rule->from + 0.5f, 3.0f, false,
                          &over);
        CLOSE(under.slip_gain, 0.0, 0.0);
        CHECK(over.slip_gain > 0.0f);
    }
}

static void add_hit(PC_HIT_CLASS type, int index, float severity)
{
    PC_HIT *h = &world.hits[world.hit_count++];
    const PC_HIT_REF car = {PC_HIT_CAR, 0};

    memset(h, 0, sizeof(*h));
    h->a = car;
    h->b.type = (uint8_t)type;
    h->b.index = (int16_t)index;
    h->point[0] = player->view.position[0];
    h->point[1] = player->view.position[1];
    h->severity[0] = severity;
}

static void hit_once(float severity)
{
    restart();
    world.hit_count = 0;
    add_hit(PC_HIT_PARKED, 0, severity);
    listen(&none);
    world.hit_count = 0;
}

static void test_crashes(void)
{
    int i, last = -1;

    load(ISLAND);
    put(0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    hit_once(2.4f);
    CHECK(count(PC_SOUND_CRASH_LIGHT, 3) == 1 && count_crashes() == 1);
    hit_once(2.5f);
    CHECK(count(PC_SOUND_CRASH_MEDIUM, 3) == 1 && count_crashes() == 1);
    hit_once(7.0f);
    CHECK(count(PC_SOUND_CRASH_HEAVY, 2) == 1 && count(PC_SOUND_GLASS, 2) == 1);

    /* Six steps running are one sound, and a push stays one. */
    restart();
    for (i = 0; i < 6; i++) {
        world.hit_count = 0;
        add_hit(PC_HIT_PARKED, 0, 3.0f);
        listen(&none);
    }
    CHECK(count_crashes() == 1);
    for (i = 0; i < 240; i++) {
        listen(&none);
    }
    CHECK(count_crashes() == 1);
    world.hit_count = 0;
    for (i = 0; i < 20; i++) { /* quiet: it opens */
        listen(&none);
    }
    add_hit(PC_HIT_PARKED, 0, 3.0f);
    listen(&none);
    CHECK(count_crashes() == 2);

    /* 128 hits: one in 4 steps. */
    restart();
    world.hit_count = 0;
    for (i = 0; i < PC_MAX_CONTACTS; i++) {
        add_hit(PC_HIT_PARKED, i % 16, 3.0f);
    }
    for (i = 0; i < 4; i++) {
        listen(&none);
    }
    CHECK(count_crashes() == 1);

    /* Never the variant that played last. */
    for (i = 0; i < 40; i++) {
        const PC_SOUND pick =
            _pc_pick_variant(&mix, PC_SOUND_CRASH_LIGHT, 3);

        CHECK((int)pick != last);
        last = (int)pick;
    }

    /* A cone alone only knocks. */
    restart();
    world.hit_count = 0;
    add_hit(PC_HIT_PROP, PC_WORLD_CONE, 1.0f);
    listen(&none);
    CHECK(count(PC_SOUND_KNOCK_PROP, 2) == 1 && count_crashes() == 0);
    world.hit_count = 0;

    /* Three voices: the softer finds none. */
    restart();
    CHECK(_pc_play_shot(&mix, PC_SOUND_CRASH_HEAVY, 0.5f, 1.0f, NULL, true));
    CHECK(_pc_play_shot(&mix, PC_SOUND_CRASH_HEAVY, 0.6f, 1.0f, NULL, true));
    CHECK(_pc_play_shot(&mix, PC_SOUND_CRASH_HEAVY, 0.7f, 1.0f, NULL, true));
    CHECK(!_pc_play_shot(&mix, PC_SOUND_CRASH_HEAVY, 0.4f, 1.0f, NULL, true));
    CHECK(!_pc_play_shot(&mix, PC_SOUND_CRASH_HEAVY, 0.9f, 1.0f, NULL,
                         false));
    CHECK(_pc_play_shot(&mix, PC_SOUND_CRASH_HEAVY, 0.8f, 1.0f, NULL, true));
    CHECK(mix.shots[3].voice == mix.shots[0].voice);
}

/* The player's own crash is neither placed nor faded; another's is both. */
static void test_crash_place(void)
{
    int player;

    load(ISLAND);
    put(0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    for (player = 0; player < 2; player++) {
        restart();
        world.hit_count = 0;
        add_hit(PC_HIT_PARKED, 0, 2.4f);
        world.hits[0].point[0] += 300.0f;
        if (!player) {
            world.hits[0].a.type = PC_HIT_TRAFFIC;
        }
        pc_step_sound_mix(&mix, &world, &tracks, &none);
        CHECK(mix.shot_count == 1);
        CHECK(mix.shots[0].placed == !player);
        if (player) { /* light: -13 to -7 dB, whole */
            CHECK(mix.shots[0].gain > 0.22f && mix.shots[0].gain < 0.45f);
        } else {
            CHECK(mix.shots[0].gain < 0.15f);
        }
    }
    world.hit_count = 0;
}

/* f from 12 to -12 m/s with no throttle, as the car turns round in a spin. */
static void test_engine_spin(void)
{
    PC_ENGINE_SOUND e;
    float f = 12.0f;
    int i;

    pc_init_engine_sound(&e, 1);
    for (i = 0; i < 600; i++) {
        pc_step_engine_sound(&e, f, 0.0f, 1.0f, 0.0f, false);
    }
    for (i = 0; i < 600; i++) {
        f = fmaxf(f - 0.2f, -12.0f);
        pc_step_engine_sound(&e, f, 0.0f, 1.0f, 0.0f, false);
    }
    CLOSE(e.rpm, 850.0, 1.0);
    for (i = 0; i < 600; i++) { /* asked for, it reverses */
        pc_step_engine_sound(&e, -5.0f, -1.0f, 1.0f, 0.0f, false);
    }
    CHECK(e.gear == -1);
    CLOSE(e.rpm, 2400.0, 1.0);
}

static void test_traffic_engines(void)
{
    int i, k;

    load(ISLAND);
    put(0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    for (i = 0; i < 7; i++) {
        add_traffic(i, PC_FLEET_SUV, 0.0f, 600.0f - 80.0f * (float)i);
    }
    for (i = 0; i < 24; i++) {
        listen(&none);
    }
    for (k = 0; k < PC_TRAFFIC_ENGINES; k++) {
        CHECK(mix.traffic[k].vehicle - 1 >= 3); /* the four nearest */
        CHECK(mix.loops[PC_LOOP_TRAFFIC_ENGINE + k].sample ==
              PC_SOUND_ENGINE_DIESEL);
    }
}

static void test_horn(void)
{
    static const PC_SOUND horns[PC_FLEET_KINDS] = {
        PC_SOUND_HORN_VAN_1, PC_SOUND_HORN_VAN_3,  PC_SOUND_HORN_VAN_2,
        PC_SOUND_HORN_CAR,   PC_SOUND_HORN_CAR,    PC_SOUND_HORN_CAR,
        PC_SOUND_HORN_DIESEL, PC_SOUND_HORN_DIESEL, PC_SOUND_HORN_DIESEL,
        PC_SOUND_HORN_CAR,   PC_SOUND_HORN_FIRE,  PC_SOUND_HORN_CAR};
    int i, on = 0;

    for (i = 0; i < PC_FLEET_KINDS; i++) {
        float pitch;

        CHECK(pc_get_horn((PC_FLEET_KIND)i, &pitch) == horns[i]);
    }
    load(ISLAND);
    for (i = 0; i < 60; i++) {
        listen(i == 0 ? &tap : &none);
        on += mix.loops[PC_LOOP_HORN].on;
    }
    CHECK(on == 17 && mix.loops[PC_LOOP_HORN].starts == 1);
}

/* A vehicle stands behind the player: it waits, taps, and again. */
static void wait_behind(int steps, int *patterns)
{
    uint32_t starts = mix.loops[PC_LOOP_TRAFFIC_HORN].starts;
    int i, k, quiet = 1000;

    *patterns = 0;
    for (i = 0; i < steps; i++) {
        for (k = 0; k < world.traffic.count; k++) {
            world.traffic.cars[k].still++;
        }
        listen(&none);
        if (mix.loops[PC_LOOP_TRAFFIC_HORN].on) {
            /* 3 s between two of them, but for the taps of one. */
            CHECK(quiet < 60 || quiet >= 360);
            quiet = 0;
        } else {
            quiet++;
        }
        if (mix.loops[PC_LOOP_TRAFFIC_HORN].starts != starts) {
            CHECK(*patterns > 0 || i >= 359);
            starts = mix.loops[PC_LOOP_TRAFFIC_HORN].starts;
            (*patterns)++;
        }
    }
}

static void place_queue(void)
{
    load(ISLAND);
    put(0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    add_traffic(0, PC_FLEET_FAMILIAR, -60.0f, 0.0f);
}

static void test_traffic_horn(void)
{
    uint32_t red = 0;
    int patterns;

    place_queue();
    wait_behind(360 + 600 + 720 + 900, &patterns);
    CHECK(patterns == 4); /* a tap, two taps, a long one */
    wait_behind(1200, &patterns);
    CHECK(patterns == 0); /* and nothing for 30 s */

    place_queue();
    put(0.0f, 300.0f, 0.0f, 0.0f, 0.0f);
    wait_behind(2000, &patterns);
    CHECK(patterns == 0);

    while (pc_get_lamp(0, 0, red) != PC_LAMP_RED) {
        red++;
    }
    place_queue();
    world.traffic.step = red;
    world.traffic.map.lane_count = 1;
    world.traffic.map.tracks[0].phase = 0;
    world.traffic.map.tracks[0].junction = 0;
    world.traffic.map.junctions[0].controller = 0;
    wait_behind(2000, &patterns);
    CHECK(patterns == 0);

    /* Two that are kept: never at once, and 3 s apart. */
    place_queue();
    add_traffic(1, PC_FLEET_SUV, -100.0f, 8.0f);
    wait_behind(3000, &patterns);
    CHECK(patterns > 1);
}

static void test_traffic_untouched(void)
{
    int pass, i;

    for (pass = 0; pass < 2; pass++) {
        PC_WORLD *w = pass ? &twin : &world;

        {
            char error[128] = "";

            CHECK(pc_parse_level(&level, read_level_text(PC_LEVEL_FILE), error,
                                 sizeof(error)));
        }
        CHECK(pc_build_road_network(&network, &level));
        pc_init_world(w);
        CHECK(pc_apply_level(w, &level, &network) == NULL);
    }
    restart();
    for (i = 0; i < 1200; i++) {
        pc_step_world(&twin, &(PC_INPUT){.controls = go});
        step(&go);
    }
    CHECK(world.traffic.count > 0);
    /* Field by field: the controls' padding is whatever the stack had. */
    for (i = 0; i < world.traffic.count; i++) {
        const PC_TRAFFIC_CAR *a = &world.traffic.cars[i];
        const PC_TRAFFIC_CAR *b = &twin.traffic.cars[i];

        CHECK(memcmp(&a->vehicle.collider, &b->vehicle.collider,
                     sizeof(a->vehicle.collider)) == 0);
        CHECK(a->state == b->state && a->along == b->along &&
              a->random == b->random && a->still == b->still &&
              a->controls.throttle == b->controls.throttle);
    }
}

static void test_wall_into_sea(void)
{
    int i, bubbles = 0;

    load(ISLAND);
    put(-1560.0f, 0.0f, 0.0f, 180.0f, 120.0f);
    for (i = 0; i < 900 && !player->sunk; i++) {
        step(&none);
        bubbles += mix.loops[PC_LOOP_WATER].sample == PC_SOUND_BUBBLES &&
                   mix.loops[PC_LOOP_WATER].gain > 0.05f;
    }
    CHECK(player->sunk);
    CHECK(count(PC_SOUND_WATER_HEAVY, 3) == 1);
    CHECK(count(PC_SOUND_WATER_LIGHT, 2) == 0);
    CHECK(bubbles > 100);
    CLOSE(mix.loops[PC_LOOP_WATER].gain, 0.0, 0.0);
}

static void test_wall_onto_sand(void)
{
    int i;

    load(ISLAND);
    for (i = 1300; i < 1500 && pc_get_height(&world.heights, (float)i, 0.0f) >
                                   -2.0f;
         i++) {
    }
    put((float)i - 30.0f, 0.0f, 0.0f, 0.0f, 50.0f);
    for (i = 0; i < 240; i++) {
        step(&none);
    }
    CHECK(count(PC_SOUND_FALL_SAND, 2) == 1);
    CHECK(count(PC_SOUND_FALL_GROUND, 2) == 0);
}

static void test_down_ramp(void)
{
    int i;

    load(ISLAND "ramp 1395 0 0 200 90\n");
    put(1380.0f, 0.0f, 0.0f, 0.0f, 30.0f);
    for (i = 0; i < 480 && player->car.collider.center[0] < 1590.0f; i++) {
        step(&none);
    }
    CHECK(player->car.collider.center[0] > 1450.0f);
    CHECK(count(PC_SOUND_FALL_SAND, 2) + count(PC_SOUND_FALL_GROUND, 2) == 0);
}

static void test_drive_into_sea(void)
{
    int i;

    load(ISLAND);
    put(1520.0f, 0.0f, 0.0f, 0.0f, 60.0f);
    player->car_z = pc_get_height(&world.heights, 1520.0f, 0.0f);
    for (i = 0; i < 1200 && !player->sunk; i++) {
        step(player->sea_steps > 0 ? &none : &go);
    }
    CHECK(player->sunk);
    CHECK(count(PC_SOUND_WATER_LIGHT, 2) == 1);
    CHECK(count(PC_SOUND_WATER_HEAVY, 3) == 0);
}

static void test_sail(void)
{
    int i;

    load(ISLAND);
    put(1900.0f, 0.0f, -PC_SEA_DROP, 90.0f, 60.0f);
    player->sails = true;
    for (i = 0; i < 240; i++) {
        step(&go);
    }
    CHECK(mix.loops[PC_LOOP_WATER].sample == PC_SOUND_WAKE);
    CHECK(mix.loops[PC_LOOP_WATER].gain > 0.1f);
    CLOSE(mix.loops[PC_LOOP_SLIP].gain, 0.0, 1e-4);
    CLOSE(mix.loops[PC_LOOP_ROLL].gain, 0.0, 1e-4);
    CHECK(mix.loops[PC_LOOP_SEA_OPEN].gain > 0.05f);
}

/* The wake's level with the van on water at a speed, forward and aside. */
static float get_wake(float forward, float aside)
{
    int i;

    load(ISLAND);
    put(1900.0f, 0.0f, -PC_SEA_DROP, 0.0f, forward * _PC_PPM);
    player->car.velocity[1] = aside * _PC_PPM / player->car.ppu;
    player->sails = true;
    tracks.wheels[0].wet = true;
    for (i = 0; i < 240; i++) {
        listen(&none);
    }
    return mix.loops[PC_LOOP_WATER].gain;
}

static void test_wake_speed(void)
{
    CLOSE(get_wake(8.0f, 0.0f), _pc_gain(-6.0f), 0.01);
    CLOSE(get_wake(0.0f, 8.0f), _pc_gain(-6.0f), 0.01);
}

static void test_shore(void)
{
    int i;

    load(ISLAND);
    put(0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    for (i = 0; i < 240; i++) {
        listen(&none);
    }
    CLOSE(mix.loops[PC_LOOP_SEA_SHORE].gain, 0.0, 0.0);
    CLOSE(mix.loops[PC_LOOP_SEA_OPEN].gain, 0.0, 0.0);
    load("zone grass 0 0 100 100\n");
    for (i = 0; i < 240; i++) {
        listen(&none);
    }
    CLOSE(mix.loops[PC_LOOP_SEA_SHORE].gain, 0.0, 0.0);
    CLOSE(mix.loops[PC_LOOP_SEA_OPEN].gain, 0.0, 0.0);
}

static void test_scrape(void)
{
    const PC_CONTROLS lean = {.throttle = 1.0f, .steering = -0.3f};
    int i, touched = 0, scraped = 0;

    load("building -1000 -200 2000 160\n");
    put(-600.0f, -26.0f, 0.0f, 0.0f, 60.0f);
    for (i = 0; i < 600; i++) {
        step(&lean);
        touched += player->touching;
        scraped += mix.loops[PC_LOOP_SCRAPE].gain > 0.02f;
    }
    CHECK(touched > 300);
    CHECK(scraped > 300);
    put(-600.0f, -26.0f, 0.0f, 270.0f, 0.0f);
    for (i = 0; i < 360; i++) {
        const PC_CONTROLS push = {.throttle = 0.3f};

        step(&push);
    }
    CHECK(player->touching);
    CLOSE(mix.loops[PC_LOOP_SCRAPE].gain, 0.0, 1e-3);
}

static void test_seat(void)
{
    int i;

    load(ISLAND);
    listen(&none); /* who is where is told from a change alone */
    CHECK(mix.seat_age == _PC_SEAT_DONE);
    player->walker.seat = PC_SEAT_ON_FOOT;
    for (i = 0; i < 180; i++) {
        listen(&none);
    }
    CHECK(count(PC_SOUND_ENGINE_STOP, 4) == 1);
    CHECK(heard[PC_SOUND_DOOR_OPEN] == 1 && heard[PC_SOUND_DOOR_CLOSE] == 1);
    for (i = 0; i < PC_VAN_LOOPS; i++) {
        CLOSE(mix.loops[PC_LOOP_ENGINE + i].gain, 0.0, 0.0);
    }
    player->walker.seat = PC_SEAT_DRIVING;
    player->walker.start_steps = PC_START_STEPS;
    for (i = 0; i < 90; i++) { /* cranking: no loop yet */
        listen(&none);
        CLOSE(mix.loops[PC_LOOP_ENGINE].gain, 0.0, 0.0);
    }
    CHECK(count(PC_SOUND_ENGINE_START, 4) == 1);
    CHECK(heard[PC_SOUND_DOOR_OPEN] == 2 && heard[PC_SOUND_DOOR_CLOSE] == 2);
    for (i = 0; i < 360; i++) {
        listen(&none);
    }
    CHECK(mix.loops[PC_LOOP_ENGINE].gain > 0.0f);
}

/* With a door that moves: heard as it moves, and started as it closes. */
static void test_seat_by_the_door(void)
{
    load(ISLAND);
    player->walker.doors = 1u << PC_FLEET_DELIVERY_A;
    player->car_damage.kind = PC_FLEET_DELIVERY_A;
    listen(&none);
    player->walker.seat = PC_SEAT_GETTING_OUT;
    listen(&none);
    CHECK(heard[PC_SOUND_DOOR_OPEN] == 0);
    player->walker.door = 1;
    listen(&none);
    player->walker.door = 0;
    listen(&none);
    CHECK(heard[PC_SOUND_DOOR_OPEN] == 1 && heard[PC_SOUND_DOOR_CLOSE] == 1);
    player->walker.seat = PC_SEAT_GETTING_IN;
    player->walker.door = 4;
    listen(&none);
    CHECK(count(PC_SOUND_ENGINE_START, 4) == 0);
    player->walker.door = 3;
    player->walker.start_steps = PC_START_STEPS;
    listen(&none);
    CHECK(count(PC_SOUND_ENGINE_START, 4) == 1);
}

static void test_pizzas(void)
{
    int i;

    load(ISLAND);
    player->delivery.loaded = true;
    listen(&none);
    player->delivery.loaded = false;
    player->delivery.dropped = true;
    listen(&none);
    CHECK(heard[PC_SOUND_DOORBELL] == 0); /* the box is in the air */
    player->delivery.dropped = false;
    player->delivery.rang = true;
    listen(&none);
    CHECK(heard[PC_SOUND_DOORBELL] == 1 && heard[PC_SOUND_HAND_BELL] == 0);
    player->delivery.on_beach = true;
    listen(&none);
    CHECK(heard[PC_SOUND_DOORBELL] == 1 && heard[PC_SOUND_HAND_BELL] == 1);
    player->delivery.rang = player->delivery.on_beach = false;
    player->delivery.tossed = true;
    listen(&none);
    CHECK(heard[PC_SOUND_PIZZA_TOSS] == 1);
    player->delivery.tossed = false;
    player->delivery.late = true;
    listen(&none);
    CHECK(heard[PC_SOUND_PIZZA_LOAD] == 1 && heard[PC_SOUND_PIZZA_LATE] == 1);
    CHECK(count(PC_SOUND_PIZZA_DELIVER, 2) == 1);
    player->delivery.lost = true; /* with an expiry: the loss alone */
    listen(&none);
    player->delivery.late = false;
    listen(&none);
    player->delivery.lost = false;
    for (i = 0; i < 60; i++) {
        listen(&none);
    }
    CHECK(count(PC_SOUND_PIZZA_LOST, 2) == 1);
    CHECK(heard[PC_SOUND_PIZZA_LATE] == 1);
    player->delivery.pizzas = 2;
    for (player->sea_steps = 1; player->sea_steps < 360; player->sea_steps++) {
        listen(&none);
    }
    CHECK(heard[PC_SOUND_PIZZA_LOST_SEA] == 1);
    player->sunk = player->delivery.lost = true; /* or towed: silent */
    listen(&none);
    player->sunk = player->delivery.lost = false;
    for (i = 0; i < 60; i++) {
        listen(&none);
    }
    CHECK(count(PC_SOUND_PIZZA_LOST, 2) == 1);
}

int main(void)
{
    test_files();
    test_engine_rest();
    test_engine_run();
    test_engine_spin();
    test_drive();
    test_damaged_and_sunk();
    test_tyres();
    test_crashes();
    test_crash_place();
    test_traffic_engines();
    test_horn();
    test_traffic_horn();
    test_traffic_untouched();
    test_wall_into_sea();
    test_wall_onto_sand();
    test_down_ramp();
    test_drive_into_sea();
    test_sail();
    test_wake_speed();
    test_shore();
    test_scrape();
    test_seat();
    test_seat_by_the_door();
    test_pizzas();
    return report();
}
