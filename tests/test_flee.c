/* Nobody is run over: they run, leap or fall, and always get away. */
#include <string.h>

#include "check.h"
#include "pc/collision.h"
#include "pc/timestep.h"
#include "pc/world.h"

#include "people_internal.h"

#define SECOND 120 /* steps */

/* A street along x 1000 with a wall behind its east pavement, between two
 * others: pavements go from junction to junction. One person; no trees or
 * lamps. */
static const char text[] = "people 4 student\n" /* a third walk: one is there */
                           "prop fir 3000 3000\n"
                           "building 1090 -300 80 300\n"
                           "road 100 street\n1000 -1000\n1000 1000\nend\n"
                           "road 100 street\n400 -950\n1600 -950\nend\n"
                           "road 100 street\n400 600\n1600 600\nend\n";

static const PC_CONTROLS idle;
static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD ready, world;
static PC_PLAYER *const player = &world.players[0];

static void put_car(float x, float y, float heading, float speed)
{
    PC_VEHICLE *v = &player->car;
    PC_VEC2 at = {x, y};

    v->chassis.position[0] = x / v->ppu;
    v->chassis.position[1] = y / v->ppu;
    v->chassis.angle = -heading;
    pc_set_polygon_position(&v->collider, at);
    pc_set_polygon_angle(&v->collider, heading);
    v->velocity[0] = speed / v->ppu;
    v->velocity[1] = 0.0f;
    v->angular_velocity = 0.0;
}

static PC_PERSON *get_person(void)
{
    int i;

    for (i = 0; i < PC_MAX_PEOPLE; i++) {
        if (world.people.all[i].alive) {
            return &world.people.all[i];
        }
    }
    CHECK(!"somebody");

    return &world.people.all[0];
}

/* The person walking at the pavement's place nearest to a point. */
static PC_PERSON *start(float x, float y)
{
    PC_PERSON *p;
    PC_VEC2 way;

    world = ready;
    p = get_person();
    p->place[0] = x;
    p->place[1] = y;
    _pc_start_return(&world, p);
    pc_get_walk_point(&world.people.map, p->walk, p->along, p->place, way);
    p->before[0] = p->place[0];
    p->before[1] = p->place[1];
    p->wary = UINT16_MAX;
    _pc_set_person_state(&world, p, PC_PERSON_WALKING);

    return p;
}

static void load(void)
{
    char error[128] = "";

    CHECK(pc_parse_level(&level, text, error, sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
    pc_init_world(&world);
    CHECK(pc_apply_level(&world, &level, &network) == NULL);
    put_car(1000.0f, -500.0f, 90.0f, 0.0f);
    pc_init_camera(&player->view, &player->car);
    pc_step_world(&world, &(PC_INPUT){.controls = idle});
    CHECK(world.people.count == 1);
    ready = world;
}

/* An octagon just inside the person's circle, against every hull. */
static bool is_run_over(const PC_PERSON *p)
{
    const float r = pc_people[p->kind].radius - 0.05f, c = r * 0.70710678f;
    PC_VEC2 points[8] = {{r, 0}, {c, c}, {0, r}, {-c, c},
                         {-r, 0}, {-c, -c}, {0, -r}, {c, -c}};
    PC_VEC2 center = {0.0f, 0.0f}, at = {p->place[0], p->place[1]}, move;
    PC_POLYGON shape;
    int i;

    pc_init_polygon(&shape, points, 8, center);
    pc_set_polygon_position(&shape, at);
    if (pc_collide_polygons(&shape, &player->car.collider, move)) {
        return true;
    }
    for (i = 0; i < world.traffic.count; i++) {
        if (pc_collide_polygons(&shape, &world.traffic.cars[i].vehicle.collider,
                                move)) {
            return true;
        }
    }
    for (i = 0; i < world.parked_count; i++) {
        if (pc_collide_polygons(&shape, &world.parked[i].shape, move)) {
            return true;
        }
    }
    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
        if (pc_collide_polygons(&shape, &world.bodies[i].shape, move)) {
            return true;
        }
    }
    return false;
}

/* Full of will to run them down: steers after p, at speed or faster. */
static void hunt(const PC_PERSON *p, float speed)
{
    PC_VEHICLE *v = &player->car;
    const float bearing = atan2f(p->place[1] - v->collider.center[1],
                                 p->place[0] - v->collider.center[0]) *
                          _PC_DEGREES;
    const float left = remainderf(
        bearing - v->collider.angle + (speed < 0.0f ? 180.0f : 0.0f), 360.0f);
    PC_CONTROLS controls = {0};

    controls.throttle = speed < 0.0f ? -1.0f : 1.0f;
    controls.steering = fminf(fmaxf(left / 15.0f, -1.0f), 1.0f) *
                        controls.throttle;
    player->car_damage = (PC_DAMAGE){0}; /* a wreck would be towed away */
    if (fabsf(v->velocity[0]) * v->ppu < fabsf(speed)) {
        v->velocity[0] = speed / v->ppu;
    }
    pc_step_world(&world, &(PC_INPUT){.controls = controls});
}

/* With the car standing far off, p is walking again soon. */
static void check_recovery(const PC_PERSON *p)
{
    int i;

    put_car(p->place[0] - 300.0f, p->place[1] - 200.0f, 0.0f, 0.0f);
    for (i = 0; i < 20 * SECOND && p->state != PC_PERSON_WALKING &&
                p->state != PC_PERSON_WAITING;
         i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        CHECK(!is_run_over(p));
    }
    CHECK(i < 20 * SECOND);
}

/* At p from so far, along a heading; backwards if speed is negative. */
static void aim_car(const PC_PERSON *p, float away, float heading, float speed)
{
    put_car(p->place[0] - away * cosf(heading / _PC_DEGREES),
            p->place[1] - away * sinf(heading / _PC_DEGREES),
            heading + (speed < 0.0f ? 180.0f : 0.0f), speed);
}

static void test_hunted(void)
{
    static const float speeds[] = {8.0f,   30.0f,  100.0f, 250.0f,
                                   500.0f, -30.0f, -100.0f};
    int s, a, i, over = 0, falls = 0, towed = 0;

    for (s = 0; s < COUNT(speeds); s++) {
        for (a = 0; a < 8; a++) {
            const float heading = 45.0f * (float)a + 10.0f;
            const float away = fmaxf(fabsf(speeds[s]), 80.0f);
            PC_PERSON *p = start(1060.0f, -600.0f);

            aim_car(p, away, heading, speeds[s]);
            for (i = 0; i < 6 * SECOND; i++) {
                /* It missed: at them again, before they are left behind. */
                if (hypotf(p->place[0] - player->car.collider.center[0],
                           p->place[1] - player->car.collider.center[1]) >
                    away + 200.0f) {
                    aim_car(p, away, heading, speeds[s]);
                }
                hunt(p, speeds[s]);
                if (player->sunk) {
                    /*
                     * One crash into the wall was enough for the tow, which
                     * leaves everybody behind: again, from the other side.
                     */
                    towed++;
                    p = start(1060.0f, -600.0f);
                    aim_car(p, away, heading + 180.0f, speeds[s]);
                    continue;
                }
                over += is_run_over(p);
                falls += world.people.bump_count;
                CHECK(world.people.count == 1 && p->alive);
            }
            check_recovery(p);
        }
    }
    printf("hunted: %d steps run over, %d falls, %d tows\n", over, falls,
           towed);
    CHECK(over == 0);
    CHECK(towed <= 6); /* of 56 hunts: they are hunted, not towed */
}

/* A car that holds its way at 100 px/s from 150 px: p is clear of it. */
static void test_straight(void)
{
    int a, i;

    for (a = 0; a < 8; a++) {
        const float heading = 45.0f * (float)a;
        PC_PERSON *p = start(1060.0f, -600.0f);
        const float x = p->place[0], y = p->place[1];
        bool ran = false;

        for (i = 0; i < 3 * SECOND; i++) {
            const float at = -150.0f + 100.0f * (float)i / SECOND;

            put_car(x + at * cosf(heading / _PC_DEGREES),
                    y + at * sinf(heading / _PC_DEGREES), heading, 100.0f);
            pc_step_world(&world, &(PC_INPUT){.controls = idle});
            ran = ran || p->state == PC_PERSON_FLEEING;
            CHECK(world.people.bump_count == 0);
            CHECK(p->state != PC_PERSON_FALLEN);
            CHECK(!is_run_over(p));
        }
        CHECK(ran);
        check_recovery(p);
    }
}

/* One that is on it before anybody can move: the whole fall, and off. */
static void test_fall(void)
{
    static const int columns[] = {13, 14, 15, 12};
    PC_PERSON *p = start(1060.0f, -600.0f);
    int i, seen = 0;

    put_car(p->place[0] - 25.0f, p->place[1], 0.0f, 200.0f);
    pc_step_world(&world, &(PC_INPUT){.controls = idle});
    CHECK(p->state == PC_PERSON_FALLEN && p->move == PC_MOVE_TUMBLE);
    CHECK(world.people.bump_count == 1);
    CHECK(world.people.bumps[0].speed > 150.0f);
    CHECK(world.people.bumps[0].by.type == PC_HIT_CAR);
    put_car(p->place[0] - 200.0f, p->place[1], 0.0f, 0.0f);
    for (i = 0; i < 2 * SECOND && p->state != PC_PERSON_FLEEING; i++) {
        const int column = pc_get_person_frame(p).column;

        if (seen == 0 || columns[seen - 1] != column) {
            CHECK(seen < COUNT(columns) && column == columns[seen]);
            seen++;
        }
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
    }
    CHECK(seen == COUNT(columns));
    CHECK(p->state == PC_PERSON_FLEEING && p->move == PC_MOVE_RUN);
    for (i = 0; i < 8 * SECOND && p->state != PC_PERSON_WALKING; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
    }
    CHECK(p->state == PC_PERSON_WALKING);
}

/* Between the car and the building's wall, slowly and fast. */
static void test_pinned(void)
{
    static const float speeds[] = {10.0f, 60.0f, 200.0f};
    int s, i;

    for (s = 0; s < COUNT(speeds); s++) {
        PC_PERSON *p = start(1080.0f, -150.0f);
        PC_HIT_REF near;
        int inside = 0;

        put_car(p->place[0] - 60.0f, p->place[1], 0.0f, speeds[s]);
        for (i = 0; i < 5 * SECOND; i++) {
            hunt(p, speeds[s]);
            CHECK(!is_run_over(p));
            inside += _pc_find_obstacles(&world, p->place, 0.0f, &near, 1);
        }
        printf("pinned at %.0f px/s: %d steps in the wall, %d crowded\n",
               speeds[s], inside, world.crowded);
        check_recovery(p);
    }
}

/* What stands, or passes by, scares nobody. */
static void test_calm(void)
{
    PC_PERSON *p = start(1060.0f, -600.0f);
    const float x = p->place[0] - 45.0f;
    int i;

    for (i = 0; i < 4 * SECOND; i++) {
        put_car(x, -900.0f + 150.0f * (float)i / SECOND, 90.0f, 150.0f);
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        CHECK(p->state == PC_PERSON_WALKING || p->state == PC_PERSON_STANDING ||
              p->state == PC_PERSON_WAITING);
    }
}

/* A car left standing on their place: they go on elsewhere. */
static void test_covered(void)
{
    PC_PERSON *p = start(1060.0f, -600.0f);
    const float x = p->place[0], y = p->place[1];
    float farthest = 0.0f;
    int i;

    put_car(x, y, 90.0f, 0.0f);
    for (i = 0; i < 30 * SECOND; i++) {
        pc_step_world(&world, &(PC_INPUT){.controls = idle});
        CHECK(!is_run_over(p));
        farthest = fmaxf(farthest, hypotf(p->place[0] - x, p->place[1] - y));
    }
    CHECK(farthest > 60.0f);
}

/* Made wary between two crossings, they wait again: they do not just go. */
static void test_wary(void)
{
    const PC_WALK_MAP *map = &ready.people.map;
    PC_PERSON *p = start(1060.0f, -600.0f);
    PC_VEC2 way;

    CHECK(map->crossing_count > 0);
    p->walk = p->next = map->crossings[0].walk;
    p->way = 1;
    p->along = map->walks[p->walk].length;
    pc_get_walk_point(map, p->walk, p->along, p->place, way);
    _pc_set_person_state(&world, p, PC_PERSON_WARY);
    pc_step_world(&world, &(PC_INPUT){.controls = idle});
    CHECK(p->state == PC_PERSON_WAITING);
}

int main(void)
{
    load();
    test_straight();
    test_fall();
    test_pinned();
    test_calm();
    test_covered();
    test_wary();
    test_hunted();

    return report();
}
