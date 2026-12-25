/* The driving scene without a window or audio, drawn into an image. */
#include <string.h>

#include "check.h"
#include "pc/building_view.h"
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
    const PC_CONTROLS input = {1.0f, 0.3f, false, 0};
    static PC_WORLD expected;
    int i;

    pc_init_world(&expected);
    pc_apply_level(&expected, &state.level, &state.roads);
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

/* The mouse wheel's event reaches the camera. */
static void test_zoom_event(void)
{
    const PC_CONTROLS input = {0.0f, 0.0f, false, 0};
    PC_EVENT event = {0};

    event.type = PC_EVENT_ZOOM;
    event.value = -1.0f;
    CHECK(pc_push_event(&stage.events, &event));
    pc_step_stage(&stage, &input);
    CHECK(state.world.view.zoom_factor < 1.0f);
}

static PC_COLOR pixel_at(PC_GRAPHICS *g, const PC_IMAGE *target, float x,
                         float y)
{
    look_at(x, y);
    pc_draw_stage(&stage, 1.0f, g);
    return pc_get_image_pixel(target, WIDTH / 2, HEIGHT / 2);
}

/* The colours are the art's, so only their leaning is checked. */
static void test_picture(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    const float *crate = state.world.bodies[PC_WORLD_CRATE].shape.center;
    PC_COLOR c;

    c = pixel_at(g, target, crate[0], crate[1]); /* wood */
    CHECK(c.r > c.g && c.g > c.b);

    /* The level's pond, in the north west. */
    c = pixel_at(g, target, -920.0f, -820.0f);
    CHECK(c.b > c.r + 25);

    /* Past the baked chunks the paving goes on. */
    c = pixel_at(g, target, -3000.0f, -3000.0f);
    CHECK(c.r > c.b);
}

/* Big windows: the ground is still there on the CPU renderer. */
static void test_large(int width, int height)
{
    PC_IMAGE *target = pc_create_image(width, height);
    PC_GRAPHICS *g = pc_create_image_graphics(target);
    static PC_DRIVE_SCENE large;
    PC_STAGE *s = &stage;
    void *small = s->state;
    int i, j;

    CHECK(g != NULL && pc_load_drive_scene(&large, g, NULL));
    if (failures == 0) {
        /* The same nodes, drawn with textures made for this renderer. */
        large.world = state.world;
        large.world.view.position[0] = -920.0f; /* the pond */
        large.world.view.position[1] = -820.0f;
        large.world.view.angle = 30.0f;
        large.world.view.zoom = 1.6f;
        large.previous_view = large.world.view;
        s->state = &large;
        pc_draw_stage(s, 1.0f, g);
        s->state = small;
        for (i = 1; i < 6; i++) {
            for (j = 1; j < 6; j++) {
                const PC_COLOR c = pc_get_image_pixel(target, width * i / 6,
                                                      height * j / 6);

                /* Nothing drawn would leave the picture black. */
                CHECK(c.r + c.g + c.b > 30);
            }
        }
    }
    pc_unload_drive_scene(&large);
    pc_destroy_graphics(g);
    pc_destroy_image(target);
}

/* Drawing a step at alpha 0 repeats the end of the step before it. */
static void test_blending(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    const PC_CONTROLS input = {0.0f, 0.0f, false, 0};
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

/* With an atlas, the car shows the cell of its heading. */
static void test_car_atlas(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    PC_IMAGE *atlas = pc_create_image(512, 256);
    PC_NODE *car = pc_get_node(&stage.nodes, state.sprite);
    int x, y;

    CHECK(atlas != NULL && car != NULL);
    for (y = 0; y < 256; y++) {
        for (x = 0; x < 512; x++) {
            const PC_COLOR cell = {(uint8_t)((y / 32 * 8 + x / 64) * 4), 0, 255,
                                   255};

            pc_put_image_pixel(atlas, x, y, cell);
        }
    }
    CHECK(pc_set_drive_car_atlas(&state, g, atlas));
    car->world.angle = car->previous.angle = 90.0f;
    CHECK(pixel_at(g, target, car->world.position[0],
                   car->world.position[1]).r == 16 * 4);
    /* The cell covers what pc_fleet says, whatever the atlas's size. */
    CHECK(pixel_at(g, target, car->world.position[0],
                   car->world.position[1] + 22.0f).r == 16 * 4);
    pc_destroy_image(atlas);
}

/* A raised roof starts with its own outline, not the paving beside it. */
static void test_roof_edge(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    PC_NODE *car = pc_get_node(&stage.nodes, state.sprite);
    const PC_BUILDING *b = &state.level.buildings[1];
    /* West of the building: that wall shows and the roof leans east. */
    const PC_VEC2 eye = {b->left - 100.0f, b->top + b->height / 2.0f};
    const PC_VEC2 inside = {b->left + 0.2f, eye[1]};
    PC_VEC2 raised;

    CHECK(car != NULL);
    car->world.position[0] = car->previous.position[0] = eye[0];
    car->world.position[1] = car->previous.position[1] = eye[1];
    pc_project_point(raised, inside, eye,
                     pc_get_height_scale(b->floors * PC_FLOOR_HEIGHT));
    look_at(raised[0], raised[1]);
    state.world.view.zoom = 16.0f;
    state.previous_view = state.world.view;
    pc_draw_stage(&stage, 1.0f, g);
    CHECK(pc_get_image_pixel(target, WIDTH / 2, HEIGHT / 2).r < 90);
}

static void test_events(void)
{
    const PC_CONTROLS input = {0.0f, 0.0f, false, 0};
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
        test_zoom_event();
        test_picture(g, target);
        test_blending(g, target);
        test_events();
        test_car_atlas(g, target);
        test_roof_edge(g, target);
        test_large(1920, 1080);
        test_large(3840, 2160);
    }
    pc_stop_stage(&stage);
    pc_unload_drive_scene(&state);
    pc_destroy_graphics(g);
    pc_destroy_image(target);

    return report();
}
