/* The driving scene without a window or audio, drawn into an image. */
#include <string.h>

#include "check.h"
#include "pc/drive_scene.h"
#include "pc/image.h"

#define WIDTH 320
#define HEIGHT 240

static PC_STAGE stage;
static PC_DRIVE_SCENE state;
static int entered, left;

static void count_events(PC_STAGE *s, const PC_EVENT *event)
{
    if (event->type == PC_EVENT_SENSOR) {
        CHECK(event->node == state.sensor);
        entered += event->code == 1;
        left += event->code == 0;
    }
    pc_drive_scene.handle(s, event);
}

static void check_node(PC_NODE_ID id, const PC_POLYGON *shape)
{
    const PC_NODE *node = pc_get_node(&stage.nodes, id);

    CHECK(node != NULL);
    if (node != NULL) {
        CLOSE(node->world.position[0], shape->center[0], 0.0);
        CLOSE(node->world.position[1], shape->center[1], 0.0);
        CLOSE(node->world.angle, shape->angle, 0.0);
    }
}

static void check_pixel(const PC_IMAGE *image, int x, int y, int r, int g,
                        int b, int line)
{
    const PC_COLOR c = pc_get_image_pixel(image, x, y);

    if (abs(c.r - r) > 2 || abs(c.g - g) > 2 || abs(c.b - b) > 2) {
        printf("line %d: pixel %d,%d is %d %d %d, not %d %d %d\n", line, x, y,
               c.r, c.g, c.b, r, g, b);
        failures++;
    }
}
#define CHECK_PIXEL(image, x, y, r, g, b) \
    check_pixel((image), (x), (y), (r), (g), (b), __LINE__)

/* Puts (x, y) at the center of the picture, unrotated. */
static void look_at(float x, float y)
{
    state.world.view.position[0] = x;
    state.world.view.position[1] = y;
    state.world.view.angle = 0.0f;
    state.world.view.zoom = 1.0f;
    state.previous_view = state.world.view;
}

static void test_mirror(void)
{
    const PC_CONTROLS input = {1.0f, 0.3f, false};
    static PC_WORLD expected;
    int i;

    pc_init_world(&expected);
    for (i = 0; i < 240; i++) {
        pc_step_stage(&stage, &input);
        pc_step_world(&expected, &input);
    }
    CLOSE(state.world.car.collider.center[0], expected.car.collider.center[0],
          0.0);
    CHECK(fabsf(expected.car.collider.center[0]) > 10.0f);
    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
        check_node(state.bodies[i], &expected.bodies[i].shape);
    }
    check_node(state.car, &expected.car.collider);
    check_node(state.sprite, &expected.car.collider);
    check_node(state.sensor, &expected.sensor);
}

static void test_picture(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    const PC_WORLD *w = &state.world;
    const PC_TERRAIN_MAP map = pc_get_world_map(w);
    const float *heavy = w->bodies[PC_WORLD_HEAVY_CRATE].shape.center;
    const float *boulder = w->bodies[PC_WORLD_BOULDER].shape.center;

    look_at(heavy[0], heavy[1]);
    pc_draw_stage(&stage, 1.0f, g);
    CHECK_PIXEL(target, WIDTH / 2, HEIGHT / 2, 40, 50, 160);

    look_at(boulder[0] + 50.0f, boulder[1]);
    pc_draw_stage(&stage, 1.0f, g);
    CHECK_PIXEL(target, WIDTH / 2 - 50, HEIGHT / 2, 55, 55, 55);

    /* The corner of the water, which starts at tile 2, 2. */
    CHECK(map.tiles[2 * map.columns + 2] == PC_TERRAIN_WATER);
    look_at(map.origin_x + 2.0f * map.tile_size,
            map.origin_y + 2.0f * map.tile_size);
    pc_draw_stage(&stage, 1.0f, g);
    CHECK_PIXEL(target, WIDTH / 2 + 20, HEIGHT / 2 + 20, 80, 140, 215);
    CHECK_PIXEL(target, WIDTH / 2 - 20, HEIGHT / 2 - 20, 150, 150, 150);
}

/* Drawing a step at alpha 0 repeats the end of the step before it. */
static void test_blending(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    const PC_CONTROLS input = {0.0f, 0.0f, false};
    PC_BODY *crate = &state.world.bodies[PC_WORLD_CRATE];
    static PC_COLOR before[HEIGHT][WIDTH];
    int x, y, moved = 0, wrong = 0;

    crate->type = PC_BODY_KINEMATIC;
    crate->angular_velocity = 30.0f; /* 14 degrees per step */
    pc_step_stage(&stage, &input);
    look_at(crate->shape.center[0], crate->shape.center[1]);
    pc_draw_stage(&stage, 1.0f, g);
    for (y = 0; y < HEIGHT; y++) {
        for (x = 0; x < WIDTH; x++) {
            before[y][x] = pc_get_image_pixel(target, x, y);
        }
    }

    pc_step_stage(&stage, &input);
    look_at(crate->shape.center[0], crate->shape.center[1]);
    for (int pass = 0; pass < 2; pass++) {
        int *different = pass == 0 ? &wrong : &moved;

        pc_draw_stage(&stage, (float)pass, g);
        for (y = 0; y < HEIGHT; y++) {
            for (x = 0; x < WIDTH; x++) {
                const PC_COLOR c = pc_get_image_pixel(target, x, y);

                *different += memcmp(&c, &before[y][x], sizeof(c)) != 0;
            }
        }
    }
    CHECK(wrong <= 8); /* rounding at the edges */
    CHECK(moved > 50);
}

static void test_events(void)
{
    const PC_CONTROLS input = {0.0f, 0.0f, false};
    PC_BODY *cone = &state.world.bodies[PC_WORLD_CONE];
    PC_EVENT key = {0};
    PC_VEC2 ahead, away = {-600.0f, 600.0f};

    pc_set_polygon_position(&cone->shape, away);
    pc_step_stage(&stage, &input);
    CHECK(!state.world.sensor_hit);
    entered = left = 0;

    ahead[0] = state.world.sensor.center[0];
    ahead[1] = state.world.sensor.center[1];
    pc_set_polygon_position(&cone->shape, ahead);
    pc_step_stage(&stage, &input);
    pc_step_stage(&stage, &input);
    CHECK(entered == 1 && left == 0);
    pc_set_polygon_position(&cone->shape, away);
    pc_step_stage(&stage, &input);
    CHECK(entered == 1 && left == 1);

    key.type = PC_EVENT_KEY_DOWN;
    key.code = 'm';
    pc_push_event(&stage.events, &key);
    pc_step_stage(&stage, &input);
    CHECK(state.muted);
    pc_push_event(&stage.events, &key);
    pc_step_stage(&stage, &input);
    CHECK(!state.muted);
}

int main(void)
{
    PC_SCENE scene = pc_drive_scene;
    PC_IMAGE *target = pc_create_image(WIDTH, HEIGHT);
    PC_GRAPHICS *g = pc_create_image_graphics(target);

    scene.handle = count_events;
    CHECK(g != NULL);
    CHECK(pc_load_drive_scene(&state, g, NULL));
    CHECK(pc_start_stage(&stage, &scene, &state));
    if (failures == 0) {
        test_mirror();
        test_picture(g, target);
        test_blending(g, target);
        test_events();
    }
    pc_stop_stage(&stage);
    pc_unload_drive_scene(&state);
    pc_destroy_graphics(g);
    pc_destroy_image(target);

    return report();
}
