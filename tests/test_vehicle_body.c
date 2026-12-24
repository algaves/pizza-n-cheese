/* The car as a rigid body: load, store and hits against other bodies. */
#include "check.h"

#include <string.h>

#include "pc/body.h"
#include "pc/contact.h"
#include "pc/handling.h"
#include "pc/vehicle.h"
#include "pc/vehicle_body.h"

#define DT (1.0f / 120.0f)
#define RADIANS (3.14159265358979323846 / 180.0)

/* Degrees to the right, as a body's angle. */
static const double headings[] = {0.0, 30.0, 90.0, 180.0, -135.0, 400.3};

static PC_HANDLING handling;

/* forward and right in pixels/s. The center of the car is at (x, y). */
static PC_VEHICLE make_car(double heading, float x, float y, float forward,
                           float right)
{
    PC_VEC2 position = {x, y};
    PC_POLYGON shape;
    PC_VEHICLE v;

    pc_init_rectangle_polygon(&shape, 40.0f, 15.0f);
    pc_init_vehicle(&v, 1.2, 15.0, &shape);
    v.chassis.angle = -heading;
    v.chassis.position[0] = x / v.ppu;
    v.chassis.position[1] = y / v.ppu;
    v.velocity[0] = forward / v.ppu;
    v.velocity[1] = right / v.ppu;
    pc_set_polygon_angle(&v.collider, (float)heading);
    pc_set_polygon_position(&v.collider, position);

    return v;
}

/* World direction of (forward, right) for a heading. */
static void turn(double heading, double forward, double right, PC_VEC2 out)
{
    const double c = cos(heading * RADIANS), s = sin(heading * RADIANS);

    out[0] = (float)(c * forward - s * right);
    out[1] = (float)(s * forward + c * right);
}

static void check_consistent(const PC_VEHICLE *v)
{
    CLOSE(v->collider.angle, -v->chassis.angle, 1e-4);
    CLOSE(v->collider.center[0], v->chassis.position[0] * v->ppu, 1e-3);
    CLOSE(v->collider.center[1], v->chassis.position[1] * v->ppu, 1e-3);
}

/* Solves the contacts of the car with one body. Returns how many. */
static int collide(PC_VEHICLE *v, PC_BODY *other)
{
    PC_CONTACT contacts[4];
    PC_BODY bodies[2], loaded;
    int count;

    pc_load_vehicle_body(&loaded, v, &handling);
    bodies[0] = loaded;
    bodies[1] = *other;
    count = pc_find_contacts(bodies, 2, contacts, 4);
    pc_solve_contacts(bodies, contacts, count, handling.pixels_per_meter);
    pc_store_vehicle_body(&bodies[0], &loaded, v, &handling);
    *other = bodies[1];

    return count;
}

static void test_load(void)
{
    int i;

    for (i = 0; i < COUNT(headings); i++) {
        PC_VEHICLE v = make_car(headings[i], 70.0f, -30.0f, 100.0f, 20.0f);
        PC_VEC2 expected;
        PC_BODY body;

        v.angular_velocity = 1.5;
        pc_load_vehicle_body(&body, &v, &handling);
        turn(headings[i], 100.0, 20.0, expected);

        CHECK(body.type == PC_BODY_DYNAMIC);
        CHECK(memcmp(&body.shape, &v.collider, sizeof body.shape) == 0);
        CLOSE(body.velocity[0], expected[0], 1e-3);
        CLOSE(body.velocity[1], expected[1], 1e-3);
        CLOSE(body.angular_velocity, 1.5, 0.0);
        CLOSE(body.mass, handling.mass, 0.0);
        CLOSE(body.inverse_mass * handling.mass, 1.0, 1e-6);
        CLOSE(body.inverse_inertia * handling.inertia *
                  handling.pixels_per_meter * handling.pixels_per_meter,
              1.0, 1e-6);
    }
}

static void test_unchanged(void)
{
    int i;

    for (i = 0; i < COUNT(headings); i++) {
        PC_VEHICLE v = make_car(headings[i] + 0.123456789012, 70.7f, -30.3f,
                                101.3f, 17.7f);
        PC_VEHICLE before;
        PC_BODY body;

        v.angular_velocity = 0.1234567890123;
        v.knock = 0.2f;
        memcpy(&before, &v, sizeof v);
        pc_load_vehicle_body(&body, &v, &handling);
        pc_store_vehicle_body(&body, &body, &v, &handling);
        CHECK(memcmp(&before, &v, sizeof v) == 0);
    }
}

/* What is stored must be what the next load returns. */
static void test_round_trip(void)
{
    int i;

    for (i = 0; i < COUNT(headings); i++) {
        PC_VEHICLE v = make_car(headings[i], 70.0f, -30.0f, 100.0f, 20.0f);
        const double angle = v.chassis.angle;
        PC_VEC2 offset = {3.0f, -5.0f};
        PC_BODY loaded, solved, again;

        pc_load_vehicle_body(&loaded, &v, &handling);
        solved = loaded;
        solved.velocity[0] -= 40.0f;
        solved.velocity[1] += 25.0f;
        solved.angular_velocity = -2.0f;
        pc_translate_polygon(&solved.shape, offset);
        pc_set_polygon_angle(&solved.shape, solved.shape.angle + 10.0f);

        pc_store_vehicle_body(&solved, &loaded, &v, &handling);
        CLOSE(v.chassis.angle, angle - 10.0, 1e-4);
        check_consistent(&v);

        pc_load_vehicle_body(&again, &v, &handling);
        CLOSE(again.velocity[0], solved.velocity[0], 1e-3);
        CLOSE(again.velocity[1], solved.velocity[1], 1e-3);
        CLOSE(again.angular_velocity, -2.0, 0.0);
        CLOSE(again.shape.angle, solved.shape.angle, 1e-3);
        CLOSE(again.shape.x[0], solved.shape.x[0], 1e-3);
        CLOSE(again.shape.y[0], solved.shape.y[0], 1e-3);
    }
}

/* Position, speed and size are (forward, right) relative to the car. */
typedef struct HIT {
    PC_VEC2 speed;  /* of the car */
    PC_VEC2 center; /* of the box */
    PC_VEC2 size;
    PC_VEC2 box_speed;
    int forward, right, yaw; /* sign of the change; 0 is not checked */
} HIT;

static void test_hits(void)
{
    static const HIT hits[] = {
        /* Left side, ahead of and behind the center of mass. */
        {{0, 0}, {12, -16.5f}, {10, 20}, {0, 100}, 0, 1, 1},
        {{0, 0}, {-12, -16.5f}, {10, 20}, {0, 100}, 0, 1, -1},
        /* Right side. */
        {{0, 0}, {12, 16.5f}, {10, 20}, {0, -100}, 0, -1, -1},
        {{0, 0}, {-12, 16.5f}, {10, 20}, {0, -100}, 0, -1, 1},
        /* Driving into a box with the right or the left corner. */
        {{100, 0}, {29, 10}, {20, 15}, {0, 0}, -1, 0, 1},
        {{100, 0}, {29, -10}, {20, 15}, {0, 0}, -1, 0, -1},
        /* Hit from behind at the right or the left corner. */
        {{0, 0}, {-29, 10}, {20, 15}, {100, 0}, 1, 0, -1},
        {{0, 0}, {-29, -10}, {20, 15}, {100, 0}, 1, 0, 1},
    };
    int i, j;

    for (i = 0; i < COUNT(hits); i++) {
        const HIT *hit = &hits[i];

        for (j = 0; j < COUNT(headings); j++) {
            PC_VEHICLE v = make_car(headings[j], 70.0f, -30.0f, hit->speed[0],
                                    hit->speed[1]);
            const double angle = v.chassis.angle;
            PC_POLYGON shape;
            PC_VEC2 center;
            PC_BODY box;

            pc_init_rectangle_polygon(&shape, hit->size[0], hit->size[1]);
            pc_init_body(&box, PC_BODY_DYNAMIC, &shape, 1000.0f);
            turn(headings[j], hit->center[0], hit->center[1], center);
            center[0] += 70.0f;
            center[1] += -30.0f;
            pc_set_polygon_angle(&box.shape, (float)headings[j]);
            pc_set_polygon_position(&box.shape, center);
            turn(headings[j], hit->box_speed[0], hit->box_speed[1],
                 box.velocity);

            CHECK(collide(&v, &box) == 1);
            if (hit->forward != 0) {
                CHECK((v.velocity[0] * v.ppu - hit->speed[0]) * hit->forward >
                      5.0f);
            }
            if (hit->right != 0) {
                CHECK((v.velocity[1] * v.ppu - hit->speed[1]) * hit->right >
                      5.0f);
            }
            CHECK(v.angular_velocity * hit->yaw > 0.1);
            CLOSE(v.knock, 0.5, 0.0);
            CHECK(v.chassis.angle == angle);
            check_consistent(&v);
        }
    }
}

static PC_BODY make_box_ahead(float gap, float mass)
{
    PC_VEC2 position = {20.0f + 10.0f + gap, 0.0f};
    PC_POLYGON shape;
    PC_BODY box;

    pc_init_rectangle_polygon(&shape, 20.0f, 20.0f);
    pc_set_polygon_position(&shape, position);
    pc_init_body(&box, PC_BODY_DYNAMIC, &shape, mass);

    return box;
}

static void test_heavier_takes_more_speed(void)
{
    static const float masses[] = {100.0f, 500.0f, 1500.0f, 3000.0f};
    float previous = 100.0f;
    int i;

    for (i = 0; i < COUNT(masses); i++) {
        PC_VEHICLE v = make_car(0.0, 0.0f, 0.0f, 100.0f, 0.0f);
        PC_BODY box = make_box_ahead(-1.0f, masses[i]);

        CHECK(collide(&v, &box) == 1);
        CHECK(v.velocity[0] * v.ppu < previous - 1.0f);
        previous = v.velocity[0] * v.ppu;
    }
}

/* Pixels a box moves in 2 s of full throttle, starting in contact. */
static float push(float mass)
{
    PC_VEHICLE v = make_car(0.0, 0.0f, 0.0f, 0.0f, 0.0f);
    PC_BODY box = make_box_ahead(0.0f, mass);
    const float start = box.shape.center[0];
    int i;

    for (i = 0; i < 240; i++) {
        pc_drive_vehicle(&v, &handling, 1, false, 0, DT);
        pc_step_body(&box, NULL, handling.pixels_per_meter, DT);
        collide(&v, &box);
    }
    check_consistent(&v);
    CLOSE(v.chassis.angle, 0.0, 1.0);

    return box.shape.center[0] - start;
}

static void test_push(void)
{
    const float light = push(500.0f);
    const float heavy = push(3000.0f);

    CHECK(light > 15.0f);
    CHECK(heavy >= 0.0f && heavy < 3.0f);
}

static void test_knock(void)
{
    PC_VEHICLE v = make_car(0.0, 0.0f, 0.0f, 0.0f, 0.0f);
    PC_BODY box = make_box_ahead(-2.0f, 1000.0f);
    PC_BODY loaded, solved;

    /* An overlap at rest only moves the car. */
    v.knock = 0.1f;
    CHECK(collide(&v, &box) == 1);
    CHECK(v.collider.center[0] < -0.1f);
    CHECK(v.velocity[0] == 0.0f && v.velocity[1] == 0.0f);
    CLOSE(v.knock, 0.1f, 0.0);
    check_consistent(&v);

    /* Spin counts as velocity. */
    pc_load_vehicle_body(&loaded, &v, &handling);
    solved = loaded;
    solved.angular_velocity = 1.0f;
    pc_store_vehicle_body(&solved, &loaded, &v, &handling);
    CLOSE(v.knock, 0.5, 0.0);
    CLOSE(v.angular_velocity, 1.0, 0.0);
}

int main(void)
{
    pc_init_handling(&handling);

    test_load();
    test_unchanged();
    test_round_trip();
    test_hits();
    test_heavier_takes_more_speed();
    test_push();
    test_knock();

    return report();
}
