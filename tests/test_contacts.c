/* Contact points between bodies and the impulse solver. */
#include <string.h>

#include "check.h"

#include "pc/body.h"
#include "pc/contact.h"

#define PPM 18.0f

/* pc_init_body is not used, so these tests depend only on contact and solver. */
static PC_BODY make_body(PC_BODY_TYPE type, const PC_POLYGON *shape, float mass,
                         float inertia)
{
    PC_BODY body = {0};

    body.type = type;
    body.shape = *shape;
    body.mass = mass;
    if (type == PC_BODY_DYNAMIC) {
        body.inverse_mass = 1.0f / mass;
        body.inverse_inertia = 1.0f / inertia;
    }
    body.restitution = 0.2f;
    body.friction = 0.5f;

    return body;
}

static PC_BODY make_box(PC_BODY_TYPE type, float x, float y, float w, float h,
                        float mass)
{
    PC_VEC2 position = {x, y};
    PC_POLYGON shape;

    pc_init_rectangle_polygon(&shape, w, h);
    pc_set_polygon_position(&shape, position);

    return make_body(type, &shape, mass, mass * (w * w + h * h) / 12.0f);
}

static void reverse_winding(PC_POLYGON *p)
{
    PC_VEC2 points[PC_MAX_VERTICES];
    PC_VEC2 center = {p->center[0], p->center[1]};
    int i;

    for (i = 0; i < p->count; i++) {
        points[i][0] = p->x[p->count - 1 - i];
        points[i][1] = p->y[p->count - 1 - i];
    }
    pc_init_polygon(p, points, p->count, center);
}

static double energy(const PC_BODY *b)
{
    return 0.5 * b->mass * (b->velocity[0] * b->velocity[0] +
                            b->velocity[1] * b->velocity[1]) +
           0.5 * b->angular_velocity * b->angular_velocity /
               b->inverse_inertia;
}

/* About the origin. */
static double angular_momentum(const PC_BODY *b)
{
    return b->mass * (b->shape.center[0] * b->velocity[1] -
                      b->shape.center[1] * b->velocity[0]) +
           b->angular_velocity / b->inverse_inertia;
}

/* Finds and solves the contacts once. Returns how many there were. */
static int solve(PC_BODY *bodies, int count)
{
    PC_CONTACT contacts[PC_MAX_CONTACTS];
    const int found =
        pc_find_contacts(bodies, count, contacts, PC_MAX_CONTACTS);

    pc_solve_contacts(bodies, contacts, found, PPM);

    return found;
}

static void test_face_face(void)
{
    int winding;

    for (winding = 0; winding < 4; winding++) {
        PC_BODY a = make_box(PC_BODY_DYNAMIC, 0, 0, 20, 20, 1);
        PC_BODY b = make_box(PC_BODY_DYNAMIC, 18, 4, 20, 20, 1);
        PC_CONTACT c;
        int i;

        if (winding & 1) {
            reverse_winding(&a.shape);
        }
        if (winding & 2) {
            reverse_winding(&b.shape);
        }

        CHECK(pc_collide_bodies(&a, &b, &c));
        CHECK(c.a == 0 && c.b == 1);
        CHECK(c.count == 2);
        CLOSE(c.normal[0], 1.0, 1e-5);
        CLOSE(c.normal[1], 0.0, 1e-5);
        for (i = 0; i < c.count; i++) {
            CLOSE(c.depth[i], 2.0, 1e-4);
            CLOSE(c.points[i][0], 8.0, 1e-4); /* b's left face */
        }
        /* The faces share y from -6 to 10. */
        CLOSE(fmin(c.points[0][1], c.points[1][1]), -6.0, 1e-4);
        CLOSE(fmax(c.points[0][1], c.points[1][1]), 10.0, 1e-4);

        CHECK(pc_collide_bodies(&b, &a, &c));
        CHECK(c.count == 2);
        CLOSE(c.normal[0], -1.0, 1e-5);
        CLOSE(c.normal[1], 0.0, 1e-5);
        CLOSE(c.points[0][0], 10.0, 1e-4); /* a's right face */
    }
}

static void test_corner_face(void)
{
    const double reach = 10.0 * sqrt(2.0);
    int winding;

    for (winding = 0; winding < 2; winding++) {
        PC_BODY wall = make_box(PC_BODY_STATIC, 0, 0, 20, 100, 1);
        PC_BODY box = make_box(PC_BODY_DYNAMIC, 23, 5, 20, 20, 1);
        PC_CONTACT c;

        pc_set_polygon_angle(&box.shape, 45.0f);
        if (winding) {
            reverse_winding(&wall.shape);
            reverse_winding(&box.shape);
        }

        CHECK(pc_collide_bodies(&wall, &box, &c));
        CHECK(c.count == 1);
        CLOSE(c.normal[0], 1.0, 1e-4);
        CLOSE(c.depth[0], 10.0 - (23.0 - reach), 1e-3);
        CLOSE(c.points[0][0], 23.0 - reach, 1e-3); /* the box's corner */
        CLOSE(c.points[0][1], 5.0, 1e-3);

        /* Now the face is b's, so the point moves onto it. */
        CHECK(pc_collide_bodies(&box, &wall, &c));
        CHECK(c.count == 1);
        CLOSE(c.normal[0], -1.0, 1e-4);
        CLOSE(c.depth[0], 10.0 - (23.0 - reach), 1e-3);
        CLOSE(c.points[0][0], 10.0, 1e-3);
        CLOSE(c.points[0][1], 5.0, 1e-3);
    }
}

static void test_deep_overlap(void)
{
    PC_VEC2 corners[3] = {{0, 0}, {90, 0}, {0, 90}};
    PC_VEC2 mean = {30, 30};
    const double diagonal = sqrt(0.5);
    PC_POLYGON triangle;
    PC_BODY a, b;
    PC_CONTACT c;

    /* The shortest way out is away from the triangle's mean. */
    pc_init_polygon(&triangle, corners, 3, mean);
    a = make_body(PC_BODY_STATIC, &triangle, 1, 1);
    b = make_box(PC_BODY_DYNAMIC, 28, 28, 10, 10, 1);
    CHECK(pc_collide_bodies(&a, &b, &c));
    CLOSE(c.normal[0], diagonal, 1e-4);
    CLOSE(c.normal[1], diagonal, 1e-4);
    CLOSE(c.depth[0], 44.0 * diagonal, 1e-3);
    CHECK(pc_collide_bodies(&b, &a, &c));
    CLOSE(c.normal[0], -diagonal, 1e-4);
    CLOSE(c.normal[1], -diagonal, 1e-4);

    /* A small box inside a big one, near its right side. */
    a = make_box(PC_BODY_STATIC, 0, 0, 100, 100, 1);
    b = make_box(PC_BODY_DYNAMIC, 30, 5, 10, 10, 1);
    CHECK(pc_collide_bodies(&a, &b, &c));
    CHECK(c.count == 2);
    CLOSE(c.normal[0], 1.0, 1e-4);
    CLOSE(c.depth[0], 25.0, 1e-3);
}

static void test_find_contacts(void)
{
    PC_BODY bodies[5];
    PC_CONTACT contacts[8];

    bodies[0] = make_box(PC_BODY_STATIC, 0, 0, 20, 20, 1);
    bodies[1] = make_box(PC_BODY_KINEMATIC, 5, 0, 20, 20, 1);
    bodies[2] = make_box(PC_BODY_DYNAMIC, 10, 0, 20, 20, 1);
    bodies[3] = make_box(PC_BODY_DYNAMIC, 200, 0, 20, 20, 1);
    bodies[4] = make_box(PC_BODY_DYNAMIC, 28, 0, 20, 20, 1);

    CHECK(pc_find_contacts(bodies, 5, contacts, 8) == 3);
    CHECK(contacts[0].a == 0 && contacts[0].b == 2);
    CHECK(contacts[1].a == 1 && contacts[1].b == 2);
    CHECK(contacts[2].a == 2 && contacts[2].b == 4);
    CHECK(pc_find_contacts(bodies, 5, contacts, 2) == 2);
    CHECK(pc_find_contacts(bodies, 5, contacts, 0) == 0);
    CHECK(!pc_collide_bodies(&bodies[0], &bodies[3], &contacts[0]));
}

/*
 * Many hits between a heavy and a light box: offsets, angles, spins. Energy is
 * not checked above restitution 0.7: see the shortcut in prepare_point.
 */
/* The circles kept per body find what trying every pair does, in order. */
static void test_pile(void)
{
    enum { PILE = 25, FAR = PC_MAX_BODIES };
    static PC_BODY bodies[PILE + FAR + 1];
    static PC_CONTACT contacts[PC_MAX_CONTACTS];
    const int count = COUNT(bodies);
    int i, j, found, expected = 0, player = 0;

    /* Twenty five parked vehicles shoved together... */
    for (i = 0; i < PILE; i++) {
        bodies[i] = make_box(PC_BODY_DYNAMIC, (float)(i % 5) * 38.0f,
                             (float)(i / 5) * 14.0f, 40, 15, 1200);
    }
    /* ...others far away, past those whose circle is kept, and the player. */
    for (i = 0; i < FAR; i++) {
        bodies[PILE + i] = make_box(PC_BODY_DYNAMIC, 1000.0f + i * 60.0f, 0,
                                    40, 15, 1200);
    }
    bodies[count - 1] = make_box(PC_BODY_DYNAMIC, 76, 69, 40, 15, 1200);

    found = pc_find_contacts(bodies, count, contacts, PC_MAX_CONTACTS);
    CHECK(found > 64 && found < PC_MAX_CONTACTS);
    for (i = 0; i < count; i++) {
        for (j = i + 1; j < count; j++) {
            PC_CONTACT c;

            if (pc_collide_bodies(&bodies[i], &bodies[j], &c)) {
                CHECK(expected < found && contacts[expected].a == i &&
                      contacts[expected].b == j);
                expected++;
                player += j == count - 1;
            }
        }
    }
    CHECK(expected == found);
    CHECK(player > 0);
}

static void test_conservation(void)
{
    static const float restitutions[] = {0.0f, 0.2f, 0.5f, 0.7f};
    static const float frictions[] = {0.0f, 0.5f, 1.0f};
    int e, f, offset, angle, spin, slide;
    int hits = 0;
    double worst_gain = 0.0;

    for (e = 0; e < COUNT(restitutions); e++)
    for (f = 0; f < COUNT(frictions); f++)
    for (offset = -18; offset <= 18; offset += 6)
    for (angle = 0; angle < 90; angle += 15)
    for (spin = -4; spin <= 4; spin += 2)
    for (slide = -100; slide <= 100; slide += 50) {
        PC_BODY b[2];
        double before[4] = {0}, after[4] = {0};
        double scale = 0.0, angular_scale = 0.0;
        int i;

        b[0] = make_box(PC_BODY_DYNAMIC, 0, 0, 40, 20, 5);
        b[1] = make_box(PC_BODY_DYNAMIC, 28, (float)offset, 20, 20, 1);
        pc_set_polygon_angle(&b[1].shape, (float)angle);
        b[0].velocity[0] = 60.0f;
        b[1].velocity[0] = -80.0f;
        b[1].velocity[1] = (float)slide;
        b[1].angular_velocity = (float)spin;

        for (i = 0; i < 2; i++) {
            b[i].restitution = restitutions[e];
            b[i].friction = frictions[f];
            before[0] += b[i].mass * b[i].velocity[0];
            before[1] += b[i].mass * b[i].velocity[1];
            before[2] += angular_momentum(&b[i]);
            before[3] += energy(&b[i]);
            scale += b[i].mass * hypot(b[i].velocity[0], b[i].velocity[1]);
            angular_scale += fabs(angular_momentum(&b[i]));
        }
        /* The projection moves positions: compare about the old ones. */
        {
            PC_POLYGON old[2];

            old[0] = b[0].shape;
            old[1] = b[1].shape;
            hits += solve(b, 2);
            b[0].shape = old[0];
            b[1].shape = old[1];
        }
        for (i = 0; i < 2; i++) {
            after[0] += b[i].mass * b[i].velocity[0];
            after[1] += b[i].mass * b[i].velocity[1];
            after[2] += angular_momentum(&b[i]);
            after[3] += energy(&b[i]);
        }

        CLOSE(after[0], before[0], 1e-3 * scale);
        CLOSE(after[1], before[1], 1e-3 * scale);
        CLOSE(after[2], before[2], 1e-3 * (angular_scale + scale));
        worst_gain = fmax(worst_gain, after[3] / before[3] - 1.0);
    }

    CHECK(hits > 1000);
    CLOSE(worst_gain, 0.0, 1e-4);
}

static void test_restitution(void)
{
    PC_BODY b[2];

    b[0] = make_box(PC_BODY_STATIC, 0, 0, 20, 100, 1);
    b[1] = make_box(PC_BODY_DYNAMIC, 19, 0, 20, 20, 2);
    b[1].restitution = 0.5f; /* the larger one counts */
    b[1].velocity[0] = -100.0f;
    CHECK(solve(b, 2) == 1);
    CLOSE(b[1].velocity[0], 50.0, 0.5);
    CLOSE(b[1].angular_velocity, 0.0, 1e-2);

    /* Below 0.5 m/s (9 px/s) there is no bounce. */
    b[1] = make_box(PC_BODY_DYNAMIC, 19, 0, 20, 20, 2);
    b[1].restitution = 0.5f;
    b[1].velocity[0] = -8.0f;
    solve(b, 2);
    CLOSE(b[1].velocity[0], 0.0, 0.05);

    /* Bodies moving apart are left alone. */
    b[1] = make_box(PC_BODY_DYNAMIC, 19, 0, 20, 20, 2);
    b[1].velocity[0] = 30.0f;
    b[1].velocity[1] = 10.0f;
    solve(b, 2);
    CLOSE(b[1].velocity[0], 30.0, 0.0);
    CLOSE(b[1].velocity[1], 10.0, 0.0);
}

static void test_friction(void)
{
    PC_BODY b[2];

    /* Sliding: the tangential change is friction times the normal one. */
    b[0] = make_box(PC_BODY_STATIC, 0, 0, 20, 400, 1);
    b[1] = make_box(PC_BODY_DYNAMIC, 19, 0, 20, 20, 2);
    b[0].friction = 0.9f;
    b[1].friction = 0.4f; /* sqrt(0.9 * 0.4) = 0.6 */
    b[0].restitution = b[1].restitution = 0.0f;
    b[1].inverse_inertia = 0.0f; /* no spin, to make it exact */
    b[1].velocity[0] = -50.0f;
    b[1].velocity[1] = 200.0f;
    solve(b, 2);
    CLOSE(b[1].velocity[0], 0.0, 0.01);
    CLOSE(b[1].velocity[1], 200.0 - 0.6 * 50.0, 0.1);
}

static void test_spin(void)
{
    int side;

    for (side = -1; side <= 1; side += 2) {
        PC_BODY b[2];

        /*
         * The box moves right and its lower half (side 1) is held back, which
         * turns +y toward -x: a positive rotation.
         */
        b[0] = make_box(PC_BODY_DYNAMIC, 0, 0, 20, 20, 1);
        b[1] = make_box(PC_BODY_STATIC, 19, 15.0f * (float)side, 20, 20, 1);
        b[0].friction = 0.0f;
        b[0].velocity[0] = 100.0f;
        CHECK(solve(b, 2) == 1);
        CHECK(b[0].angular_velocity * (float)side > 0.1f);
        CHECK(b[0].velocity[0] < 100.0f);
    }
}

static void test_immovable(void)
{
    static const PC_BODY_TYPE types[] = {PC_BODY_STATIC, PC_BODY_KINEMATIC};
    int i;

    for (i = 0; i < COUNT(types); i++) {
        PC_BODY b[2];
        PC_BODY before;

        b[0] = make_box(types[i], 0, 0, 40, 20, 1);
        b[1] = make_box(PC_BODY_DYNAMIC, 25, 3, 20, 20, 1000);
        b[1].velocity[0] = -300.0f;
        if (types[i] == PC_BODY_KINEMATIC) {
            b[0].velocity[0] = 40.0f;
            b[0].angular_velocity = 0.5f;
        }
        before = b[0];
        CHECK(solve(b, 2) == 1);
        CLOSE(b[0].shape.center[0], before.shape.center[0], 0.0);
        CLOSE(b[0].shape.x[0], before.shape.x[0], 0.0);
        CLOSE(b[0].velocity[0], before.velocity[0], 0.0);
        CLOSE(b[0].velocity[1], before.velocity[1], 0.0);
        CLOSE(b[0].angular_velocity, before.angular_velocity, 0.0);
        CHECK(b[1].velocity[0] > 0.0f);
    }
}

static void test_kinematic_push(void)
{
    PC_BODY b[2];

    b[0] = make_box(PC_BODY_KINEMATIC, 0, 0, 20, 20, 1);
    b[1] = make_box(PC_BODY_DYNAMIC, 19, 0, 20, 20, 3);
    b[0].velocity[0] = 50.0f;
    solve(b, 2);
    CLOSE(b[1].velocity[0], 50.0 * 1.2, 0.5);
}

static void test_resting_overlap(void)
{
    PC_BODY b[2];
    PC_CONTACT c;
    int i;

    b[0] = make_box(PC_BODY_DYNAMIC, 0, 0, 20, 20, 1);
    b[1] = make_box(PC_BODY_DYNAMIC, 14, 3, 20, 20, 4);
    CHECK(pc_collide_bodies(&b[0], &b[1], &c));
    CLOSE(c.depth[0], 6.0, 1e-4);

    /* One call removes 0.8 of it, never more; masses share it 4 to 1. */
    solve(b, 2);
    CLOSE(b[0].shape.center[0], -0.8 * 5.8 * 0.8, 1e-3);
    CLOSE(b[1].shape.center[0], 14.0 + 0.8 * 5.8 * 0.2, 1e-3);

    for (i = 0; i < 10; i++) {
        solve(b, 2);
    }
    CHECK(!pc_collide_bodies(&b[0], &b[1], &c) || c.depth[0] < 0.5f);
    CLOSE(b[0].velocity[0], 0.0, 1e-6);
    CLOSE(b[1].velocity[0], 0.0, 1e-6);
}

static void test_mass_ratio(void)
{
    PC_BODY b[2];
    float light, heavy;

    b[0] = make_box(PC_BODY_DYNAMIC, 0, 0, 20, 20, 1);
    b[1] = make_box(PC_BODY_DYNAMIC, 19, 0, 20, 20, 10);
    b[0].velocity[0] = 100.0f;
    solve(b, 2);
    light = b[0].velocity[0] - 100.0f;
    heavy = b[1].velocity[0];
    CHECK(heavy > 0.0f);
    CLOSE(-light / heavy, 10.0, 0.01);
    CHECK(b[0].velocity[0] < 0.0f); /* the light one is thrown back */
}

/* The measured solve gives the same bodies to the bit, and the impulses. */
static void test_measured(void)
{
    static const PC_CONTACT nowhere = {0, 1, {1.0f, 0.0f}, 2,
                                       {{0.0f, 0.0f}, {0.0f, 1.0f}},
                                       {1.0f, 1.0f}};
    PC_BODY plain[4], measured[4], fixed[2];
    PC_CONTACT contacts[PC_MAX_CONTACTS];
    static PC_CONTACT many[PC_MAX_CONTACTS + 1];
    static float impulses[PC_MAX_CONTACTS + 1][2];
    int i, count;

    memset(plain, 0, sizeof(plain));
    plain[0] = make_box(PC_BODY_DYNAMIC, 0, 0, 40, 15, 1200);
    plain[1] = make_box(PC_BODY_DYNAMIC, 34, 6, 40, 15, 900);
    plain[2] = make_box(PC_BODY_DYNAMIC, 20, 14, 20, 20, 50);
    plain[3] = make_box(PC_BODY_STATIC, -28, 0, 20, 100, 0);
    plain[0].velocity[0] = 90.0f;
    plain[1].velocity[0] = -70.0f;
    plain[2].velocity[1] = -30.0f;
    plain[0].angular_velocity = 2.0f;
    memcpy(measured, plain, sizeof(plain));
    count = pc_find_contacts(plain, 4, contacts, PC_MAX_CONTACTS);
    CHECK(count >= 4);
    pc_solve_contacts(plain, contacts, count, PPM);
    pc_solve_contacts_measured(measured, contacts, count, PPM, impulses);
    CHECK(memcmp(measured, plain, sizeof(plain)) == 0);

    /* A box against a wall: its mass times its change of speed. */
    plain[0] = make_box(PC_BODY_DYNAMIC, 0, 0, 40, 15, 1200);
    plain[1] = make_box(PC_BODY_STATIC, 39, 0, 40, 100, 0);
    plain[0].velocity[0] = 90.0f;
    count = pc_find_contacts(plain, 2, contacts, PC_MAX_CONTACTS);
    CHECK(count == 1);
    pc_solve_contacts_measured(plain, contacts, count, PPM, impulses);
    CHECK(plain[0].velocity[0] < 0.0f);
    CLOSE((impulses[0][0] + impulses[0][1]) / 1200.0,
          90.0 - plain[0].velocity[0], 1e-3);

    /* Nothing is left unset: bodies that cannot move, and past the limit. */
    fixed[0] = fixed[1] = make_box(PC_BODY_STATIC, 0, 0, 10, 10, 0);
    for (i = 0; i < COUNT(many); i++) {
        many[i] = nowhere;
        impulses[i][0] = impulses[i][1] = NAN;
    }
    pc_solve_contacts_measured(fixed, many, COUNT(many), PPM, impulses);
    for (i = 0; i < COUNT(many); i++) {
        CHECK(impulses[i][0] == 0.0f && impulses[i][1] == 0.0f);
    }
}

int main(void)
{
    test_face_face();
    test_corner_face();
    test_deep_overlap();
    test_find_contacts();
    test_pile();
    test_conservation();
    test_restitution();
    test_friction();
    test_spin();
    test_immovable();
    test_kinematic_push();
    test_resting_overlap();
    test_mass_ratio();
    test_measured();

    return report();
}
