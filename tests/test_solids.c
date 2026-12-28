/* When a cone falls and how it then lies, and the order of what stands. */
#include "check.h"
#include "pc/shape.h"
#include "pc/solids.h"

static void test_cone(void)
{
    PC_POLYGON square;
    PC_BODY body;
    PC_VEC2 away = {500.0f, 0.0f};
    PC_CONE cone;
    int i, rolled = 0;

    pc_init_rectangle_polygon(&square, 10.0f, 10.0f);
    pc_init_body(&body, PC_BODY_DYNAMIC, &square, 50.0f);
    pc_init_cone(&cone, &body);
    body.velocity[0] = 17.0f; /* slow: it slides standing */
    pc_step_cone(&cone, &body);
    CHECK(!cone.fallen);

    body.velocity[0] = 10.0f;
    body.velocity[1] = 100.0f; /* it goes south: over that side */
    pc_step_cone(&cone, &body);
    CHECK(cone.fallen && cone.steps == 0);
    CHECK(cone.turn == 90.0f);
    CHECK(pc_get_cone_pose(&cone, 100.0f, 50.0f) == PC_CONE_FALLING_28);
    body.velocity[0] = body.velocity[1] = 0.0f;
    for (i = 1; i <= 40; i++) {
        pc_step_cone(&cone, &body);
        if (i == 11) {
            CHECK(pc_get_cone_pose(&cone, 0.0f, 50.0f) == PC_CONE_FALLING_56);
        } else if (i == 19) {
            CHECK(pc_get_cone_pose(&cone, 0.0f, 50.0f) == PC_CONE_FALLING_84);
        }
    }
    CHECK(pc_get_cone_pose(&cone, 0.0f, 139.0f) == PC_CONE_LYING_NEAR);
    CHECK(pc_get_cone_pose(&cone, 0.0f, 140.0f) == PC_CONE_LYING_FAR);

    body.velocity[1] = 100.0f; /* along its axis: no roll */
    for (i = 0; i < 40; i++) {
        pc_step_cone(&cone, &body);
        CHECK(pc_get_cone_pose(&cone, 100.0f, 50.0f) == PC_CONE_LYING_NEAR);
    }
    body.velocity[0] = 100.0f; /* across: over the corners */
    body.velocity[1] = 0.0f;
    for (i = 0; i < 40; i++) {
        pc_step_cone(&cone, &body);
        rolled += pc_get_cone_pose(&cone, 100.0f, 50.0f) == PC_CONE_ROLLING;
    }
    CHECK(rolled > 10 && rolled < 30);

    pc_set_polygon_position(&body.shape, away); /* put elsewhere */
    pc_step_cone(&cone, &body);
    CHECK(!cone.fallen && cone.slid == 0.0f);
}

/* The crate beside the heavy one, whose middle may be the nearer of the two. */
static void test_order(void)
{
    const PC_FOOTPRINT feet[2] = {{{0.0f, 0.0f}, 28.0f, 0.0f},
                                  {{45.0f, 20.0f}, 16.0f, 0.0f}};
    const PC_VEC2 west = {-200.0f, 0.0f}, east = {200.0f, 0.0f};
    /* Nearer the heavy one's middle, but on the small one's side of it. */
    const PC_VEC2 north = {35.0f, -200.0f};
    int order[2];

    pc_sort_footprints(feet, 2, west, order);
    CHECK(order[0] == 1 && order[1] == 0);
    pc_sort_footprints(feet, 2, east, order);
    CHECK(order[0] == 0 && order[1] == 1);
    pc_sort_footprints(feet, 2, north, order);
    CHECK(order[0] == 0 && order[1] == 1);
}

int main(void)
{
    test_cone();
    test_order();

    return report();
}
