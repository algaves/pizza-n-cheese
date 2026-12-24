#include "pc/body.h"
#include "pc/terrain.h"

#include "check.h"

#define PPM 20.0f
#define DT (1.0f / 120.0f)
#define RAD (3.14159265358979f / 180.0f)

static const PC_TERRAIN road = {1.0f, 1.0f, 0.0f, 0.0f, 0.6f, 0.0f};

/* A 40 x 20 px, 10 kg box centered on (x, y). */
static PC_BODY make_box(PC_BODY_TYPE type, float mass, float x, float y)
{
    PC_POLYGON shape;
    PC_BODY body;
    PC_VEC2 position;

    position[0] = x;
    position[1] = y;
    pc_init_rectangle_polygon(&shape, 40.0f, 20.0f);
    pc_set_polygon_position(&shape, position);
    pc_init_body(&body, type, &shape, mass);

    return body;
}

static void run(PC_BODY *body, const PC_TERRAIN *ground, int steps)
{
    int i;

    for (i = 0; i < steps; i++) {
        pc_step_body(body, ground, PPM, DT);
    }
}

static float edge(const PC_BODY *body, int i)
{
    const int j = (i + 1) % body->shape.count;

    return hypotf(body->shape.x[j] - body->shape.x[i],
                  body->shape.y[j] - body->shape.y[i]);
}

static void test_init(void)
{
    PC_BODY body = make_box(PC_BODY_DYNAMIC, 10.0f, 0.0f, 0.0f);

    CLOSE(body.inverse_mass, 0.1, 1e-7);
    CLOSE(1.0 / body.inverse_inertia, 10.0 * (1600 + 400) / 12.0, 1e-2);
    CHECK(body.velocity[0] == 0.0f && body.velocity[1] == 0.0f);
    CHECK(body.force[0] == 0.0f && body.force[1] == 0.0f);
    CHECK(body.angular_velocity == 0.0f);
    CHECK(body.restitution == 0.2f && body.friction == 0.5f);
    CHECK(body.ground_friction == 1.0f);

    body = make_box(PC_BODY_STATIC, 10.0f, 0.0f, 0.0f);
    CHECK(body.inverse_mass == 0.0f && body.inverse_inertia == 0.0f);
    body = make_box(PC_BODY_KINEMATIC, 10.0f, 0.0f, 0.0f);
    CHECK(body.inverse_mass == 0.0f && body.inverse_inertia == 0.0f);
    body = make_box(PC_BODY_DYNAMIC, 0.0f, 0.0f, 0.0f);
    CHECK(body.inverse_mass == 0.0f && body.inverse_inertia == 0.0f);

    /* A massless dynamic body still moves, without producing NaN. */
    body.velocity[0] = 100.0f;
    body.angular_velocity = 1.0f;
    run(&body, NULL, 10);
    CHECK(isfinite(body.velocity[0]) && isfinite(body.angular_velocity));
    CHECK(isfinite(body.shape.x[0]) && isfinite(body.shape.center[0]));
}

static void test_sliding(const PC_TERRAIN *ground)
{
    PC_BODY body = make_box(PC_BODY_DYNAMIC, 10.0f, 0.0f, 0.0f);
    const float vx = 180.0f, vy = -240.0f; /* 300 px/s */
    const double distance = 300.0 * 300.0 / (2.0 * 0.6 * 0.5 * 9.81 * PPM);
    bool reversed = false;
    int i;

    body.ground_friction = 0.5f;
    body.velocity[0] = vx;
    body.velocity[1] = vy;
    for (i = 0; i < 1200; i++) {
        pc_step_body(&body, ground, PPM, DT);
        reversed |= body.velocity[0] * vx + body.velocity[1] * vy < 0.0f;
    }
    CHECK(!reversed);
    CHECK(body.velocity[0] == 0.0f && body.velocity[1] == 0.0f);
    CLOSE(hypotf(body.shape.center[0], body.shape.center[1]), distance,
          0.03 * distance);
}

static void test_spin_stops(void)
{
    PC_BODY body = make_box(PC_BODY_DYNAMIC, 10.0f, 0.0f, 0.0f);
    const double k = sqrt((1600 + 400) / 12.0);
    const double time = 8.0 * k / (0.6 * 9.81 * PPM);
    bool reversed = false;
    int steps = 0;

    body.angular_velocity = -8.0f;
    while (body.angular_velocity != 0.0f && steps < 1200) {
        pc_step_body(&body, &road, PPM, DT);
        reversed |= body.angular_velocity > 0.0f;
        steps++;
    }
    CHECK(!reversed);
    CLOSE(steps * DT, time, 0.03 * time);
}

static void test_glide_damping_force_clamp(void)
{
    const PC_TERRAIN water = {1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 2.0f};
    PC_BODY body = make_box(PC_BODY_DYNAMIC, 10.0f, 0.0f, 0.0f);

    body.ground_friction = 0.0f;
    body.velocity[0] = 100.0f;
    body.angular_velocity = 1.0f;
    run(&body, &road, 120);
    CHECK(body.velocity[0] == 100.0f && body.angular_velocity == 1.0f);
    CLOSE(body.shape.center[0], 100.0, 1e-2);

    run(&body, &water, 120);
    CLOSE(body.velocity[0], 100.0 * exp(-2.0), 1e-2);
    CLOSE(body.angular_velocity, exp(-2.0), 1e-4);

    body = make_box(PC_BODY_DYNAMIC, 10.0f, 0.0f, 0.0f);
    body.ground_friction = 0.0f;
    body.force[1] = 50.0f;
    run(&body, &road, 120);
    CLOSE(body.velocity[1], 50.0 / 10.0 * PPM, 1e-2);
    CHECK(body.velocity[0] == 0.0f);

    body.force[1] = 0.0f;
    body.velocity[0] = 3000.0f;
    body.velocity[1] = 4000.0f;
    body.shape.center[0] = body.shape.center[1] = 0.0f;
    pc_step_body(&body, &road, PPM, DT);
    CLOSE(hypotf(body.velocity[0], body.velocity[1]), PC_MAX_BODY_SPEED, 1e-2);
    CLOSE(hypotf(body.shape.center[0], body.shape.center[1]),
          PC_MAX_BODY_SPEED * DT, 1e-3);
}

static void test_kinematic_and_static(void)
{
    PC_BODY body = make_box(PC_BODY_KINEMATIC, 10.0f, 0.0f, 0.0f);

    body.force[0] = 1000.0f;
    body.velocity[0] = 1000.0f; /* not clamped */
    body.angular_velocity = 1.0f;
    run(&body, NULL, 120);
    CHECK(body.velocity[0] == 1000.0f && body.angular_velocity == 1.0f);
    CLOSE(body.shape.center[0], 1000.0, 0.1);
    CLOSE(body.shape.angle, 1.0 / RAD, 1e-2);

    body = make_box(PC_BODY_STATIC, 10.0f, 5.0f, 5.0f);
    body.force[0] = 1000.0f;
    body.velocity[0] = 100.0f;
    body.angular_velocity = 1.0f;
    run(&body, NULL, 120);
    CHECK(body.shape.center[0] == 5.0f && body.shape.angle == 0.0f);
}

static void test_rotation_direction(void)
{
    PC_BODY body = make_box(PC_BODY_KINEMATIC, 1.0f, 100.0f, 100.0f);
    PC_VEC2 point, velocity;

    /* Point on +x of the center moves toward +y. */
    body.velocity[0] = 3.0f;
    body.velocity[1] = 4.0f;
    body.angular_velocity = 2.0f;
    point[0] = 110.0f;
    point[1] = 100.0f;
    pc_get_body_point_velocity(&body, point, velocity);
    CLOSE(velocity[0], 3.0, 1e-5);
    CLOSE(velocity[1], 24.0, 1e-5);
    point[0] = 100.0f;
    point[1] = 110.0f;
    pc_get_body_point_velocity(&body, point, velocity);
    CLOSE(velocity[0], -17.0, 1e-5);
    CLOSE(velocity[1], 4.0, 1e-5);

    /* Quarter turn: the vertex at offset (20, 10) goes to (-10, 20). */
    body.velocity[0] = body.velocity[1] = 0.0f;
    body.angular_velocity = 90.0f * RAD;
    run(&body, NULL, 120);
    CLOSE(body.shape.x[2], 90.0, 1e-2);
    CLOSE(body.shape.y[2], 120.0, 1e-2);
}

static void test_long_spin(void)
{
    PC_BODY body = make_box(PC_BODY_KINEMATIC, 1.0f, 1000.0f, 800.0f);
    float before[4];
    int i;

    for (i = 0; i < 4; i++) {
        before[i] = edge(&body, i);
    }
    body.angular_velocity = 10.0f;
    run(&body, NULL, 30 * 120);
    for (i = 0; i < 4; i++) {
        CLOSE(edge(&body, i), before[i], 0.005 * before[i]);
    }
}

int main(void)
{
    test_init();
    test_sliding(&road);
    test_sliding(NULL);
    test_spin_stops();
    test_glide_damping_force_clamp();
    test_kinematic_and_static();
    test_rotation_direction();
    test_long_spin();

    return report();
}
