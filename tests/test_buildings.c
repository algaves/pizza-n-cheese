/* The projection of buildings and the order they are drawn in. */
#include "check.h"
#include "pc/building_view.h"

static void test_projection(void)
{
    const PC_BUILDING b = {100.0f, 100.0f, 50.0f, 40.0f, 2,
                           PC_BUILDING_HOME};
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
        {100.0f, -500.0f, 50.0f, 1000.0f, 4, PC_BUILDING_PLAIN},
        {40.0f, 300.0f, 30.0f, 30.0f, 4, PC_BUILDING_PLAIN}};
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
        {-30.0f, -30.0f, 40.0f, 20.0f, 1, PC_BUILDING_PLAIN},
        {10.0f, -30.0f, 20.0f, 40.0f, 1, PC_BUILDING_PLAIN},
        {-10.0f, 10.0f, 40.0f, 20.0f, 1, PC_BUILDING_PLAIN},
        {-30.0f, -10.0f, 20.0f, 40.0f, 1, PC_BUILDING_PLAIN}};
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
        {190.0f, 140.0f, 40.0f, 90.0f, 4, PC_BUILDING_PLAIN},
        {-80.0f, -240.0f, 20.0f, 150.0f, 4, PC_BUILDING_PLAIN},
        {230.0f, -40.0f, 20.0f, 220.0f, 4, PC_BUILDING_PLAIN},
        {-260.0f, -140.0f, 140.0f, 230.0f, 4, PC_BUILDING_PLAIN}};
    const int which[4] = {0, 1, 2, 3};
    const PC_VEC2 center = {3.0f, 3.0f};
    int order[4], at[4], i;

    pc_sort_buildings(buildings, which, 4, center, order);
    for (i = 0; i < 4; i++) {
        at[order[i]] = i;
    }
    CHECK(at[2] < at[0]); /* the first is nearer than the third */
}

int main(void)
{
    test_projection();
    test_order();
    test_ring();
    test_no_false_ring();

    return report();
}
