/* Traffic that is hit, pushed or broken: it comes back, or is taken away. */
#include "check.h"
#include "pc/world.h"
#include "read_level.h"

#include <string.h>

#define SECOND 120 /* steps */

static const PC_CONTROLS idle;
static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world;

static PC_TRAFFIC *const traffic = &world.traffic;
static PC_TRAFFIC_CAR *const car = &world.traffic.cars[0];

static void read_file(void)
{
    char error[128];

    CHECK(pc_parse_level(&level, read_level_text(PC_LEVEL_FILE), error,
                         sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
}

static void start(int count)
{
    level.traffic_count = count;
    pc_init_world(&world);
    pc_apply_level(&world, &level, &network);
}

static float get_speed(const PC_TRAFFIC_CAR *c)
{
    return hypotf(c->vehicle.velocity[0], c->vehicle.velocity[1]) *
           c->vehicle.ppu;
}

static float get_view_distance(const PC_TRAFFIC_CAR *c)
{
    const float *at = c->vehicle.collider.center;

    return hypotf(at[0] - world.view.position[0],
                  at[1] - world.view.position[1]);
}

/* Until the first vehicle drives at speed, on a lane or on a turn. */
static bool find_moment(bool turn, float speed)
{
    int i;

    for (i = 0; i < 90 * SECOND; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        if ((car->route[0] >= traffic->map.lane_count) == turn &&
            car->along > 20.0f && get_speed(car) > speed) {
            return true;
        }
    }
    return false;
}

/* Steps until it drives again or gives up; -1 if neither, in 45 s. */
static int wait_for_return(void)
{
    int i;

    for (i = 1; i <= 45 * SECOND; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        if (car->state == PC_TRAFFIC_DRIVING ||
            car->state == PC_TRAFFIC_STUCK) {
            return i;
        }
        CHECK(car->held_count == 0);
    }
    return -1;
}

/*
 * Struck so that it leaves its lane with this velocity and spin. True if it
 * came back, and did not end between walls.
 */
static bool test_knock(bool turn, float forward, float right, float spin)
{
    PC_VEHICLE *v = &car->vehicle;
    int steps;

    start(1);
    CHECK(find_moment(turn, turn ? 35.0f : 80.0f));
    v->velocity[0] += forward / v->ppu;
    v->velocity[1] += right / v->ppu;
    v->angular_velocity += spin;
    v->knock = 0.5f;
    pc_step_world(&world, &(PC_INPUT){.controls = idle});
    CHECK(car->state == PC_TRAFFIC_KNOCKED);
    CHECK(car->held_count == 0);
    steps = wait_for_return();
    printf("knocked %.0f %.0f %.1f%s: %s in %.1f s\n", forward, right, spin,
           turn ? " on a turn" : "",
           car->state == PC_TRAFFIC_DRIVING ? "back" : "stuck",
           (float)steps / (float)SECOND);
    CHECK(steps > 0);

    return car->state == PC_TRAFFIC_DRIVING;
}

/* A push without a hit counts when it is off its track. */
static void test_push(void)
{
    PC_VEC2 aside;
    float angle;

    start(1);
    CHECK(find_moment(false, 80.0f));
    angle = car->vehicle.collider.angle / 57.29578f;
    aside[0] = -sinf(angle) * 14.0f;
    aside[1] = cosf(angle) * 14.0f;
    car->vehicle.chassis.position[0] += aside[0] / car->vehicle.ppu;
    car->vehicle.chassis.position[1] += aside[1] / car->vehicle.ppu;
    pc_translate_polygon(&car->vehicle.collider, aside);
    pc_step_world(&world, &(PC_INPUT){.controls = idle});
    pc_step_world(&world, &(PC_INPUT){.controls = idle});
    CHECK(car->state == PC_TRAFFIC_KNOCKED);
    CHECK(wait_for_return() > 0 && car->state == PC_TRAFFIC_DRIVING);
}

/* Broken down it stands where it is while the player may see it. */
static void test_breaking(void)
{
    PC_VEC2 at;
    int i;

    start(1);
    CHECK(find_moment(false, 80.0f));
    world.traffic_damage[0].engine = 1.0f;
    for (i = 0; i < 60 * SECOND; i++) {
        world.view.position[0] = car->vehicle.collider.center[0] + 850.0f;
        world.view.position[1] = car->vehicle.collider.center[1];
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        CHECK(car->state == PC_TRAFFIC_STUCK);
    }
    CHECK(get_speed(car) < 0.5f && world.traffic_damage[0].engine == 1.0f);

    /* Repaired it goes on. */
    pc_repair_world(&world);
    CHECK(wait_for_return() > 0 && car->state == PC_TRAFFIC_DRIVING);

    /* Out of sight it is taken away, as new. */
    world.traffic_damage[0].engine = 1.0f;
    at[0] = car->vehicle.collider.center[0];
    at[1] = car->vehicle.collider.center[1];
    for (i = 0; i < 60 * SECOND; i++) {
        world.view.position[0] = at[0] + (at[0] > 0.0f ? -950.0f : 950.0f);
        world.view.position[1] = at[1];
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        if (car->state == PC_TRAFFIC_DRIVING) {
            break;
        }
    }
    CHECK(i < 60 * SECOND);
    CHECK(world.traffic_damage[0].engine == 0.0f);
    CHECK(car->route[0] < traffic->map.lane_count);
}

/* Puts a vehicle where a track is at a distance along, turned from it. */
static void put(PC_TRAFFIC_CAR *c, int track, float along, float turned)
{
    PC_VEHICLE *v = &c->vehicle;
    PC_VEC2 at, way;

    pc_get_track_point(&traffic->map, track, along, at, way);
    v->chassis.position[0] = at[0] / v->ppu;
    v->chassis.position[1] = at[1] / v->ppu;
    v->chassis.angle = -atan2f(way[1], way[0]) * 57.29578f - turned;
    v->velocity[0] = v->velocity[1] = 0.0f;
    pc_set_polygon_position(&v->collider, at);
    pc_set_polygon_angle(&v->collider, (float)-v->chassis.angle);
}

/*
 * Broken down across a junction, in the player's sight and with its route
 * still on a lane: those it is in the way of wait at their lines, and the
 * others go on passing.
 */
static void test_wreck(void)
{
    static int standing[PC_MAX_TRAFFIC];
    const PC_TRAFFIC_MAP *map = &traffic->map;
    int i, k, junction = -1, wreck = -1, passed = 0, longest = 0;

    start(40);
    /* A straight way over a junction with lights and many turns. */
    for (i = map->lane_count; i < map->track_count; i++) {
        const PC_TRACK *t = &map->tracks[i];

        if (wreck < 0 && map->junctions[t->junction].controller >= 0 &&
            map->junctions[t->junction].turns >= 20 && t->length > 100.0f) {
            wreck = i;
            junction = t->junction;
        }
    }
    CHECK(wreck >= 0);
    put(car, wreck, map->tracks[wreck].length * 0.5f, 90.0f);
    car->route[0] = (uint16_t)map->tracks[wreck].from;
    car->along = map->tracks[car->route[0]].length - 1.0f;
    world.traffic_damage[0].engine = 1.0f;
    for (i = 0; i < 180 * SECOND; i++) {
        uint16_t before[PC_MAX_TRAFFIC];

        for (k = 0; k < traffic->count; k++) {
            before[k] = traffic->cars[k].route[0];
        }
        world.view.position[0] = map->junctions[junction].center[0];
        world.view.position[1] = map->junctions[junction].center[1];
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        for (k = 1; k < traffic->count; k++) {
            const PC_TRAFFIC_CAR *c = &traffic->cars[k];
            const PC_TRACK *t = &map->tracks[c->route[0]];
            const bool on = t->turn >= 0 && t->junction == junction;

            standing[k] = on && get_speed(c) < 3.0f ? standing[k] + 1 : 0;
            longest = standing[k] > longest ? standing[k] : longest;
            passed += !on && map->tracks[before[k]].turn >= 0 &&
                      map->tracks[before[k]].junction == junction;
        }
    }
    printf("wreck: %d passed it, at most %.1f s standing on a turn\n", passed,
           (float)longest / (float)SECOND);
    CHECK(car->state == PC_TRAFFIC_STUCK);
    CHECK(passed > 5);
    CHECK(longest < 10 * SECOND);
}

/* The player's pedals and wheel to run into the nearest vehicle. */
static void chase(PC_CONTROLS *drive, int step)
{
    const PC_POLYGON *own = &world.car.collider;
    float nearest = 1e6f, bearing = 0.0f;
    int k;

    for (k = 0; k < traffic->count; k++) {
        const float *at = traffic->cars[k].vehicle.collider.center;
        const float dx = at[0] - own->center[0], dy = at[1] - own->center[1];
        const float angle = atan2f(dy, dx) - own->angle / 57.29578f;

        if (traffic->cars[k].state == PC_TRAFFIC_DRIVING &&
            hypotf(dx, dy) < nearest) {
            nearest = hypotf(dx, dy);
            bearing = remainderf(angle, 6.2831853f);
        }
    }
    drive->steering = fminf(fmaxf(bearing * 2.0f, -1.0f), 1.0f);
    drive->throttle = 1.0f;
    if (step / SECOND % 6 == 5) { /* out of any corner */
        drive->throttle = -1.0f;
        drive->steering = -drive->steering;
    }
}

/* Broken down on the sidewalk beside its lane, it stops nobody there. */
static void test_beside(bool at_line)
{
    const PC_TRAFFIC_MAP *map = &traffic->map;
    const float aside = 36.0f;
    PC_VEC2 at, way;
    int i, k, lane = 0, passed = 0;

    start(40);
    world.props.count = 0; /* a tree could be where it is put */
    pc_index_world(&world);
    while (map->tracks[lane].lane != 0 || map->tracks[lane].length < 800.0f) {
        lane++; /* the ring's, where many pass */
    }
    car->route[0] = (uint16_t)lane;
    car->along = at_line ? map->tracks[lane].length - 22.0f : 45.0f;
    put(car, lane, car->along, 0.0f);
    pc_get_track_point(map, lane, car->along, at, way);
    at[0] -= way[1] * aside;
    at[1] += way[0] * aside;
    car->vehicle.chassis.position[0] = at[0] / car->vehicle.ppu;
    car->vehicle.chassis.position[1] = at[1] / car->vehicle.ppu;
    pc_set_polygon_position(&car->vehicle.collider, at);
    world.traffic_damage[0].engine = 1.0f;
    for (i = 0; i < 180 * SECOND; i++) {
        uint16_t before[PC_MAX_TRAFFIC];

        for (k = 0; k < traffic->count; k++) {
            before[k] = traffic->cars[k].route[0];
        }
        world.view.position[0] = at[0];
        world.view.position[1] = at[1];
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        for (k = 1; k < traffic->count; k++) {
            const int now = traffic->cars[k].route[0];

            passed += at_line ? before[k] == lane && now != lane
                              : before[k] != lane && now == lane;
        }
    }
    printf("beside the %s: %d passed\n", at_line ? "line" : "exit", passed);
    CHECK(car->state == PC_TRAFFIC_STUCK && car->route[0] == lane);
    CHECK(passed >= 4);
}

/* Where a vehicle on track b meets one at (at, way) nose to nose; or -1. */
static float find_facing(const PC_VEC2 at, const PC_VEC2 way, int b)
{
    float along;

    for (along = 20.0f; along < traffic->map.tracks[b].length - 20.0f;
         along += 6.0f) {
        PC_VEC2 there, back;
        float dx, dy, away;

        pc_get_track_point(&traffic->map, b, along, there, back);
        dx = there[0] - at[0];
        dy = there[1] - at[1];
        away = hypotf(dx, dy);
        if (away > 43.0f && away < 50.0f &&
            dx * way[0] + dy * way[1] > 0.9f * away &&
            way[0] * back[0] + way[1] * back[1] < -0.7f) {
            return along;
        }
    }
    return -1.0f;
}

/* Two that a hit left nose to nose on a junction do not stay there. */
static void test_facing(int first, int second)
{
    PC_TRAFFIC_CAR *other = &traffic->cars[1];
    float along, meeting = -1.0f;
    PC_VEC2 at, way;
    int i, still = 0;

    start(2);
    for (along = 20.0f; meeting < 0.0f; along += 6.0f) {
        CHECK(along < traffic->map.tracks[first].length);
        if (failures > 0) {
            return;
        }
        pc_get_track_point(&traffic->map, first, along, at, way);
        meeting = find_facing(at, way, second);
    }
    put(car, first, along - 6.0f, 0.0f);
    put(other, second, meeting, 0.0f);
    car->route[0] = (uint16_t)first;
    car->along = along - 6.0f;
    other->route[0] = (uint16_t)second;
    other->along = meeting;
    car->state = other->state = PC_TRAFFIC_KNOCKED;
    for (i = 0; i < 90 * SECOND; i++) {
        world.view.position[0] = at[0];
        world.view.position[1] = at[1];
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        still = car->still > still ? car->still : still;
        still = other->still > still ? other->still : still;
    }
    printf("facing on %d and %d: at most %d s standing\n", first, second,
           still / SECOND);
    CHECK(still < 40 * SECOND);
}

/* How many get anywhere in 90 s, with the player still. */
static int count_moving(void)
{
    static float moved[PC_MAX_TRAFFIC];
    int i, k, count = 0;

    for (i = 0; i < 90 * SECOND; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        for (k = 0; k < traffic->count; k++) {
            moved[k] += get_speed(&traffic->cars[k]) / (float)SECOND;
        }
    }
    for (k = 0; k < traffic->count; k++) {
        count += moved[k] > 200.0f;
    }
    return count;
}

/*
 * As at a corner of the shipped level: a fire engine that turned too far has a
 * wall askew a few pixels before it, and one that waits behind it at its tail.
 */
static void test_wedged(void)
{
    const PC_TRAFFIC_MAP *map = &traffic->map;
    PC_POLYGON *wall = &world.buildings[0].shape;
    PC_TRAFFIC_CAR *behind = &traffic->cars[1];
    PC_VEC2 at, way;
    float angle;
    int i, lane = 0;

    start(2);
    world.props.count = 0;
    while (map->tracks[lane].lane != 0 || map->tracks[lane].length < 800.0f) {
        lane++;
    }
    car->kind = PC_FLEET_FIRE_ENGINE;
    pc_init_rectangle_polygon(&car->vehicle.collider,
                              pc_fleet[car->kind].length,
                              pc_fleet[car->kind].width);
    put(car, lane, 400.0f, 67.0f);
    car->route[0] = (uint16_t)lane;
    car->along = 400.0f;
    pc_init_rectangle_polygon(wall, 110.0f, 110.0f);
    pc_get_track_point(map, lane, 400.0f, at, way);
    at[0] -= way[1] * 7.5f;
    at[1] += way[0] * 7.5f;
    car->vehicle.chassis.position[0] = at[0] / car->vehicle.ppu;
    car->vehicle.chassis.position[1] = at[1] / car->vehicle.ppu;
    pc_set_polygon_position(&car->vehicle.collider, at);
    angle = car->vehicle.collider.angle;
    at[0] += 94.0f * cosf(angle / 57.29578f) - 29.0f * sinf(angle / 57.29578f);
    at[1] += 94.0f * sinf(angle / 57.29578f) + 29.0f * cosf(angle / 57.29578f);
    pc_set_polygon_position(wall, at);
    pc_set_polygon_angle(wall, angle + 24.0f);
    world.building_count = 1;
    pc_index_world(&world);
    put(behind, lane, 361.0f, -15.0f);
    behind->route[0] = (uint16_t)lane;
    behind->along = 361.0f;
    for (i = 0; i < 20 * SECOND && (i < 2 || car->state != PC_TRAFFIC_DRIVING);
         i++) {
        /* In sight, or whoever is stuck is taken away. */
        world.view.position[0] = car->vehicle.collider.center[0];
        world.view.position[1] = car->vehicle.collider.center[1];
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
    }
    printf("wedged at a wall: %s in %.1f s\n",
           car->state == PC_TRAFFIC_DRIVING ? "back" : "not back",
           (float)i / (float)SECOND);
    CHECK(car->state == PC_TRAFFIC_DRIVING);
}

/* The player hunts them: they recover, and nobody sees one appear. */
static void test_rampage(void)
{
    int i, k, hits = 0, jumps = 0, driving = 0, moving;
    PC_CONTROLS drive = idle;

    start(40);
    for (i = 0; i < 180 * SECOND; i++) {
        PC_VEC2 before[PC_MAX_TRAFFIC];

        for (k = 0; k < traffic->count; k++) {
            before[k][0] = traffic->cars[k].vehicle.collider.center[0];
            before[k][1] = traffic->cars[k].vehicle.collider.center[1];
        }
        chase(&drive, i);
        /* With his health gone he would be towed away from them. */
        memset(world.car_damage.zones, 0, sizeof(world.car_damage.zones));
        pc_step_world(&world, &(PC_INPUT){.controls = drive});
        for (k = 0; k < world.hit_count; k++) {
            const PC_HIT_REF *a = &world.hits[k].a, *b = &world.hits[k].b;
            const PC_HIT_REF *struck = a->type == PC_HIT_TRAFFIC ? a : b;

            if (struck->type == PC_HIT_TRAFFIC) {
                hits++;
                /* Half of them do not survive it. */
                if (struck->index % 2 == 0) {
                    world.traffic_damage[struck->index].engine = 1.0f;
                }
            }
        }
        for (k = 0; k < traffic->count; k++) {
            const PC_TRAFFIC_CAR *c = &traffic->cars[k];
            const float dx = c->vehicle.collider.center[0] - before[k][0];
            const float dy = c->vehicle.collider.center[1] - before[k][1];

            CHECK(isfinite(dx) && isfinite(dy));
            CHECK(c->state == PC_TRAFFIC_DRIVING || c->held_count == 0);
            if (hypotf(dx, dy) > 20.0f) {
                jumps++;
                CHECK(get_view_distance(c) > 890.0f);
                CHECK(hypotf(before[k][0] - world.view.position[0],
                             before[k][1] - world.view.position[1]) > 890.0f);
            }
        }
    }
    moving = count_moving();
    for (k = 0; k < traffic->count; k++) {
        driving += traffic->cars[k].state == PC_TRAFFIC_DRIVING;
    }
    /* Once he is gone the wrecks he stayed beside are taken away. */
    for (i = 0; i < 60 * SECOND; i++) {
        PC_VEC2 before[PC_MAX_TRAFFIC];

        for (k = 0; k < traffic->count; k++) {
            before[k][0] = traffic->cars[k].vehicle.collider.center[0];
            before[k][1] = traffic->cars[k].vehicle.collider.center[1];
        }
        world.view.position[0] = 2100.0f; /* lanes within 1600 px of it */
        world.view.position[1] = 0.0f;
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        for (k = 0; k < traffic->count; k++) {
            const float *at = traffic->cars[k].vehicle.collider.center;

            jumps += hypotf(at[0] - before[k][0], at[1] - before[k][1]) > 20.0f;
        }
    }
    for (k = 0; k < traffic->count; k++) {
        CHECK(traffic->cars[k].state != PC_TRAFFIC_STUCK);
    }
    printf("rampage: %d hits, %d relocated, %d of %d driving, %d flowed\n",
           hits, jumps, driving, traffic->count, moving);
    CHECK(hits > 5 && jumps > 0);
    CHECK(driving >= traffic->count * 2 / 3);
    /* The rest queue behind the wrecks that he stays beside. */
    CHECK(moving >= traffic->count / 2);
}

int main(void)
{
    int back = 0;

    read_file();
    back += test_knock(false, -60.0f, 0.0f, 0.0f);
    back += test_knock(false, 40.0f, 0.0f, 0.5f);
    back += test_knock(false, 0.0f, 100.0f, 2.0f);
    back += test_knock(false, 0.0f, -100.0f, -2.0f);
    back += test_knock(false, -100.0f, 60.0f, 6.0f);
    back += test_knock(false, 100.0f, -60.0f, -5.0f);
    back += test_knock(true, 0.0f, 80.0f, 2.0f);
    back += test_knock(true, 0.0f, -80.0f, -3.0f);
    back += test_knock(true, 60.0f, 0.0f, 4.0f);
    CHECK(back >= 8);
    test_push();
    test_breaking();
    test_wreck();
    test_beside(true);
    test_beside(false);
    /* Turns of the shipped level whose vehicles would wait for each other. */
    test_facing(154, 203);
    test_facing(156, 162);
    test_facing(167, 290);
    test_wedged();
    test_rampage();

    return report();
}
