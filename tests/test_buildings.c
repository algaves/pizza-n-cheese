/* The projection of buildings, the order they are drawn in, and their types. */
#include <string.h>

#include "check.h"
#include "pc/building_view.h"
#include "pc/collision.h"
#include "pc/polygon.h"

static void test_projection(void)
{
    const PC_BUILDING b = {100.0f, 100.0f, 50.0f, 40.0f, 2,
                           PC_BUILDING_HOME, 0.0f, NULL};
    const PC_VEC2 center = {0.0f, 120.0f};
    const PC_VEC2 point = {100.0f, 100.0f};
    PC_VEC2 out, from, to;

    pc_project_point(out, point, center, pc_get_height_scale(108.0f));
    CLOSE(out[0], 125.0, 1e-3);
    CLOSE(out[1], 95.0, 1e-3);

    CHECK(pc_is_wall_visible(&b, PC_WALL_WEST, center));
    CHECK(!pc_is_wall_visible(&b, PC_WALL_EAST, center));
    CHECK(!pc_is_wall_visible(&b, PC_WALL_NORTH, center));
    CHECK(!pc_is_wall_visible(&b, PC_WALL_SOUTH, center));
    pc_get_wall_ends(&b, PC_WALL_SOUTH, from, to);
    CHECK(from[0] == 100.0f && from[1] == 140.0f);
    CHECK(to[0] == 150.0f && to[1] == 140.0f);
}

/* A long building passing near the center can be behind a small one. */
static void test_order(void)
{
    const PC_BUILDING buildings[2] = {
        {100.0f, -500.0f, 50.0f, 1000.0f, 4, PC_BUILDING_PLAIN, 0.0f, NULL},
        {40.0f, 300.0f, 30.0f, 30.0f, 4, PC_BUILDING_PLAIN, 0.0f, NULL}};
    const int which[2] = {0, 1};
    const PC_VEC2 center = {0.0f, 0.0f};
    int order[2];

    pc_sort_buildings(buildings, which, 2, center, order);
    CHECK(order[0] == 0 && order[1] == 1);
}

/* Every building comes out once, even from among a pinwheel of them. */
static void test_ring(void)
{
    const PC_BUILDING buildings[4] = {
        {-30.0f, -30.0f, 40.0f, 20.0f, 1, PC_BUILDING_PLAIN, 0.0f, NULL},
        {10.0f, -30.0f, 20.0f, 40.0f, 1, PC_BUILDING_PLAIN, 0.0f, NULL},
        {-10.0f, 10.0f, 40.0f, 20.0f, 1, PC_BUILDING_PLAIN, 0.0f, NULL},
        {-30.0f, -10.0f, 20.0f, 40.0f, 1, PC_BUILDING_PLAIN, 0.0f, NULL}};
    const int which[4] = {0, 1, 2, 3};
    const PC_VEC2 center = {0.0f, 0.0f};
    int order[4], seen = 0, i;

    pc_sort_buildings(buildings, which, 4, center, order);
    for (i = 0; i < 4; i++) {
        seen |= 1 << order[i];
    }
    CHECK(seen == 15);
}

/* Buildings leaning apart must not chain into a wrong order. */
static void test_no_false_ring(void)
{
    const PC_BUILDING buildings[4] = {
        {190.0f, 140.0f, 40.0f, 90.0f, 4, PC_BUILDING_PLAIN, 0.0f, NULL},
        {-80.0f, -240.0f, 20.0f, 150.0f, 4, PC_BUILDING_PLAIN, 0.0f, NULL},
        {230.0f, -40.0f, 20.0f, 220.0f, 4, PC_BUILDING_PLAIN, 0.0f, NULL},
        {-260.0f, -140.0f, 140.0f, 230.0f, 4, PC_BUILDING_PLAIN, 0.0f, NULL}};
    const int which[4] = {0, 1, 2, 3};
    const PC_VEC2 center = {3.0f, 3.0f};
    int order[4], at[4], i;

    pc_sort_buildings(buildings, which, 4, center, order);
    for (i = 0; i < 4; i++) {
        at[order[i]] = i;
    }
    CHECK(at[2] < at[0]); /* the first is nearer than the third */
}

/* From where the ray at (x, y) meets the box to where it leaves; or false. */
static bool cross(const PC_BUILDING *b, float x, float y, float range[2])
{
    const float turn = b->angle * 0.017453293f, c = cosf(turn), s = sinf(turn);
    const float wx = b->left + b->width / 2.0f, wy = b->top + b->height / 2.0f;
    const float at[2] = {-(wx * c + wy * s), wx * s - wy * c};
    const float way[2] = {x * c + y * s, y * c - x * s};
    const float half[2] = {b->width / 2.0f, b->height / 2.0f};
    int i;

    range[0] = 0.0f;
    range[1] = 1e9f;
    for (i = 0; i < 2; i++) {
        const float a = (-half[i] - at[i]) / way[i];
        const float z = (half[i] - at[i]) / way[i];

        range[0] = fmaxf(range[0], fminf(a, z));
        range[1] = fminf(range[1], fmaxf(a, z));
    }
    return range[1] > range[0] + 0.1f;
}

/* Along every ray from the center, the nearer of two is drawn later. */
static void test_turned_order(void)
{
    enum { MOST = 24, RAYS = 720 };
    static const PC_VEC2 center = {0.0f, 0.0f};
    int round, crossed = 0;

    srand(3);
    for (round = 0; round < 200; round++) {
        PC_BUILDING b[MOST] = {{0}};
        int which[MOST], order[MOST], count = 0, tries, i, ray;

        /* Turned blocks, clear of one another */
        for (tries = 0; tries < 200 && count < MOST; tries++) {
            PC_BUILDING *one = &b[count];
            const float x = 100.0f + (float)(rand() % 500);
            const float y = (float)(rand() % 1000 - 500);
            PC_POLYGON shape, other;
            PC_VEC2 move;
            bool clear = true;

            one->width = 40.0f + (float)(rand() % 120);
            one->height = 30.0f + (float)(rand() % 60);
            one->left = x - one->width / 2.0f;
            one->top = y - one->height / 2.0f;
            one->angle = (float)(rand() % 360);
            pc_init_rectangle_polygon(&shape, one->width, one->height);
            pc_set_polygon_angle(&shape, one->angle);
            pc_set_polygon_position(&shape, (PC_VEC2){x, y});
            for (i = 0; i < count && clear; i++) {
                pc_init_rectangle_polygon(&other, b[i].width, b[i].height);
                pc_set_polygon_angle(&other, b[i].angle);
                pc_set_polygon_position(
                    &other, (PC_VEC2){b[i].left + b[i].width / 2.0f,
                                      b[i].top + b[i].height / 2.0f});
                clear = !pc_collide_polygons(&shape, &other, move);
            }
            if (clear) {
                which[count] = count;
                count++;
            }
        }
        pc_sort_buildings(b, which, count, center, order);
        for (ray = 0; ray < RAYS; ray++) {
            const float turn = ((float)ray + 0.37f) / RAYS * 6.2831853f;
            float last = 1e9f, range[2];

            for (i = 0; i < count; i++) {
                if (cross(&b[order[i]], cosf(turn), sinf(turn), range)) {
                    CHECK(range[1] <= last + 0.2f);
                    crossed += last < 1e9f;
                    last = range[0];
                }
            }
        }
    }
    CHECK(crossed > 1000);
}

static void test_looks(void)
{
    int i, k;

    for (i = 0; i < PC_BUILDING_LOOKS; i++) {
        const PC_BUILDING_LOOK *look = &pc_building_looks[i];
        const PC_BUILDING_LOOK *stand_in = &pc_building_looks[look->stand_in];
        const PC_BUILDING_LOOK *drawn = i < PC_DRAWN_LOOKS ? look : stand_in;

        CHECK(pc_find_building_look(look->name) == look);
        CHECK(look->width > 0.0f && look->height > 0.0f);
        CHECK(look->floors >= 1 && look->floors <= PC_MAX_FLOORS);
        CHECK(look->stand_in < PC_DRAWN_LOOKS);
        CHECK(stand_in->stand_in == look->stand_in && stand_in->form != NULL);
        CHECK((look->form != NULL) == (i < PC_DRAWN_LOOKS));
        CHECK(drawn->form != NULL && drawn->form->high > drawn->form->low);
        for (k = 0; k < drawn->form->block_count + drawn->block_count; k++) {
            const PC_BUILDING_BLOCK *block = pc_get_building_block(drawn, k);

            CHECK(block->count >= 3 && block->count <= 24);
            /*
             * A slope may also go down, as inside a stadium's bowl. A lid over
             * a slope has no sides of its own.
             */
            CHECK(block->high > block->low ||
                  (block->slope && block->high < block->low) ||
                  (k > 0 && block->high == block->low &&
                   pc_get_building_block(drawn, k - 1)->slope));
        }
        /* The last one has nothing to slope up to. */
        CHECK(k == 0 || !pc_get_building_block(drawn, k - 1)->slope);
    }
    CHECK(pc_find_building_look("castle") == NULL);
    CHECK(strcmp(pc_building_looks[pc_find_building_look("terrace")->stand_in]
                     .name, "flats") == 0);
}

/* The pictures nearest to a building's angle: 0 south, 1 west and so on. */
static void test_turns(void)
{
    const bool all[4] = {true, true, true, true}, none[4] = {false};
    const bool south[4] = {true, false, false, false};
    const bool sides[4] = {false, true, false, true};

    CHECK(pc_choose_building_turn(0.0f, all) == 0);
    CHECK(pc_choose_building_turn(44.0f, all) == 0);
    CHECK(pc_choose_building_turn(45.0f, all) == 1);
    CHECK(pc_choose_building_turn(180.0f, all) == 2);
    CHECK(pc_choose_building_turn(269.0f, all) == 3);
    CHECK(pc_choose_building_turn(315.0f, all) == 0);
    CHECK(pc_choose_building_turn(359.0f, all) == 0);
    CHECK(pc_choose_building_turn(180.0f, south) == 0);
    CHECK(pc_choose_building_turn(10.0f, sides) == 1);
    CHECK(pc_choose_building_turn(350.0f, sides) == 3);
    CHECK(pc_choose_building_turn(0.0f, none) == -1);
}

int main(void)
{
    test_turned_order();
    test_looks();
    test_turns();
    test_projection();
    test_order();
    test_ring();
    test_no_false_ring();

    return report();
}
