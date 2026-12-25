/* Which chunk is baked next, on a grid as large as the big map's. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "pc/bake.h"
#include "pc/ground_cache.h"

#define SIDE 28
#define SPEED 260.0f /* px/s each way: 367 where it is fastest */
#define STEPS_PER_CELL 23 /* about what the scene takes */
#define DRIVE 9000 /* steps */
#define DEG_TO_RAD 0.017453293f

static float get_distance(const PC_VEC2 point, int cell)
{
    const float origin = -SIDE * PC_CHUNK_PIXELS / 2.0f;
    const float half = PC_CHUNK_PIXELS / 2.0f;
    const float x = origin + (cell % SIDE + 0.5f) * PC_CHUNK_PIXELS;
    const float y = origin + (cell / SIDE + 0.5f) * PC_CHUNK_PIXELS;

    return hypotf(fmaxf(fabsf(point[0] - x) - half, 0.0f),
                  fmaxf(fabsf(point[1] - y) - half, 0.0f));
}

/* The circle around the screen, which holds it however it is turned. */
static float get_radius(const PC_GROUND_SIGHT *sight)
{
    return hypotf(sight->half[0], sight->half[1]);
}

/* Bakes what the camera asks for; returns how many cells. */
static int fill(PC_GROUND_CACHE *c, const PC_GROUND_SIGHT *sight)
{
    int count = 0;

    while (pc_plan_ground(c, sight) && count < 1000) {
        const int cell = c->baking;

        CHECK(get_distance(sight->center, cell) <
              get_radius(sight) + sight->margin);
        pc_finish_ground(c);
        CHECK(pc_get_ground_slot(c, cell % SIDE, cell / SIDE) >= 0);
        count++;
    }
    return count;
}

static void test_fill(void)
{
    PC_GROUND_SIGHT sight = {.half = {200.0f, 150.0f}};
    PC_GROUND_CACHE c;

    pc_init_ground_cache(&c, 7); /* today's map: a cell is in the middle */
    CHECK(pc_get_ground_origin(&c) == -1120.0f);
    pc_init_ground_cache(&c, SIDE);
    CHECK(pc_get_ground_slot(&c, 0, 0) == -1);
    CHECK(fill(&c, &sight) == 4); /* here four cells meet at the origin */
    CHECK(fill(&c, &sight) == 0);
    CHECK(pc_get_ground_slot(&c, -1, 14) == -1);
    CHECK(pc_get_ground_slot(&c, SIDE, 13) == -1);

    /* The widest view, 816 px, and its margin fit in the window. */
    sight.half[0] = 711.0f;
    sight.half[1] = 400.0f;
    sight.margin = 160.0f;
    CHECK(fill(&c, &sight) > 30);

    /* Off the map there is nothing to bake. */
    sight.center[0] = sight.ahead[0] = 9000.0f;
    CHECK(fill(&c, &sight) == 0);

    /* A view wider than the window ends too. */
    sight.center[0] = sight.ahead[0] = 0.0f;
    sight.half[0] = 5000.0f;
    CHECK(fill(&c, &sight) > 0);
    CHECK(fill(&c, &sight) == 0);
}

/* What is in sight goes before what is ahead, and that before the rest. */
static void test_order(void)
{
    /* Seen: columns 13 to 15 of row 14; turned a quarter, rows 13 to 15. */
    PC_GROUND_SIGHT sight = {.center = {160.0f, 160.0f},
                             .ahead = {760.0f, 160.0f},
                             .half = {200.0f, 100.0f},
                             .margin = 400.0f};
    PC_GROUND_CACHE c;
    int i, turned;

    for (turned = 0; turned < 2; turned++) {
        sight.angle = turned * 90.0f;
        pc_init_ground_cache(&c, SIDE);
        for (i = 0; i < 3; i++) {
            CHECK(pc_plan_ground(&c, &sight));
            CHECK((turned ? c.baking % SIDE : c.baking / SIDE) == 14);
            CHECK(abs((turned ? c.baking / SIDE : c.baking % SIDE) - 14) < 2);
            pc_finish_ground(&c);
        }
        CHECK(pc_plan_ground(&c, &sight));
        CHECK(c.baking / SIDE >= 13 && c.baking / SIDE <= 15);
        CHECK(c.baking % SIDE == (turned ? 15 : 16));
    }

    /* One begun goes on while the camera is near, and not if it jumps. */
    i = c.baking;
    c.row = 10;
    sight.center[0] = 300.0f;
    CHECK(pc_plan_ground(&c, &sight) && c.baking == i && c.row == 10);
    sight.center[0] = sight.ahead[0] = -3000.0f;
    CHECK(pc_plan_ground(&c, &sight) && c.baking != i && c.row == 0);
}

/* How many points of the screen, 16 px apart, have no chunk. */
static int count_missing(const PC_GROUND_CACHE *c,
                         const PC_GROUND_SIGHT *sight)
{
    const float cosine = cosf(sight->angle * DEG_TO_RAD);
    const float sine = sinf(sight->angle * DEG_TO_RAD);
    const float origin = pc_get_ground_origin(c);
    int across, down, count = 0;

    for (down = -15; down <= 15; down++) {
        for (across = -20; across <= 20; across++) {
            const float u = across * sight->half[0] / 20.0f;
            const float v = down * sight->half[1] / 15.0f;
            const float x = sight->center[0] + cosine * u + sine * v;
            const float y = sight->center[1] - sine * u + cosine * v;

            count += pc_get_ground_slot(
                         c, (int)floorf((x - origin) / PC_CHUNK_PIXELS),
                         (int)floorf((y - origin) / PC_CHUNK_PIXELS)) < 0;
        }
    }
    return count;
}

/* A drive across the map and back; which cells were baked, in order. */
static int drive(int *baked, int *missing)
{
    PC_GROUND_SIGHT sight = {.half = {320.0f, 240.0f}, .margin = 160.0f};
    PC_GROUND_CACHE c;
    int step, i, count = 0;

    *missing = 0;
    pc_init_ground_cache(&c, SIDE);
    for (step = 0; step < DRIVE; step++) {
        const float t = (float)step / DRIVE * 6.2831853f;
        const float vx = SPEED * cosf(t), vy = SPEED * cosf(2.0f * t);
        const float radius = SPEED * DRIVE / 120.0f / 6.2831853f;
        int before[PC_GROUND_SLOTS];

        sight.center[0] = radius * sinf(t);
        sight.center[1] = radius * sinf(2.0f * t) / 2.0f;
        sight.ahead[0] = sight.center[0] + vx;
        sight.ahead[1] = sight.center[1] + vy;
        sight.angle = -90.0f - atan2f(vy, vx) / DEG_TO_RAD;
        memcpy(before, c.cells, sizeof(before));
        if (pc_plan_ground(&c, &sight) && ++c.row == STEPS_PER_CELL) {
            baked[count++] = c.baking;
            pc_finish_ground(&c);
        }
        for (i = 0; i < PC_GROUND_SLOTS; i++) {
            /* Never given up in sight, nor near it */
            CHECK(before[i] == c.cells[i] || before[i] < 0 ||
                  get_distance(sight.center, before[i]) >
                      get_radius(&sight) + sight.margin);
        }
        *missing += step > 1000 && count_missing(&c, &sight) > 0;
    }
    return count;
}

static void test_drive(void)
{
    static int first[DRIVE], second[DRIVE];
    int missing;
    const int count = drive(first, &missing);

    CHECK(count > PC_GROUND_SLOTS); /* so slots were used again */
    CHECK(missing == 0);
    CHECK(drive(second, &missing) == count);
    CHECK(memcmp(first, second, count * sizeof(first[0])) == 0);
}

int main(void)
{
    test_fill();
    test_order();
    test_drive();

    return report();
}
