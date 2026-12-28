/* The police after the player (#153), on the shipped level. */
#include <string.h>

#include "check.h"
#include "pc/ground.h"
#include "pc/timestep.h"
#include "pc/van.h"
#include "pc/world.h"
#include "read_level.h"

#include "people_internal.h"

#define SECOND 120 /* steps */

static const PC_CONTROLS idle;
static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world, start;

static PC_WANTED *const wanted = &world.events.wanted;
static PC_EMERGENCY *const now = &world.events.now;

static void load(void)
{
    char error[128] = "";

    CHECK(pc_parse_level(&level, read_level_text(PC_MAP_FILE), error,
                         sizeof(error)));
    level.people_count = 0; /* faster, and the others test them */
    CHECK(pc_build_road_network(&network, &level));
    pc_init_world(&start);
    CHECK(pc_apply_level(&start, &level, &network) == NULL);
    start.events.next_step = UINT32_MAX; /* no other event */
    start.delivery.money = 100;
}

static float get_away(int slot)
{
    const float *at = world.traffic.cars[slot].vehicle.collider.center;

    return hypotf(at[0] - world.view.position[0],
                  at[1] - world.view.position[1]);
}

static int count_police(void)
{
    int i, count = 0;

    for (i = 0; i < world.traffic.count; i++) {
        count += world.traffic.cars[i].kind == PC_FLEET_POLICE;
    }
    return count;
}

/* A contact of the player's with vehicle number i; severity in m/s. */
static void hit_one(int type, int i, float severity, float speed)
{
    const float angle = world.car.collider.angle / 57.29578f;
    PC_VEHICLE before = world.car;
    PC_HIT *h = &world.hits[0];

    memset(h, 0, sizeof(*h));
    h->a.type = type;
    h->a.index = (int16_t)i;
    h->b.type = PC_HIT_CAR;
    h->normal[0] = -cosf(angle); /* it is before him */
    h->normal[1] = -sinf(angle);
    h->severity[0] = h->severity[1] = severity;
    before.velocity[0] = speed * 9.0f / before.ppu;
    before.velocity[1] = 0.0f;
    world.hit_count = 1;
    world.touching = false;
    world.traffic.step++;
    _pc_note_offences(&world, &before);
    world.hit_count = 0;
}

static void hit(int i, float severity, float speed)
{
    hit_one(PC_HIT_PARKED, i, severity, speed);
}

static void test_offences(void)
{
    int i;

    world = start;
    hit(0, 5.0f, 10.0f);
    hit(1, 5.0f, 10.0f);
    CHECK(wanted->offence_count == 2 && !wanted->on);
    for (i = 0; i < 10 * SECOND; i++) { /* a long scrape */
        hit(1, 5.0f, 10.0f);
    }
    hit(2, 0.8f, 10.0f); /* a touch */
    hit(3, 5.0f, 0.0f);  /* it was the other who came */
    hit(4, 5.0f, -10.0f);
    CHECK(wanted->offence_count == 2 && !wanted->on);
    hit(5, 5.0f, 10.0f);
    CHECK(wanted->on && wanted->police == 1);
    hit(6, 5.0f, 10.0f);
    hit(7, 5.0f, 10.0f);
    CHECK(wanted->police == 1);
    hit(0, 5.0f, 10.0f); /* it was long ago */
    CHECK(wanted->police == 2);

    world = start; /* too far apart */
    hit(0, 5.0f, 10.0f);
    hit(1, 5.0f, 10.0f);
    world.traffic.step += 31 * SECOND;
    hit(2, 5.0f, 10.0f);
    CHECK(wanted->offence_count == 1 && !wanted->on);

    world = start; /* people, by him and by others */
    world.people.bump_count = 3;
    for (i = 0; i < 3; i++) {
        world.people.bumps[i].by.type = PC_HIT_TRAFFIC;
    }
    _pc_note_offences(&world, &world.car);
    CHECK(wanted->offence_count == 0);
    for (i = 0; i < 3; i++) {
        world.people.bumps[i].by.type = PC_HIT_CAR;
    }
    _pc_note_offences(&world, &world.car);
    CHECK(wanted->on);

    world = start; /* the police that rams him is no victim of his */
    wanted->on = true;
    world.traffic.cars[3].duty = PC_DUTY_PURSUER;
    hit_one(PC_HIT_TRAFFIC, 3, 5.0f, 10.0f);
    CHECK(wanted->offence_count == 0);
    hit_one(PC_HIT_TRAFFIC, 4, 5.0f, 10.0f);
    CHECK(wanted->offence_count == 1);

    world = start; /* a level without events */
    world.events.on = false;
    hit(0, 5.0f, 10.0f);
    CHECK(wanted->offence_count == 0);
}

/* The whole of it, with the solver: he drives into a parked vehicle. */
static void test_ram(void)
{
    const PC_CONTROLS full = {.throttle = 1.0f};
    const PC_VEC2 way = {1.0f, 0.0f};
    PC_VEC2 at;
    int i;

    world = start;
    CHECK(world.parked_count > 0);
    at[0] = world.car.collider.center[0] + 60.0f;
    at[1] = world.car.collider.center[1];
    pc_set_polygon_position(&world.parked[0].shape, at);
    at[0] -= 60.0f;
    _pc_stand_vehicle(&world.car, PC_PLAYER_KIND, at, way);
    world.car.velocity[0] = 90.0f / world.car.ppu;
    for (i = 0; i < SECOND; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = full});
    }
    CHECK(wanted->offence_count == 1 && !wanted->on);
}

static void call(void)
{
    static int from; /* others each time */
    int i;

    for (i = 0; i < PC_OFFENCES; i++) {
        hit(from++ % 6, 5.0f, 10.0f);
    }
    CHECK(wanted->on);
}

/* Puts him on a lane, standing or already moving along it. */
static void put_on_lane(int lane, float speed, PC_FLEET_KIND kind)
{
    PC_VEC2 at, way;

    pc_get_track_point(&world.traffic.map, lane,
                       world.traffic.map.tracks[lane].length / 2.0f, at, way);
    _pc_stand_vehicle(&world.car, kind, at, way);
    world.car.velocity[0] = speed / world.car.ppu;
    world.car_z = 0.0f;
    pc_init_camera(&world.view, &world.car);
}

/* Until it ends; nobody becomes police, or stops being it, in sight. */
static int run_chase(int most)
{
    static int kinds[PC_MAX_TRAFFIC];
    int i, k;

    for (i = 0; i < most && wanted->on; i++) {
        for (k = 0; k < world.traffic.count; k++) {
            kinds[k] = (int)world.traffic.cars[k].kind;
        }
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        for (k = 0; k < world.traffic.count; k++) {
            if (kinds[k] != (int)world.traffic.cars[k].kind) {
                CHECK(get_away(k) > 850.0f);
            }
        }
    }
    return i;
}

static void test_caught(void)
{
    const int lanes = start.traffic.map.lane_count;
    int lane, caught = 0, tried = 0, k;

    for (lane = 11; lane < lanes; lane += lanes / 12) {
        int steps;

        world = start;
        put_on_lane(lane, 0.0f, PC_PLAYER_KIND);
        world.delivery.money = tried % 2 == 0 ? 100 : 7;
        call();
        steps = run_chase(200 * SECOND);
        printf("lane %d: %s after %d s, state of the police %d\n", lane,
               wanted->end == PC_WANTED_CAUGHT ? "caught" : "not caught",
               steps / SECOND, (int)world.traffic.cars[now->cars[0]].state);
        CHECK(!wanted->on);
        if (wanted->end == PC_WANTED_CAUGHT) {
            caught++;
            CHECK(world.delivery.money == (tried % 2 == 0 ? 70 : 0));
            CHECK(wanted->fine == (tried % 2 == 0 ? 30 : 7));
        } else {
            CHECK(world.delivery.money == (tried % 2 == 0 ? 100 : 7));
        }
        tried++;
    }
    CHECK(caught * 4 >= tried * 3);
    /* He goes: the police drive on, and leave their looks out of sight. */
    put_on_lane(11, 0.0f, PC_PLAYER_KIND);
    for (k = 0; k < 60 * SECOND && now->kind != PC_EMERGENCY_NONE; k++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
    }
    CHECK(now->kind == PC_EMERGENCY_NONE && count_police() == 0);
    for (k = 0; k < world.traffic.count; k++) {
        CHECK(world.traffic.cars[k].kind == start.traffic.cars[k].kind);
        CHECK(world.traffic.cars[k].paint == start.traffic.cars[k].paint);
        CHECK(world.traffic.cars[k].duty == PC_DUTY_NONE);
    }
}

/* Follows the lanes, straight on where it can, at so many pixels/s. */
static PC_CONTROLS flee(int *track, float *along, float speed)
{
    const PC_TRAFFIC_MAP *map = &world.traffic.map;
    const float *at = world.car.collider.center;
    const float now_at = world.car.velocity[0] * world.car.ppu;
    PC_CONTROLS c = {.throttle = now_at < speed ? 1.0f : -0.3f};
    PC_VEC2 to, way;
    float turn;

    for (;;) {
        pc_get_track_point(map, *track, *along, to, way);
        if (hypotf(to[0] - at[0], to[1] - at[1]) > 45.0f + 0.2f * now_at) {
            break;
        }
        *along += 4.0f;
        if (*along >= map->tracks[*track].length) {
            const PC_TRACK *t = &map->tracks[*track];
            float best = -2.0f;
            int k, next = t->next;

            for (k = t->next; k < t->next + t->next_count; k++) {
                PC_VEC2 p, out;

                pc_get_track_point(map, k, map->tracks[k].length, p, out);
                if (out[0] * way[0] + out[1] * way[1] > best) {
                    best = out[0] * way[0] + out[1] * way[1];
                    next = k;
                }
            }
            *track = next;
            *along = 0.0f;
        }
    }
    turn = remainderf(atan2f(to[1] - at[1], to[0] - at[0]) -
                          world.car.collider.angle / 57.29578f,
                      6.2831853f);
    if (fabsf(turn) > 0.3f && now_at > 70.0f) {
        c.throttle = -0.6f;
    }
    c.steering = fminf(fmaxf(turn * 2.5f, -1.0f), 1.0f);
    return c;
}

/* True once one of the police has been within so many pixels of him. */
static bool wait_for_police(float reach, int most)
{
    int i;

    for (i = 0; i < most && wanted->on; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        if (now->kind == PC_EMERGENCY_PURSUIT &&
            get_away(now->cars[0]) < reach) {
            return true;
        }
    }
    return false;
}

static const PC_FLEET_KIND vans[] = {PC_FLEET_DELIVERY_A, PC_FLEET_DELIVERY_B,
                                     PC_FLEET_DELIVERY_C, PC_FLEET_DELIVERY_D};

/* Pixels in so many seconds at full throttle, from standing. */
static float race(const PC_HANDLING *h, PC_FLEET_KIND kind, int seconds)
{
    const PC_CONTROLS full = {.throttle = 1.0f};
    const PC_VEC2 at = {0.0f, 0.0f}, way = {1.0f, 0.0f};
    PC_VEHICLE v;
    int i;

    _pc_stand_vehicle(&v, kind, at, way);
    for (i = 0; i < seconds * SECOND; i++) {
        pc_drive_vehicle_on(&v, h, NULL, &full, PC_STEP_MS / 1000.0f);
    }
    return v.collider.center[0];
}

/* No delivery vehicle outruns them, and they hit it, but do not wreck it. */
static void test_hunt(void)
{
    PC_HANDLING police, his;
    int k, i, n;

    _pc_get_traffic_handling(&police, PC_FLEET_POLICE);
    _pc_tune_pursuit(&police);
    for (k = 0; k < 4; k++) {
        int track = 11, hits = 0, hard = 0, near = 0;
        float along;

        _pc_get_player_handling(&his, vans[k]);
        CHECK(race(&police, PC_FLEET_POLICE, 5) > race(&his, vans[k], 5));
        CHECK(race(&police, PC_FLEET_POLICE, 20) > race(&his, vans[k], 20));

        world = start;
        CHECK(pc_set_player_van(&world, vans[k]));
        put_on_lane(track, 0.0f, vans[k]);
        along = world.traffic.map.tracks[track].length / 2.0f;
        call();
        CHECK(wait_for_police(300.0f, 45 * SECOND)); /* and off he goes */
        for (i = 0; i < 60 * SECOND && wanted->on; i++) {
            const PC_CONTROLS c = flee(&track, &along, 130.0f);

            pc_step_world(&world, &(PC_INPUT){.controls = c});
            near += now->kind == PC_EMERGENCY_PURSUIT &&
                    get_away(now->cars[0]) < 150.0f;
            for (n = 0; n < world.hit_count; n++) {
                const PC_HIT *h = &world.hits[n];
                const bool b = h->b.type == PC_HIT_CAR;
                const PC_HIT_REF who = b ? h->a : h->b;

                if ((b || h->a.type == PC_HIT_CAR) &&
                    who.type == PC_HIT_TRAFFIC && who.index == now->cars[0]) {
                    hits++;
                    hard += h->severity[b] * pc_get_van(vans[k])->armour >=
                            6.0f; /* it costs a pizza */
                }
            }
        }
        printf("van %d: hit %d times, %d hard; near for %d of %d s\n",
               k, hits, hard, near / SECOND, i / SECOND);
        CHECK(hits > 0 && near > 5 * SECOND);
        CHECK(hard * 10 <= hits); /* he may be driven into a wall */
    }
}

static void test_escape(void)
{
    int far = 0, i;

    world = start;
    put_on_lane(11, 0.0f, PC_PLAYER_KIND);
    call();
    CHECK(wait_for_police(500.0f, 45 * SECOND));
    CHECK(get_away(now->cars[0]) > 90.0f);
    for (i = 0; i < world.traffic.map.lane_count; i++) { /* somewhere else */
        const PC_TRACK *t = &world.traffic.map.tracks[i];
        PC_VEC2 at, way;

        pc_get_track_point(&world.traffic.map, i, t->length / 2.0f, at, way);
        if (hypotf(at[0] - world.view.position[0],
                   at[1] - world.view.position[1]) > 4500.0f) {
            far = i;
            break;
        }
    }
    CHECK(far > 0);
    put_on_lane(far, 0.0f, PC_PLAYER_KIND);
    i = run_chase(60 * SECOND);
    CHECK(wanted->end == PC_WANTED_ESCAPED);
    CHECK(i >= 14 * SECOND && i <= 16 * SECOND);
    CHECK(world.delivery.money == 100);
}

/* A wreck beside him is no police: another comes, in this chase or the next. */
static void test_wreck(void)
{
    int next, i;

    for (next = 0; next < 2; next++) {
        int wreck;

        world = start;
        put_on_lane(11, 0.0f, PC_PLAYER_KIND);
        call();
        CHECK(wait_for_police(300.0f, 45 * SECOND));
        wreck = now->cars[0];
        world.traffic_damage[wreck].engine = 1.0f;
        if (next == 1) {
            wanted->on = false;
            pc_step_world(&world, &(PC_INPUT){.controls = idle});
            call();
        }
        for (i = 0; i < 45 * SECOND && now->car_count < 2; i++) {
            pc_step_world(&world, &(PC_INPUT){.controls = idle});
        }
        CHECK(now->car_count == 2 && now->cars[1] != wreck);
        CHECK(get_away(now->cars[1]) > 850.0f);
        run_chase(60 * SECOND);
        CHECK(wanted->end == PC_WANTED_CAUGHT);
    }
}

/* Out of the van, he is what they are after. */
static void test_on_foot(void)
{
    world = start;
    put_on_lane(88, 0.0f, PC_PLAYER_KIND);
    call();
    pc_get_out(&world);
    CHECK(pc_is_on_foot(&world));
    run_chase(100 * SECOND);
    CHECK(wanted->end == PC_WANTED_CAUGHT);
    CHECK(world.walker.person.state != PC_PERSON_FALLEN);
    /* Nor does what happens to the van count against him. */
    hit(0, 5.0f, 10.0f);
    CHECK(wanted->offence_count == 0);
}

/* Off the roads the police leave them too; behind a house he is hidden. */
static void test_off_road(void)
{
    const PC_TRAFFIC_MAP *map = &start.traffic.map;
    int lane, tried = 0, caught = 0;

    for (lane = 0; lane < map->lane_count && tried < 8; lane += 3) {
        const float length = map->tracks[lane].length;
        PC_VEC2 at, way, away;
        int i;

        world = start;
        pc_get_track_point(map, lane, length / 2.0f, at, way);
        away[0] = at[0] - way[1] * 180.0f;
        away[1] = at[1] + way[0] * 180.0f;
        for (i = 0; i <= 180; i += 60) { /* nothing on the way there */
            const PC_VEC2 there = {at[0] - way[1] * (float)i,
                                   at[1] + way[0] * (float)i};
            PC_HIT_REF ref;

            if (_pc_find_obstacles(&world, there, 30.0f, &ref, 1) > 0) {
                break;
            }
        }
        if (i <= 180 ||
            !_pc_is_place_open(&world, _PC_PLAYER, away, way, 70.0f) ||
            pc_get_height(&world.heights, away[0], away[1]) < 0.0f) {
            continue;
        }
        _pc_stand_vehicle(&world.car, PC_PLAYER_KIND, away, way);
        world.car_z = 0.0f;
        pc_init_camera(&world.view, &world.car);
        call();
        _pc_call_police(&world);
        if (world.events.wanted.off_lane < 100.0f) {
            continue;
        }
        tried++;
        i = run_chase(200 * SECOND);
        caught += wanted->end == PC_WANTED_CAUGHT;
        printf("off the road at %.0f, %.0f: %s after %d s\n", away[0], away[1],
               wanted->end == PC_WANTED_CAUGHT ? "caught" : "not caught",
               i / SECOND);
    }
    CHECK(tried > 0 && caught * 2 >= tried);
}

/* Any other event ends for the player's chase, and its looks come back. */
static void test_other_event(void)
{
    int i, k, on_duty = 0;

    world = start;
    world.events.next_step = 0;
    for (i = 0; i < 200 * SECOND && now->kind == PC_EMERGENCY_NONE; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
    }
    CHECK(now->kind != PC_EMERGENCY_NONE && now->kind != PC_EMERGENCY_PURSUIT);
    call();
    pc_step_world(&world, &(PC_INPUT){.controls = idle});
    for (i = 0; i < world.traffic.count; i++) {
        on_duty += world.traffic.cars[i].duty != PC_DUTY_NONE &&
                   world.traffic.cars[i].duty != PC_DUTY_PURSUER;
    }
    CHECK(on_duty == 0);
    for (i = 0; i < 60 * SECOND && now->kind != PC_EMERGENCY_PURSUIT; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
    }
    CHECK(now->kind == PC_EMERGENCY_PURSUIT && wanted->on);
    CHECK(count_police() == 1);
    for (k = 0; k < world.traffic.count; k++) {
        CHECK(k == now->cars[0] ||
              world.traffic.cars[k].kind == start.traffic.cars[k].kind);
    }
}

/*
 * He flees through the city, hitting what he meets: the same twice, two police
 * cars at last, and the traffic moves on afterwards.
 */
static void test_flight(void)
{
    static PC_TRAFFIC traffic;
    static PC_EVENTS events;
    const PC_VEC2 meadow = {-1488.0f, -3388.0f}, way = {1.0f, 0.0f};
    int run, i, most = 0, waiting = 0;

    for (run = 0; run < 2; run++) {
        float along;
        int track = 153;

        world = start;
        put_on_lane(track, 60.0f, PC_PLAYER_KIND);
        along = world.traffic.map.tracks[track].length / 2.0f;
        call();
        call();
        CHECK(wanted->on);
        for (i = 0; i < 90 * SECOND; i++) {
            const PC_CONTROLS c = flee(&track, &along, 130.0f);

            pc_step_world(&world, &(PC_INPUT){.controls = c});
            most = now->kind == PC_EMERGENCY_PURSUIT && now->car_count > most
                       ? now->car_count
                       : most;
            if (i == 30 * SECOND && run == 0) {
                traffic = world.traffic;
                events = world.events;
            } else if (i == 30 * SECOND) {
                CHECK(memcmp(&traffic, &world.traffic, sizeof(traffic)) == 0);
                CHECK(memcmp(&events, &world.events, sizeof(events)) == 0);
            }
        }
    }
    CHECK(most == 2);
    /* He leaves the road: in the van he would keep a queue waiting. */
    _pc_stand_vehicle(&world.car, PC_PLAYER_KIND, meadow, way);
    for (i = 0; i < 120 * SECOND; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
    }
    for (i = 0; i < world.traffic.count; i++) {
        waiting += world.traffic.cars[i].stood > 60 * SECOND;
    }
    printf("%d vehicles stand after the flight\n", waiting);
    CHECK(waiting <= 2);
}

int main(void)
{
    load();
    test_offences();
    test_ram();
    test_caught();
    test_escape();
    test_wreck();
    test_on_foot();
    test_off_road();
    test_other_event();
    test_hunt();
    test_flight();

    return report();
}
