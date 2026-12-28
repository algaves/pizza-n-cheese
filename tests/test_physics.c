/* CHECK instead of assert, so the tests also run in release builds. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "pc/world.h"
#include "pc/collision.h"
#include "pc/contact.h"
#include "pc/vehicle_body.h"
#include "pc/handling.h"
#include "pc/response.h"
#include "pc/timestep.h"

#include "golden.h"

#define COUNT(array) ((int)(sizeof(array) / sizeof((array)[0])))
#define CHECK(condition) check((condition), #condition, __LINE__)
#define CLOSE(a, b, tolerance) \
    check_close((a), (b), (tolerance), #a " ~ " #b, __LINE__)

static int failures = 0;

static void check(bool ok, const char *text, int line)
{
    if (!ok) {
        printf("line %d: failed: %s\n", line, text);
        failures++;
    }
}

static void check_close(double a, double b, double tolerance,
                        const char *text, int line)
{
    if (!(fabs(a - b) <= tolerance)) {
        printf("line %d: failed: %s (%.9g vs %.9g)\n", line, text, a, b);
        failures++;
    }
}

static PC_POLYGON rectangle(double w, double h, double x, double y,
                             double degrees)
{
    PC_POLYGON p;
    PC_VEC2 position;

    position[0] = (float)x;
    position[1] = (float)y;
    pc_init_rectangle_polygon(&p, (float)w, (float)h);
    pc_set_polygon_position(&p, position);
    pc_rotate_polygon(&p, (float)degrees, NULL);

    return p;
}

static void test_basic_collisions(void)
{
    const PC_POLYGON a = rectangle(10, 10, 0, 0, 0);
    const PC_POLYGON apart = rectangle(10, 10, 30, 0, 0);
    const PC_POLYGON overlap = rectangle(10, 10, 8, 0, 0);
    const PC_POLYGON inside = rectangle(2, 2, 1, 0, 0);
    PC_VEC2 mpv;

    CHECK(!pc_collide_polygons(&a, &apart, mpv));
    CHECK(pc_collide_polygons(&a, &overlap, mpv));
    CLOSE(mpv[0], -2.0, 1e-4);
    CLOSE(mpv[1], 0.0, 1e-4);
    CHECK(pc_collide_polygons(&a, &inside, mpv));
    CHECK(mpv[0] < 0.0f);
}

static void test_golden_collisions(void)
{
    int i;

    for (i = 0; i < COUNT(golden_collisions); i++) {
        const double *g = golden_collisions[i];
        const PC_POLYGON a = rectangle(g[0], g[1], g[2], g[3], g[4]);
        const PC_POLYGON b = rectangle(g[5], g[6], g[7], g[8], g[9]);
        PC_VEC2 mpv;

        CHECK(pc_collide_polygons(&a, &b, mpv) == (g[10] != 0));
        CLOSE(mpv[0], g[11], 1e-3);
        CLOSE(mpv[1], g[12], 1e-3);
    }
}

/* Same input script as gen_golden.py. */
static void test_golden_trace(void)
{
    static const int inputs[8][3] = {
        {1, 0, 0},  {1, 0, 1}, {1, 0, -1}, {0, 0, 0},
        {-1, 0, 1}, {1, 0, 1}, {1, 1, 1},  {0, 1, 0}
    };
    PC_POLYGON body, obstacle = rectangle(80, 80, 100, 0, 0);
    PC_VEHICLE car;
    int step;

    pc_init_rectangle_polygon(&body, 40.0f, 15.0f);
    pc_init_vehicle(&car, 1.2, 15.0, &body);

    for (step = 0; step < 960; step++) {
        const int *in = inputs[(step / 120) % 8];
        PC_VEC2 position, move;

        pc_process_vehicle(&car, PC_STEP_MS, in[0], in[1] != 0, in[2],
                            position);
        if (pc_collide_polygons(&car.collider, &obstacle, move)) {
            pc_push_vehicle(&car, &obstacle, move);
        }
        if (step % 60 == 59) {
            const double *g = golden_trace[step / 60];

            CLOSE(car.chassis.position[0], g[0], 0.02);
            CLOSE(car.chassis.position[1], g[1], 0.02);
            CLOSE(car.chassis.angle, g[2], 0.2);
            CLOSE(car.velocity[0], g[3], 1e-4);
            CLOSE(car.velocity[1], g[4], 1e-3);
            CLOSE(obstacle.center[0], g[5], 0.5);
            CLOSE(obstacle.center[1], g[6], 0.5);
        }
    }
}

static void test_zero_dt(void)
{
    PC_POLYGON body;
    PC_VEHICLE car;
    PC_VEC2 position;

    pc_init_rectangle_polygon(&body, 40.0f, 15.0f);
    pc_init_vehicle(&car, 1.2, 15.0, &body);
    pc_process_vehicle(&car, 0.0, 0, true, 0, position);
    pc_process_vehicle(&car, 0.0, 0, false, 0, position);
    CHECK(isfinite(car.motor.acceleration));
    CHECK(isfinite(car.chassis.position[0]));
}

static PC_VEHICLE new_car(void)
{
    PC_POLYGON body;
    PC_VEHICLE car;

    pc_init_rectangle_polygon(&body, 40.0f, 15.0f);
    pc_init_vehicle(&car, 1.2, 15.0, &body);

    return car;
}

static void drive(PC_VEHICLE *car, const PC_HANDLING *h, int throttle,
                  bool handbrake, int steering, double seconds)
{
    int steps = (int)(seconds * 120.0 + 0.5);

    while (steps-- > 0) {
        pc_drive_vehicle(car, h, throttle, handbrake, steering, 1.0f / 120.0f);
    }
}

static float speed_of(const PC_VEHICLE *car, const PC_HANDLING *h)
{
    return (float)hypot(car->velocity[0], car->velocity[1]) * car->ppu /
           h->pixels_per_meter; /* m/s */
}

static void test_handling(void)
{
    PC_HANDLING h;
    PC_VEHICLE car = new_car();
    PC_VEHICLE drifting, braking, coasting;
    float top, slip, grip_slip;
    double angle;

    pc_init_handling(&h);

    /* Nothing moves or breaks at rest. */
    drive(&car, &h, 0, false, 1, 1.0);
    CLOSE(speed_of(&car, &h), 0.0, 1e-6);
    CLOSE(car.chassis.angle, 0.0, 1e-6);

    /* Power and drag give a top speed. */
    car = new_car();
    drive(&car, &h, 1, false, 0, 2.0);
    CHECK(speed_of(&car, &h) > 6.0f && speed_of(&car, &h) < 12.0f);
    drive(&car, &h, 1, false, 0, 60.0);
    top = speed_of(&car, &h);
    drive(&car, &h, 1, false, 0, 5.0);
    CLOSE(speed_of(&car, &h), top, 0.1);
    CHECK(top > 30.0f && top < 45.0f);

    /* The wheel turns gradually, and less at high speed. */
    drive(&car, &h, 1, false, 1, 0.05);
    CLOSE(car.steering.direction, h.steer_rate * 0.05, 1e-3);
    drive(&car, &h, 1, false, 1, 1.0);
    CHECK(car.steering.direction < h.max_wheel_angle / 2.0f);
    CHECK(car.chassis.angle < 0.0); /* turned right */

    /* Cornering cannot exceed what the tires can give. */
    CHECK(fabs(car.angular_velocity) * speed_of(&car, &h) <
          h.friction * 9.81f * 1.1f);

    /* Braking takes a while, beats coasting, and stops before reversing. */
    car = new_car();
    drive(&car, &h, 1, false, 0, 4.0);
    braking = car;
    coasting = car;
    drive(&braking, &h, -1, false, 0, 0.5);
    drive(&coasting, &h, 0, false, 0, 0.5);
    CHECK(speed_of(&braking, &h) < speed_of(&coasting, &h) - 2.0f);
    CHECK(speed_of(&coasting, &h) < speed_of(&car, &h));
    CHECK(braking.velocity[0] > 0.0f);
    drive(&braking, &h, -1, false, 0, 8.0);
    CHECK(braking.velocity[0] < 0.0f);
    CHECK(speed_of(&braking, &h) < h.max_reverse_speed + 0.1f);

    /* Adding the handbrake never weakens the brakes. */
    car = new_car();
    drive(&car, &h, 1, false, 0, 4.0);
    braking = car;
    drive(&car, &h, -1, false, 0, 1.0);
    drive(&braking, &h, -1, true, 0, 1.0);
    CHECK(speed_of(&braking, &h) <= speed_of(&car, &h) + 0.01f);

    /* The handbrake breaks the rear loose. */
    car = new_car();
    drive(&car, &h, 1, false, 0, 4.0);
    drifting = car;
    drive(&car, &h, 1, false, 1, 0.8);
    drive(&drifting, &h, 1, true, 1, 0.8);
    grip_slip = (float)fabs(atan2(car.velocity[1], car.velocity[0]));
    slip = (float)fabs(atan2(drifting.velocity[1], drifting.velocity[0]));
    CHECK(slip > 2.0f * grip_slip);

    /* Reversing with the wheel to the right swings the other way. */
    car = new_car();
    drive(&car, &h, -1, false, 1, 2.0);
    angle = car.chassis.angle;
    CHECK(car.velocity[0] < 0.0f && angle > 0.0);
}

static void test_wall_contact(void)
{
    PC_VEHICLE car = new_car();
    PC_VEC2 move = {0.0f, -1.0f}; /* a wall below, on screen */

    /* Heading +x and sliding into the wall: only that part is lost. */
    car.velocity[0] = 10.0f;
    car.velocity[1] = 3.0f;
    pc_collide_vehicle_wall(&car, move, 0.2f);
    CLOSE(car.velocity[0], 9.9, 1e-4);
    CLOSE(car.velocity[1], -0.6, 1e-4);

    /* Moving away is left alone. */
    pc_collide_vehicle_wall(&car, move, 0.2f);
    CLOSE(car.velocity[1], -0.6, 1e-4);
}

/* A movable box slows the car without stopping it like a wall. */
static void test_shove(void)
{
    PC_VEHICLE car = new_car();
    PC_POLYGON box = rectangle(10, 10, 0, 0, 0);
    PC_VEC2 move = {-1.0f, 0.0f}; /* the box is ahead */
    int i;

    car.velocity[0] = 10.0f;
    for (i = 0; i < 12; i++) {
        pc_shove_vehicle(&car, &box, move);
    }
    CHECK(car.velocity[0] > 8.0f && car.velocity[0] < 10.0f);
    CLOSE(box.center[0], 12.0, 1e-4);
}

static void run_camera(PC_CAMERA *c, const PC_VEHICLE *car, int steps)
{
    while (steps-- > 0) {
        pc_update_camera(c, car, 1.0f / 120.0f);
    }
}

/* The rotation follows the direction of travel. */
static void test_camera_rotation(void)
{
    PC_VEHICLE car = new_car();
    PC_CAMERA c;

    pc_init_camera(&c, &car);
    CLOSE(c.angle, -90.0, 1e-4);

    /* Sliding at 45 degrees: the velocity points up, not the car. */
    car.velocity[0] = 5.0f;
    car.velocity[1] = 5.0f; /* toward +y on screen */
    run_camera(&c, &car, 1200);
    CLOSE(c.angle, -135.0, 0.01);

    /* Stopped, it holds still. */
    car.velocity[0] = 0.0f;
    car.velocity[1] = 0.0f;
    car.chassis.angle = 120.0;
    run_camera(&c, &car, 600);
    CLOSE(c.angle, -135.0, 0.01);

    /* Reversing follows the heading instead of turning around. */
    car = new_car();
    pc_init_camera(&c, &car);
    car.velocity[0] = -2.0f;
    run_camera(&c, &car, 600);
    CLOSE(c.angle, -90.0, 0.01);

    /* It eases into a turn and takes the short way past the wrap. */
    car = new_car();
    pc_init_camera(&c, &car);
    car.chassis.angle = -100.0;
    car.velocity[0] = 5.0f;
    run_camera(&c, &car, 1);
    CHECK(c.angle < -90.0f && c.angle > -90.5f);
    run_camera(&c, &car, 1200);
    CLOSE(c.angle, -190.0, 0.01);
}

static void test_camera(void)
{
    PC_VEHICLE car = new_car();
    PC_CAMERA c;
    int i;

    pc_init_camera(&c, &car);
    car.velocity[0] = 10.0f;
    car.chassis.angle = 90.0; /* heading up on screen: (0, -1) */
    for (i = 0; i < 1200; i++) {
        pc_update_camera(&c, &car, 1.0f / 120.0f);
    }

    /* Ahead of the car and zoomed out. */
    CLOSE(c.position[0], car.collider.center[0], 0.01);
    CLOSE(c.position[1],
          car.collider.center[1] - 10.0f * car.ppu * c.look_ahead, 0.01);
    CLOSE(c.zoom, c.zoom_fast, 0.01);

    /* It stays on the car instead of trailing it. */
    car.collider.center[0] += 100.0f;
    pc_update_camera(&c, &car, 1.0f / 120.0f);
    CLOSE(c.position[0], car.collider.center[0], 0.01);

    car.velocity[0] = 0.0f;
    for (i = 0; i < 1200; i++) {
        pc_update_camera(&c, &car, 1.0f / 120.0f);
    }
    CLOSE(c.zoom, c.zoom_still, 0.01);
}

/* The player's zoom multiplies the speed's, within limits. */
static void test_camera_zoom(void)
{
    PC_VEHICLE car = new_car();
    PC_CAMERA c;

    pc_init_camera(&c, &car);
    pc_zoom_camera(&c, 1.0f);
    CLOSE(c.zoom_factor, 1.15, 1e-4);
    pc_zoom_camera(&c, 100.0f);
    CLOSE(c.zoom_factor, 2.0, 1e-4);
    run_camera(&c, &car, 1200);
    CLOSE(c.zoom, 2.0f * c.zoom_still, 0.01);

    /* Fully zoomed in at top speed, the car stays near the center. */
    car.velocity[0] = 40.0f;
    run_camera(&c, &car, 1200);
    CHECK(fabsf(c.ahead) * c.zoom < 120.5f);

    pc_zoom_camera(&c, -100.0f);
    CLOSE(c.zoom_factor, 0.6, 1e-4);
}

/*
 * Through turns, a handbrake and reversing, the view never jerks and the car
 * stays horizontally centred.
 */
static void test_camera_smooth(void)
{
    static PC_WORLD w;
    PC_CONTROLS input = {.throttle = 1.0f};
    float angle, spin = 0.0f, x = 0.0f, y = 0.0f;
    float jerk = 0.0f, side = 0.0f, moved = 0.0f;
    int step, i;

    pc_init_world(&w);
    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
        w.bodies[i].shape.center[1] += 100000.0f; /* out of the way */
    }
    angle = w.players[0].view.angle;
    for (step = 0; step < 2400; step++) {
        const float *car = w.players[0].car.collider.center;
        float turn, c, s, sx, sy;

        input.steering = (float)((step / 200) % 3 - 1);
        input.handbrake = step % 600 > 540;
        input.throttle = step < 1500 ? 1.0f : -1.0f;
        pc_step_world(&w, &(PC_INPUT){.controls = input});
        turn = w.players[0].view.angle * 3.14159265f / 180.0f;
        c = cosf(turn);
        s = sinf(turn);
        sx = ((car[0] - w.players[0].view.position[0]) * c -
              (car[1] - w.players[0].view.position[1]) * s) *
             w.players[0].view.zoom;
        sy = ((car[0] - w.players[0].view.position[0]) * s +
              (car[1] - w.players[0].view.position[1]) * c) *
             w.players[0].view.zoom;
        side = fmaxf(side, fabsf(sx));
        if (step > 0) {
            moved = fmaxf(moved, hypotf(sx - x, sy - y));
            jerk = fmaxf(jerk, fabsf(w.players[0].view.angle - angle - spin));
        }
        spin = w.players[0].view.angle - angle;
        angle = w.players[0].view.angle;
        x = sx;
        y = sy;
    }
    CHECK(side < 0.5f);
    CHECK(moved < 2.0f);
    CHECK(jerk < 0.2f); /* degrees per step, per step */
}

/* The look ahead is ahead of the car, and each heading has its frame. */
static void test_camera_look_ahead(void)
{
    PC_VEHICLE car = new_car();
    PC_CAMERA c;

    pc_init_camera(&c, &car);
    pc_zoom_camera(&c, 100.0f);
    car.chassis.angle = -20.0;
    car.velocity[0] = 40.0f;
    run_camera(&c, &car, 2400);
    CLOSE(atan2f(c.position[1] - car.collider.center[1],
                 c.position[0] - car.collider.center[0]) *
              180.0f / 3.14159265f,
          20.0, 0.1);

    CHECK(pc_get_heading_frame(0.0f) == 0);
    CHECK(pc_get_heading_frame(90.0f) == 16);
    CHECK(pc_get_heading_frame(-90.0f) == 48);
    CHECK(pc_get_heading_frame(-2.0f) == 0);
    CHECK(pc_get_heading_frame(354.375f + 720.0f) == 63);
}

/* Slow, uneven frames, around 30 per second, still simulate in real time. */
static void test_slow_frames(void)
{
    PC_TIMESTEP timestep = {0.0};
    double elapsed = 0.0;
    int i, steps = 0;

    for (i = 0; i < 900; i++) {
        const double frame = 28.0 + (i * 7) % 18; /* 28 to 45 ms */

        elapsed += frame;
        steps += pc_advance_timestep(&timestep, frame);
    }
    CLOSE(steps, elapsed / PC_STEP_MS, 1.0);
}

/* The camera must keep the car on screen while driving. */
static void test_camera_keeps_car_visible(void)
{
    static PC_WORLD w;
    PC_CONTROLS input = {.throttle = 1};
    float worst = 0.0f;
    int step;

    pc_init_world(&w);
    for (step = 0; step < 1800; step++) {
        float distance;

        input.steering = (step / 300) % 3 - 1;
        input.handbrake = (step % 600) > 540;
        pc_step_world(&w, &(PC_INPUT){.controls = input});
        distance = (float)hypot(w.players[0].car.collider.center[0] -
                                    w.players[0].view.position[0],
                                w.players[0].car.collider.center[1] -
                                    w.players[0].view.position[1]) *
                   w.players[0].view.zoom;
        worst = distance > worst ? distance : worst;
    }
    CHECK(worst < 200.0f); /* the screen is 480 pixels tall */
}

static bool finite_body(const PC_BODY *b)
{
    return isfinite(b->shape.center[0]) && isfinite(b->shape.center[1]) &&
           isfinite(b->shape.angle) && isfinite(b->velocity[0]) &&
           isfinite(b->velocity[1]) && isfinite(b->angular_velocity);
}

static float random_axis(void)
{
    return (float)(rand() % 201 - 100) / 100.0f;
}

/* A minute of random driving: nothing blows up or sinks into anything. */
static void test_world_random_drive(void)
{
    static PC_WORLD w;
    PC_CONTROLS input = {.throttle = 0.0f};
    float worst = 0.0f, travelled = 0.0f;
    int step, i, car_hits = 0;

    srand(1);
    pc_init_world(&w);
    for (step = 0; step <= 7200; step++) {
        PC_BODY bodies[PC_WORLD_BODY_COUNT + 1];
        PC_CONTACT contacts[PC_MAX_CONTACTS];
        const float *car = w.players[0].car.collider.center;
        bool finite = true;
        int count;

        for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
            bodies[i] = w.bodies[i];
        }
        pc_load_vehicle_body(&bodies[PC_WORLD_BODY_COUNT], &w.players[0].car,
                             &w.players[0].handling);
        for (i = 0; i <= PC_WORLD_BODY_COUNT; i++) {
            finite = finite && finite_body(&bodies[i]);
        }
        CHECK(finite);
        if (!finite) {
            break;
        }
        count = pc_find_contacts(bodies, PC_WORLD_BODY_COUNT + 1, contacts,
                                 PC_MAX_CONTACTS);
        for (i = 0; i < count; i++) {
            const PC_CONTACT *c = &contacts[i];

            worst = fmaxf(worst, fmaxf(c->depth[0],
                                       c->count > 1 ? c->depth[1] : 0.0f));
            car_hits += c->b == PC_WORLD_BODY_COUNT;
        }

        if (step % 60 == 0) {
            input.throttle = fabsf(random_axis());
            input.steering = random_axis();
            input.handbrake = rand() % 10 == 0;
            /* Stay where the things are: head back when far from them. */
            if (hypotf(car[0], car[1]) > 250.0f) {
                const double angle =
                    w.players[0].car.collider.angle * 3.14159265 / 180.0;
                const double side = cos(angle) * -car[1] +
                                    sin(angle) * car[0];

                input.throttle = 0.4f;
                input.steering = side > 0.0 ? 1.0f : -1.0f;
            }
        }
        travelled = fmaxf(travelled, hypotf(car[0], car[1]));
        pc_step_world(&w, &(PC_INPUT){.controls = input});
    }
    printf("random drive: overlap %.2f px, %d car contacts, %.0f px away\n",
           worst, car_hits, travelled);
    CHECK(worst < 4.0f);
    CHECK(car_hits > 0);
    CHECK(travelled > 200.0f);
}

static void place_car(PC_WORLD *w, float x, float y)
{
    PC_VEC2 position = {x, y};

    w->players[0].car.chassis.position[0] = x / w->players[0].car.ppu;
    w->players[0].car.chassis.position[1] = y / w->players[0].car.ppu;
    pc_set_polygon_position(&w->players[0].car.collider, position);
}

static void test_world_boulder_shoves_parked_car(void)
{
    const PC_CONTROLS idle = {.throttle = 0.0f};
    static PC_WORLD w;
    int step;

    pc_init_world(&w);
    place_car(&w, 100.0f, 200.0f); /* in the boulder's way */
    for (step = 0; step < 360; step++) {
        pc_step_world(&w, &(PC_INPUT){.controls = idle});
    }
    CHECK(hypotf(w.players[0].car.collider.center[0] - 100.0f,
                 w.players[0].car.collider.center[1] - 200.0f) > 40.0f);
}

/* A kinematic body pushes a parked car out of its way and never moves. */
static void test_world_wall_pushes_car(void)
{
    const PC_CONTROLS idle = {.throttle = 0.0f};
    static PC_WORLD w;
    float worst = 0.0f;
    int step;

    pc_init_world(&w);
    { /* a spinning wall in the north east */
        PC_BODY *wall = &w.bodies[PC_WORLD_HEAVY_CRATE];
        PC_POLYGON shape;
        PC_VEC2 position = {560.0f, -560.0f};

        pc_init_rectangle_polygon(&shape, 240.0f, 240.0f);
        pc_set_polygon_position(&shape, position);
        pc_init_body(wall, PC_BODY_KINEMATIC, &shape, 0.0f);
        wall->angular_velocity = -0.436332313f;
    }
    place_car(&w, 560.0f, -420.0f); /* inside the circle the wall sweeps */
    for (step = 0; step < 1200; step++) {
        PC_BODY car;
        PC_CONTACT contact;

        pc_step_world(&w, &(PC_INPUT){.controls = idle});
        pc_load_vehicle_body(&car, &w.players[0].car, &w.players[0].handling);
        if (pc_collide_bodies(&w.bodies[PC_WORLD_HEAVY_CRATE], &car, &contact)) {
            worst = fmaxf(worst, contact.depth[0]);
        }
    }
    CHECK(worst < 4.0f);
    CHECK(hypotf(w.players[0].car.collider.center[0] - 560.0f,
                 w.players[0].car.collider.center[1] + 420.0f) > 20.0f);
    CLOSE(w.bodies[PC_WORLD_HEAVY_CRATE].shape.center[0], 560.0, 1e-2);
    CLOSE(w.bodies[PC_WORLD_HEAVY_CRATE].shape.center[1], -560.0, 1e-2);
}

/* Speed left 1 s after coasting at 10 m/s into a body. */
static float speed_after_hitting(int target)
{
    const PC_CONTROLS idle = {.throttle = 0.0f};
    static PC_WORLD w;
    PC_VEC2 position = {60.0f, 0.0f};
    int step;

    pc_init_world(&w);
    pc_set_polygon_position(&w.bodies[target].shape, position);
    w.players[0].car.velocity[0] =
        10.0f * w.players[0].handling.pixels_per_meter / w.players[0].car.ppu;
    for (step = 0; step < 120; step++) {
        pc_step_world(&w, &(PC_INPUT){.controls = idle});
    }
    CHECK(w.bodies[target].shape.center[0] != position[0]);

    return speed_of(&w.players[0].car, &w.players[0].handling);
}

static void test_world_heavy_things_hit_harder(void)
{
    const float cone = speed_after_hitting(PC_WORLD_CONE);
    const float crate = speed_after_hitting(PC_WORLD_HEAVY_CRATE);

    CHECK(cone > 8.0f);
    CHECK(crate < cone - 4.0f);
}

/* Analog throttle reaches the car unrounded, and copies share nothing. */
static void test_world_analog_and_copies(void)
{
    const PC_CONTROLS half = {.throttle = 0.3f};
    const PC_CONTROLS full = {.throttle = 1.0f};
    static PC_WORLD a, b;
    int step;

    pc_init_world(&a);
    b = a;
    CHECK(pc_get_world_map(&b).tiles == b.tiles);
    for (step = 0; step < 120; step++) {
        pc_step_world(&a, &(PC_INPUT){.controls = half});
        pc_step_world(&b, &(PC_INPUT){.controls = full});
    }
    CHECK(a.players[0].car.velocity[0] < 0.7f * b.players[0].car.velocity[0]);
}

/* Runs the scene at a given frame rate until it has simulated "steps". */
static void simulate(PC_WORLD *w, double fps, int steps)
{
    const PC_CONTROLS input = {.throttle = 1, .steering = 1};
    PC_TIMESTEP timestep = {0.0};
    int done = 0;

    pc_init_world(w);
    while (done < steps) {
        int pending = pc_advance_timestep(&timestep, 1000.0 / fps);

        while (pending-- > 0 && done < steps) {
            pc_step_world(w, &(PC_INPUT){.controls = input});
            done++;
        }
    }
}

static void test_frame_rate_independence(void)
{
    static const double rates[] = {30.0, 60.0, 144.0, 500.0};
    static PC_WORLD reference, w;
    PC_TIMESTEP timestep = {0.0};
    int i, steps = 0;

    simulate(&reference, 120.0, 600);
    for (i = 0; i < COUNT(rates); i++) {
        simulate(&w, rates[i], 600);
        CLOSE(w.players[0].car.chassis.position[0],
              reference.players[0].car.chassis.position[0], 0);
        CLOSE(w.players[0].car.chassis.position[1],
              reference.players[0].car.chassis.position[1], 0);
        CLOSE(w.players[0].car.chassis.angle,
              reference.players[0].car.chassis.angle, 0);
        CLOSE(w.bodies[PC_WORLD_BOULDER].shape.center[0],
              reference.bodies[PC_WORLD_BOULDER].shape.center[0], 0);
    }

    /* One second of frames is one second of physics. */
    for (i = 0; i < 30; i++) {
        steps += pc_advance_timestep(&timestep, 1000.0 / 30.0);
    }
    CHECK(steps == 120);
    CHECK(pc_advance_timestep(&timestep, 10000.0) == 30);
}

int main(void)
{
    test_basic_collisions();
    test_golden_collisions();
    test_golden_trace();
    test_zero_dt();
    test_handling();
    test_wall_contact();
    test_shove();
    test_camera();
    test_camera_rotation();
    test_camera_zoom();
    test_camera_smooth();
    test_camera_look_ahead();
    test_camera_keeps_car_visible();
    test_slow_frames();
    test_world_random_drive();
    test_world_boulder_shoves_parked_car();
    test_world_heavy_things_hit_harder();
    test_world_analog_and_copies();
    test_world_wall_pushes_car();
    test_frame_rate_independence();

    if (failures != 0) {
        printf("%d checks failed\n", failures);
        return EXIT_FAILURE;
    }
    puts("all checks passed");

    return EXIT_SUCCESS;
}
