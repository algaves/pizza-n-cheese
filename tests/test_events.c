/* Emergency events on the shipped level: where they start, go and end. */
#include <string.h>

#include "check.h"
#include "pc/timestep.h"
#include "pc/vehicle_sound.h"
#include "pc/world.h"
#include "read_level.h"

#include "people_internal.h"

#define SECOND 120 /* steps */
#define HIDDEN 850.0f /* pixels: what the camera never sees */

static const PC_CONTROLS idle;
static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world, other, start;

static PC_TRAFFIC *const traffic = &world.traffic;
static PC_EMERGENCY *const now = &world.events.now;

static void load(void)
{
    char error[128] = "";

    CHECK(pc_parse_level(&level, read_level_text(PC_MAP_FILE), error,
                         sizeof(error)));
    CHECK(level.events);
    level.people_count = 0; /* faster, and the others test them */
    CHECK(pc_build_road_network(&network, &level));
    pc_init_world(&start);
    CHECK(pc_apply_level(&start, &level, &network) == NULL);
    CHECK(start.events.on && start.events.now.kind == PC_EMERGENCY_NONE);
}

static float get_away(int slot)
{
    const float *at = traffic->cars[slot].vehicle.collider.center;

    return hypotf(at[0] - world.view.position[0],
                  at[1] - world.view.position[1]);
}

static int count_on_duty(void)
{
    int i, count = 0;

    for (i = 0; i < traffic->count; i++) {
        count += traffic->cars[i].duty != PC_DUTY_NONE;
    }
    return count;
}

/* A world in which an event of the kind has just started. */
static bool begin(PC_EMERGENCY_KIND kind)
{
    uint32_t seed;

    for (seed = 1; seed < 60; seed++) {
        world = start;
        world.events.random = seed;
        world.events.next_step = 0;
        world.traffic.step = 0;
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        if (now->kind == kind) {
            return true;
        }
    }
    CHECK(!"no such event starts");

    return false;
}

static void check_way(void)
{
    const PC_TRAFFIC_MAP *map = &traffic->map;
    bool met = false;
    int i, k;

    CHECK(now->way_count >= 3 && now->way_count % 2 == 1);
    for (i = 0; i + 1 < now->way_count; i++) {
        const PC_TRACK *t = &map->tracks[now->way[i]];

        CHECK((now->way[i] < map->lane_count) == (i % 2 == 0));
        CHECK(now->way[i + 1] >= t->next &&
              now->way[i + 1] < t->next + t->next_count);
        met = met || (t->turn >= 0 && t->junction == now->meet);
        for (k = i + 1; k < now->way_count; k++) {
            CHECK(now->way[i] != now->way[k]);
        }
    }
    CHECK(met);
}

static void test_start(void)
{
    static const PC_FLEET_KIND kinds[] = {PC_FLEET_AMBULANCE,
                                          PC_FLEET_FIRE_ENGINE};
    int kind, i;

    for (kind = PC_EMERGENCY_AMBULANCE; kind <= PC_EMERGENCY_CHASE; kind++) {
        if (!begin((PC_EMERGENCY_KIND)kind)) {
            continue;
        }
        CHECK(count_on_duty() == now->car_count);
        check_way();
        for (i = 0; i < now->car_count; i++) {
            const PC_TRAFFIC_CAR *car = &traffic->cars[now->cars[i]];

            CHECK(get_away(now->cars[i]) > HIDDEN);
            CHECK(car->route[0] == now->way[0]);
            CHECK(car->route[1] == now->way[1]);
            CHECK(world.traffic_damage[now->cars[i]].kind == car->kind);
        }
        if (kind == PC_EMERGENCY_CHASE) {
            CHECK(now->car_count >= 2);
            CHECK(traffic->cars[now->cars[0]].duty == PC_DUTY_FUGITIVE);
            CHECK(traffic->cars[now->cars[1]].duty == PC_DUTY_PURSUER);
            CHECK(traffic->cars[now->cars[1]].kind == PC_FLEET_POLICE);
        } else {
            CHECK(now->car_count == 1);
            CHECK(traffic->cars[now->cars[0]].kind == kinds[kind - 1]);
        }
    }
}

/* One who drives along a lane: the way comes from another road, in time. */
static void test_meeting(void)
{
    const PC_TRAFFIC_MAP *map;
    int lane, found = 0;

    world = start;
    map = &traffic->map;
    for (lane = 0; lane < map->lane_count; lane += 37) {
        const PC_TRACK *t = &map->tracks[lane];
        _PC_EVENT_WAY way;
        PC_VEC2 at, along;
        int i;

        pc_get_track_point(map, lane, t->length / 2.0f, at, along);
        _pc_stand_vehicle(&world.car, PC_PLAYER_KIND, at, along);
        world.car.velocity[0] = 100.0f / world.car.ppu;
        pc_init_camera(&world.view, &world.car);
        if (!_pc_find_event_way(&world, 1, 3.0f, &way)) {
            continue;
        }
        found++;
        CHECK(way.due >= 6.0f && way.due <= 20.0f);
        for (i = 0; i < way.count; i++) {
            if (map->tracks[way.tracks[i]].turn >= 0 &&
                map->tracks[way.tracks[i]].junction == way.meet) {
                break;
            }
        }
        CHECK(i > 0 && i < way.count);
    }
    CHECK(found > 0);
}

/* From start to end: nobody appears, goes or changes in sight. */
static void test_run(PC_EMERGENCY_KIND kind)
{
    static uint8_t duty[PC_MAX_TRAFFIC];
    static int kinds[PC_MAX_TRAFFIC];
    int i, k;

    if (!begin(kind)) {
        return;
    }
    for (i = 0; i < 180 * SECOND && now->kind != PC_EMERGENCY_NONE; i++) {
        for (k = 0; k < traffic->count; k++) {
            duty[k] = traffic->cars[k].duty;
            kinds[k] = (int)traffic->cars[k].kind;
        }
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        for (k = 0; k < traffic->count; k++) {
            const PC_TRAFFIC_CAR *car = &traffic->cars[k];

            CHECK(fabsf(car->aside) < 28.0f);
            /* After an arrest they stop being on duty where they are. */
            if ((duty[k] != car->duty &&
                 !(now->caught && car->duty == PC_DUTY_NONE)) ||
                kinds[k] != (int)car->kind) {
                CHECK(get_away(k) > HIDDEN || car->sea_steps > 0);
            }
        }
    }
    printf("event %d: over after %d s\n", (int)kind, i / SECOND);
    CHECK(now->kind == PC_EMERGENCY_NONE);
    CHECK(count_on_duty() == 0);
    CHECK(world.events.next_step >= traffic->step + 59 * SECOND);
    for (k = 0; k < traffic->count; k++) {
        CHECK(traffic->cars[k].kind == start.traffic.cars[k].kind);
        CHECK(traffic->cars[k].paint == start.traffic.cars[k].paint);
    }
}

/* However heavy, a kind brakes as hard as those on duty count on. */
static void test_brakes(void)
{
    int kind;

    for (kind = 0; kind < PC_FLEET_KINDS; kind++) {
        PC_HANDLING h;

        _pc_get_traffic_handling(&h, (PC_FLEET_KIND)kind);
        CHECK(h.brake_force / h.mass * h.pixels_per_meter >= _PC_DUTY_BRAKING);
    }
}

static void test_right_of_way(void)
{
    const PC_TRAFFIC_MAP *map = &traffic->map;
    PC_TRAFFIC_CAR *car;
    const PC_TRACK *turn;
    int i, others = 0;

    if (!begin(PC_EMERGENCY_AMBULANCE)) {
        return;
    }
    car = &traffic->cars[now->cars[0]];
    car->along = map->tracks[car->route[0]].length - 40.0f;
    CHECK(_pc_is_rushing(&world, now->cars[0]));
    turn = &map->tracks[car->route[1]];
    CHECK(!_pc_is_turn_preempted(&world, car->route[1]));
    for (i = map->lane_count; i < map->track_count; i++) {
        if (map->tracks[i].junction == turn->junction &&
            map->tracks[i].from != turn->from) {
            others++;
            CHECK(_pc_is_turn_preempted(&world, i));
        }
    }
    CHECK(others > 0);
    /* Standing for long it has no privilege: nothing locks. */
    car->stood = 5 * SECOND;
    CHECK(!_pc_is_rushing(&world, now->cars[0]));
    CHECK(!_pc_is_turn_preempted(&world, car->route[1]));
}

/* What it is given while it stands does not make it rush for ever. */
static void test_patience(void)
{
    PC_TRAFFIC_CAR *car;
    int i;

    if (!begin(PC_EMERGENCY_AMBULANCE)) {
        return;
    }
    car = &traffic->cars[now->cars[0]];
    car->along = traffic->map.tracks[car->route[0]].length - 40.0f;
    car->vehicle.velocity[0] = car->vehicle.velocity[1] = 0.0f;
    car->held_count = 1;
    car->held[0] = car->route[1];
    /* So long before the line it gives its turn back; a new one it keeps. */
    car->still = car->stood = 361;
    _pc_yield(&world, now->cars[0]);
    CHECK(car->held_count == 0 || car->still == 0);
    for (i = 1; i < 100; i++) {
        car->held_count = 1;
        car->held[0] = car->route[1];
        car->still = i;
        car->stood = 380 + i;
        _pc_yield(&world, now->cars[0]);
        CHECK(car->held_count >= 1 && car->held[0] == car->route[1]);
        CHECK(car->stood == 380 + i);
    }
    CHECK(_pc_is_rushing(&world, now->cars[0]));
    car->stood = 480;
    CHECK(!_pc_is_rushing(&world, now->cars[0]));
}

/* Backing away starts its patience again, but not its time about one place. */
static void test_pinned(void)
{
    PC_TRAFFIC_CAR *car;
    int i;

    if (!begin(PC_EMERGENCY_FIRE)) {
        return;
    }
    car = &traffic->cars[now->cars[0]];
    car->vehicle.knock = 0.0f;
    for (i = 0; i < 1000; i++) {
        car->stood = i % 400;
        _pc_step_events(&world);
        CHECK(car->duty == PC_DUTY_RESPONDER);
        if (i == 800) {
            CHECK(_pc_is_rushing(&world, now->cars[0]));
        }
    }
    CHECK(!_pc_is_rushing(&world, now->cars[0]));
    car->vehicle.collider.center[0] += 100.0f; /* it has got away */
    _pc_step_events(&world);
    CHECK(_pc_is_rushing(&world, now->cars[0]));
}

/* On its turn without holding it, it does not wait for who waits for it. */
static void test_stuck_holder(void)
{
    const PC_TRAFFIC_MAP *map = &traffic->map;
    PC_TRAFFIC_CAR *car, *other;
    const PC_TRACK *turn;
    int i, across = -1;

    if (!begin(PC_EMERGENCY_FIRE)) {
        return;
    }
    car = &traffic->cars[now->cars[0]];
    other = &traffic->cars[now->cars[0] == 0 ? 1 : 0];
    for (i = 0; i < traffic->count; i++) {
        _pc_release_all(&traffic->cars[i]);
    }
    _pc_start_route(map, car, car->route[1], 10.0f);
    turn = &map->tracks[car->route[0]];
    for (i = map->lane_count; i < map->track_count; i++) {
        if (map->tracks[i].junction == turn->junction &&
            (turn->conflicts >> map->tracks[i].turn & 1)) {
            across = i;
        }
    }
    CHECK(across >= 0);
    other->held_count = 1;
    other->held[0] = (uint16_t)across;
    other->stood = 480;
    _pc_yield(&world, now->cars[0]);
    CHECK(car->held_count == 0);
    other->stood = 481;
    _pc_yield(&world, now->cars[0]);
    CHECK(car->held_count == 1 && car->held[0] == car->route[0]);
}

/* The player stands before it on a junction: it lets the others pass. */
static void test_back_away(void)
{
    PC_TRAFFIC_CAR *car;

    if (!begin(PC_EMERGENCY_AMBULANCE)) {
        return;
    }
    car = &traffic->cars[now->cars[0]];
    car->vehicle.knock = 0.0f;
    _pc_start_route(&traffic->map, car, car->route[1], 10.0f);
    car->held_count = 1;
    car->held[0] = car->route[0];
    car->still = car->stood = 480;
    _pc_update_state(&world, now->cars[0], 0.0f, 0.0f);
    CHECK(car->state == PC_TRAFFIC_DRIVING && car->held_count == 1);
    car->stood = 481;
    _pc_update_state(&world, now->cars[0], 0.0f, 0.0f);
    CHECK(car->state == PC_TRAFFIC_REJOINING && car->reversing > 0);
    CHECK(car->held_count == 0);
}

/* Once it has chosen another way, the event's does not come back. */
static void test_other_way(void)
{
    PC_TRAFFIC_CAR *car;
    uint16_t planned;

    if (!begin(PC_EMERGENCY_AMBULANCE)) {
        return;
    }
    car = &traffic->cars[now->cars[0]];
    planned = car->route[1];
    car->route[1] = 0;
    _pc_keep_way(&world, now->cars[0]);
    CHECK(car->route[1] == planned);
    _pc_leave_way(&world, now->cars[0]);
    car->route[1] = 0;
    _pc_keep_way(&world, now->cars[0]);
    CHECK(car->route[1] == 0);
}

/* A citizen on the ambulance's lane, ahead of it, pulls over if it can. */
static void test_making_way(void)
{
    const PC_TRAFFIC_MAP *map = &traffic->map;
    PC_TRAFFIC_CAR *car, *citizen;
    int lane, slot;

    if (!begin(PC_EMERGENCY_AMBULANCE)) {
        return;
    }
    car = &traffic->cars[now->cars[0]];
    slot = now->cars[0] == 0 ? 1 : 0;
    citizen = &traffic->cars[slot];
    for (lane = 0; lane < map->lane_count &&
                   (map->tracks[lane].length < 300.0f ||
                    _pc_get_pass(map, lane, -1) == 0.0f);
         lane++) {
    }
    CHECK(lane < map->lane_count);
    CHECK(_pc_get_pass(map, lane, -1) < 0.0f); /* to its left */
    _pc_start_route(map, car, lane, 50.0f);
    _pc_start_route(map, citizen, lane, 200.0f);
    citizen->held_count = 0;
    CHECK(_pc_must_make_way(&world, slot));
    citizen->along = 60.0f; /* near the junction: it goes on */
    CHECK(!_pc_must_make_way(&world, slot));
    citizen->along = 200.0f;
    car->along = 280.0f; /* it is past */
    CHECK(!_pc_must_make_way(&world, slot));
}

static void test_caught(void)
{
    PC_VEC2 at, way;
    PC_TRAFFIC_CAR *second;
    int slot = 0;

    if (!begin(PC_EMERGENCY_CHASE)) {
        return;
    }
    traffic->cars[now->cars[0]].state = PC_TRAFFIC_STUCK;
    traffic->cars[now->cars[0]].state_steps = 0;
    _pc_step_chase(&world);
    CHECK(now->caught && now->caught_at == traffic->step);
    CHECK(_pc_is_halted(&world, now->cars[0]));
    CHECK(_pc_is_halted(&world, now->cars[1])); /* 85 px behind */
    CHECK(!_pc_is_rushing(&world, now->cars[1]));
    /* The second of the police, once it stands behind the first. */
    while (traffic->cars[slot].duty != PC_DUTY_NONE) {
        slot++;
    }
    slot = now->car_count > 2 ? now->cars[2] : slot;
    now->cars[2] = slot;
    now->car_count = 3;
    second = &traffic->cars[slot];
    second->duty = PC_DUTY_PURSUER;
    at[0] = 2.0f * traffic->cars[now->cars[1]].vehicle.collider.center[0] -
            traffic->cars[now->cars[0]].vehicle.collider.center[0];
    at[1] = 2.0f * traffic->cars[now->cars[1]].vehicle.collider.center[1] -
            traffic->cars[now->cars[0]].vehicle.collider.center[1];
    way[0] = 1.0f;
    way[1] = 0.0f;
    _pc_stand_vehicle(&second->vehicle, PC_FLEET_POLICE, at, way);
    second->stood = 0;
    CHECK(!_pc_is_halted(&world, slot));
    second->stood = 1;
    CHECK(_pc_is_halted(&world, slot));
    pc_get_track_point(&traffic->map, 0, 0.0f, at, way);
    at[0] += 5000.0f;
    _pc_stand_vehicle(&traffic->cars[now->cars[1]].vehicle, PC_FLEET_POLICE,
                      at, way);
    CHECK(!_pc_is_halted(&world, now->cars[1]));
    CHECK(!_pc_is_halted(&world, slot));
}

static void test_determinism(void)
{
    int i;

    world = start;
    world.events.next_step = 0;
    other = world;
    for (i = 0; i < 40 * SECOND; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        pc_step_world(&other, &(PC_INPUT){.controls = idle});
    }
    CHECK(memcmp(&world.traffic, &other.traffic, sizeof(world.traffic)) == 0);
    CHECK(memcmp(&world.events, &other.events, sizeof(world.events)) == 0);
}

/* A level without the line never has any. */
static void test_without(void)
{
    int i;

    world = start;
    _pc_init_events(&world, false);
    other = world;
    for (i = 0; i < 1000; i++) {
        world.traffic.step += 100;
        _pc_step_events(&world);
    }
    CHECK(memcmp(&world.events, &other.events, sizeof(world.events)) == 0);
    CHECK(count_on_duty() == 0);
}

/* Heard when it is near, and not when it has been given back. */
static void test_siren(void)
{
    static PC_SOUND_MIX mix;
    static PC_TRACKS tracks;
    const PC_SOUND_SLOT *slot = &mix.loops[PC_LOOP_SIREN];
    int i;

    if (!begin(PC_EMERGENCY_FIRE)) {
        return;
    }
    pc_init_tracks(&tracks);
    pc_init_sound_mix(&mix);
    world.view.position[0] =
        traffic->cars[now->cars[0]].vehicle.collider.center[0];
    world.view.position[1] =
        traffic->cars[now->cars[0]].vehicle.collider.center[1];
    traffic->cars[now->cars[0]].target_speed = 0.0f; /* something stands */
    for (i = 0; i < 2 * SECOND; i++) {
        pc_step_sound_mix(&mix, &world, &tracks, &idle);
    }
    CHECK(slot->sample == PC_SOUND_SIREN_FIRE && slot->gain > 1.0f);
    CHECK(mix.loops[PC_LOOP_SIREN + 1].sample == PC_SOUND_HORN_FIRE);
    CHECK(mix.loops[PC_LOOP_SIREN + 1].starts == 2);
    traffic->cars[now->cars[0]].duty = PC_DUTY_NONE;
    now->kind = PC_EMERGENCY_NONE;
    for (i = 0; i < 2 * SECOND; i++) {
        pc_step_sound_mix(&mix, &world, &tracks, &idle);
    }
    CLOSE(slot->gain, 0.0, 1e-3);
    CHECK(!mix.loops[PC_LOOP_SIREN + 1].on);
}

int main(void)
{
    load();
    test_start();
    test_brakes();
    test_meeting();
    test_run(PC_EMERGENCY_AMBULANCE);
    test_run(PC_EMERGENCY_FIRE);
    test_run(PC_EMERGENCY_CHASE);
    test_right_of_way();
    test_patience();
    test_pinned();
    test_stuck_holder();
    test_back_away();
    test_other_way();
    test_making_way();
    test_caught();
    test_determinism();
    test_without();
    test_siren();

    return report();
}
