/* Puffs: when they are born, how they move and when they end. */
#include <string.h>

#include "check.h"
#include "pc/smoke.h"
#include "pc/timestep.h"

#define DT ((float)(PC_STEP_MS / 1000.0))

#define SECONDS(s) ((int)((s) * 120.0f))

static PC_POLYGON shape;
static PC_DAMAGE damage;
static PC_WORLD_VEHICLE vehicle;

/* The player's car at the origin going to its front. */
static void set_vehicle(float speed, float throttle, float angle)
{
    const PC_FLEET_VEHICLE *size = &pc_fleet[PC_PLAYER_KIND];
    const float radians = angle * 3.14159265f / 180.0f;
    PC_VEC2 origin = {0.0f, 0.0f};

    pc_init_rectangle_polygon(&shape, size->length, size->width);
    pc_set_polygon_position(&shape, origin);
    pc_set_polygon_angle(&shape, angle);
    pc_init_damage(&damage, PC_PLAYER_KIND);
    vehicle.shape = &shape;
    vehicle.damage = &damage;
    vehicle.velocity[0] = speed * cosf(radians);
    vehicle.velocity[1] = speed * sinf(radians);
    vehicle.throttle = throttle;
    vehicle.kind = PC_PLAYER_KIND;
}

static void drive(PC_SMOKE *s, int steps)
{
    int i;

    for (i = 0; i < steps; i++) {
        PC_VEC2 moved = {vehicle.velocity[0] * DT, vehicle.velocity[1] * DT};

        pc_translate_polygon(&shape, moved);
        pc_step_smoke(s);
        pc_emit_exhaust(s, 0, &vehicle);
    }
}

static int count_puffs(const PC_SMOKE *s, float alpha)
{
    int i, count = 0;

    for (i = 0; i < PC_MAX_PUFFS; i++) {
        PC_VEC2 at;
        float size;
        int column = 0;

        if (pc_get_puff(s, i, alpha, at, &size, &column)) {
            count++;
            CHECK(column >= 0 && column < PC_SMOKE_COLUMNS);
            CHECK(size > 0.0f);
        }
    }
    return count;
}

static int count_exhaust(float speed, float throttle)
{
    PC_SMOKE s;

    set_vehicle(speed, throttle, 0.0f);
    pc_init_smoke(&s);
    drive(&s, SECONDS(2));
    return count_puffs(&s, 1.0f);
}

static void test_amounts(void)
{
    const int idle = count_exhaust(0.0f, 0.0f);

    CHECK(idle > 4);
    CHECK(count_exhaust(0.0f, 1.0f) > idle * 3 / 2);
    CHECK(count_exhaust(0.0f, -1.0f) > idle * 3 / 2); /* into reverse */
    CHECK(count_exhaust(60.0f, -1.0f) < idle);        /* braking */
    CHECK(count_exhaust(60.0f, 1.0f) < count_exhaust(0.0f, 1.0f));
    CHECK(count_exhaust(119.0f, 1.0f) <= 1);
    CHECK(count_exhaust(120.0f, 1.0f) == 0);
    CHECK(count_exhaust(270.0f, 1.0f) == 0);
}

/* Behind the tail, on the right, at any heading; and they go away from it. */
static void test_place(void)
{
    const PC_FLEET_VEHICLE *size = &pc_fleet[PC_PLAYER_KIND];
    float angle;

    for (angle = 0.0f; angle < 360.0f; angle += 45.0f) {
        const float c = cosf(angle * 3.14159265f / 180.0f);
        const float s = sinf(angle * 3.14159265f / 180.0f);
        PC_SMOKE smoke;
        int i, seen = 0;

        set_vehicle(0.0f, 1.0f, angle);
        pc_init_smoke(&smoke);
        drive(&smoke, SECONDS(1));
        for (i = 0; i < PC_MAX_PUFFS; i++) {
            PC_VEC2 at;
            float width;
            int column;

            if (pc_get_puff(&smoke, i, 1.0f, at, &width, &column)) {
                const float along = c * at[0] + s * at[1];
                const float across = c * at[1] - s * at[0];

                seen++;
                CHECK(along < -size->length / 2.0f + 0.01f);
                CHECK(along > -size->length / 2.0f - 20.0f);
                CHECK(fabsf(across - size->width / 4.0f) < 3.0f);
            }
        }
        CHECK(seen > 10);
    }
}

static void test_ends(void)
{
    PC_SMOKE s;

    set_vehicle(0.0f, 1.0f, 0.0f);
    pc_init_smoke(&s);
    CHECK(count_puffs(&s, 1.0f) == 0);
    drive(&s, SECONDS(1));
    CHECK(count_puffs(&s, 1.0f) > 0);
    vehicle.velocity[0] = 200.0f; /* no more of them */
    drive(&s, SECONDS(1.1f));
    CHECK(count_puffs(&s, 1.0f) == 0);
}

/* The newest puffs are the ones kept. */
static void test_ring(void)
{
    static PC_SMOKE s;
    int i, k, fresh = 0;

    set_vehicle(0.0f, 1.0f, 0.0f);
    pc_init_smoke(&s);
    for (i = 0; i < 60; i++) {
        pc_step_smoke(&s);
        for (k = 0; k < 60; k++) {
            pc_emit_exhaust(&s, k, &vehicle);
        }
    }
    CHECK(s.next >= 0 && s.next < PC_MAX_PUFFS);
    CHECK(count_puffs(&s, 1.0f) == PC_MAX_PUFFS);
    for (i = 0; i < PC_MAX_PUFFS; i++) {
        const PC_PUFF *older = &s.puffs[(s.next + i) % PC_MAX_PUFFS];
        const PC_PUFF *newer = &s.puffs[(s.next + i + 1) % PC_MAX_PUFFS];

        CHECK(i == PC_MAX_PUFFS - 1 || older->age >= newer->age);
        fresh += older->age <= 15.0f * DT;
    }
    CHECK(fresh == PC_MAX_PUFFS);
}

/* Alpha 0 is the step before, also for puffs born part aged, on the move. */
static void test_blending(void)
{
    static PC_SMOKE s, before;
    int step, i;

    set_vehicle(50.0f, 1.0f, 30.0f);
    pc_init_smoke(&s);
    drive(&s, SECONDS(1));
    for (step = 0; step < 30; step++) {
        before = s;
        drive(&s, 1);
        CHECK(count_puffs(&s, 0.0f) == count_puffs(&before, 1.0f));
        for (i = 0; i < PC_MAX_PUFFS; i++) {
            PC_VEC2 was, is;
            float old_size, size;
            int column;

            if (pc_get_puff(&before, i, 1.0f, was, &old_size, &column) &&
                pc_get_puff(&s, i, 0.0f, is, &size, &column)) {
                CLOSE(is[0], was[0], 1e-3);
                CLOSE(is[1], was[1], 1e-3);
                CLOSE(size, old_size, 1e-3);
            }
        }
    }
}

static void test_repeats(void)
{
    static PC_SMOKE a, b;
    int i;

    pc_init_smoke(&a);
    pc_init_smoke(&b);
    set_vehicle(30.0f, 0.5f, 10.0f);
    drive(&a, 300);
    set_vehicle(30.0f, 0.5f, 10.0f);
    drive(&b, 300);
    CHECK(a.next == b.next && a.step == b.step && a.random == b.random);
    for (i = 0; i < PC_MAX_PUFFS; i++) {
        CHECK(memcmp(a.puffs[i].origin, b.puffs[i].origin,
                     sizeof(PC_VEC2)) == 0);
        CHECK(memcmp(a.puffs[i].velocity, b.puffs[i].velocity,
                     sizeof(PC_VEC2)) == 0);
        CHECK(a.puffs[i].age == b.puffs[i].age);
    }
}

/* The puffs of each tone after two seconds of engine smoke. */
static void count_tones(float speed, float engine, int tones[PC_SMOKE_TONES])
{
    static PC_SMOKE s;
    int i;

    set_vehicle(speed, 0.0f, 0.0f);
    damage.engine = engine;
    pc_init_smoke(&s);
    for (i = 0; i < SECONDS(2); i++) {
        pc_step_smoke(&s);
        pc_emit_engine_smoke(&s, 0, &vehicle);
    }
    for (i = 0; i < PC_SMOKE_TONES; i++) {
        tones[i] = 0;
    }
    for (i = 0; i < PC_MAX_PUFFS; i++) {
        PC_VEC2 at;
        float size;
        int column;

        tones[s.puffs[i].tone] += pc_get_puff(&s, i, 1.0f, at, &size, &column);
    }
}

static void test_tones(void)
{
    int tones[PC_SMOKE_TONES];

    count_tones(0.0f, PC_THIN_SMOKE_FROM - 0.01f, tones);
    CHECK(tones[0] + tones[1] + tones[2] + tones[3] == 0);
    count_tones(0.0f, PC_THIN_SMOKE_FROM, tones);
    CHECK(tones[PC_SMOKE_THIN] > 5);
    CHECK(tones[PC_SMOKE_THICK] + tones[PC_SMOKE_BLACK] == 0);
    count_tones(0.0f, PC_THICK_SMOKE_FROM, tones);
    CHECK(tones[PC_SMOKE_THICK] > 5); /* some white ones among them */
    CHECK(tones[PC_SMOKE_THIN] > 0 && tones[PC_SMOKE_BLACK] == 0);
    count_tones(0.0f, PC_BLACK_SMOKE_FROM, tones);
    CHECK(tones[PC_SMOKE_BLACK] > 10);
    CHECK(tones[PC_SMOKE_THIN] + tones[PC_SMOKE_THICK] == 0);
}

/* At full speed the smoke is a trail, not dots. */
static void test_trail(void)
{
    static PC_SMOKE s;
    int i;

    set_vehicle(270.0f, 0.0f, 0.0f);
    damage.engine = PC_THIN_SMOKE_FROM;
    pc_init_smoke(&s);
    for (i = 0; i < SECONDS(1); i++) {
        PC_VEC2 moved = {270.0f * DT, 0.0f};

        pc_translate_polygon(&shape, moved);
        pc_step_smoke(&s);
        pc_emit_engine_smoke(&s, 0, &vehicle);
    }
    CHECK(s.next > 20);
    for (i = 1; i < s.next; i++) {
        const float gap = s.puffs[i].origin[0] - s.puffs[i - 1].origin[0];

        CHECK(gap > 0.0f && gap <= 8.0f);
    }
}

/* What the scene lets smoke at once fits in the ring, at any speed. */
static void test_budget(void)
{
    float speed;

    for (speed = 0.0f; speed <= 300.0f; speed += 10.0f) {
        int tones[PC_SMOKE_TONES];

        count_tones(speed, 1.0f, tones);
        CHECK(3 * tones[PC_SMOKE_BLACK] + count_exhaust(speed, 1.0f) <=
              PC_MAX_PUFFS);
    }
}

int main(void)
{
    test_amounts();
    test_place();
    test_ends();
    test_ring();
    test_blending();
    test_repeats();
    test_tones();
    test_trail();
    test_budget();

    return report();
}
