/*
 * The start window, on the tests' city: the world waits behind it, what is
 * chosen is who walks, and a reload keeps it.
 */
#include <string.h>

#include "pc/drive_scene.h"
#include "pc/image.h"

#include "check.h"
#include "drive_scene_internal.h"

#define WIDTH 640
#define HEIGHT 480

static PC_STAGE stage;
static PC_DRIVE_SCENE state;

static void step(int count, float steering)
{
    const PC_CONTROLS input = {.steering = steering};

    while (count-- > 0) {
        pc_step_stage(&stage, &input);
    }
}

static void send(int type, int code, float value)
{
    PC_EVENT event = {0};

    event.type = (uint16_t)type;
    event.code = code;
    event.value = value;
    pc_push_event(&stage.events, &event);
    step(1, 0.0f);
}

static void start(PC_GRAPHICS *g)
{
    memset(&state, 0, sizeof(state));
    state.start.open = true;
    CHECK(pc_load_drive_scene(&state, g, NULL));
    CHECK(pc_start_stage(&stage, &pc_drive_scene, &state));
    pc_draw_stage(&stage, 0.5f, g); /* a click needs the window's size */
}

static void stop(void)
{
    pc_stop_stage(&stage);
    pc_unload_drive_scene(&state);
}

/* The play's first second, as a picture: it tells the couriers apart. */
static void draw_woman(PC_GRAPHICS *g, const PC_IMAGE *target, bool reload,
                       PC_COLOR (*picture)[WIDTH])
{
    int x, y;

    start(g);
    if (reload) { /* while the man is chosen, then back to the woman */
        send(PC_EVENT_KEY_DOWN, 'd', 0.0f);
        pc_unload_drive_scene(&state);
        CHECK(pc_load_drive_scene(&state, g, NULL));
        send(PC_EVENT_KEY_DOWN, 'a', 0.0f);
    }
    send(PC_EVENT_KEY_DOWN, '\r', 0.0f);
    step(30, 0.0f);
    _pc_fill_ground(&state); /* a reload leaves the ground to bake */
    pc_draw_stage(&stage, 1.0f, g);
    for (y = 0; y < HEIGHT; y++) {
        for (x = 0; x < WIDTH; x++) {
            picture[y][x] = pc_get_image_pixel(target, x, y);
        }
    }
    stop();
}

static void test_reload(PC_GRAPHICS *g, const PC_IMAGE *target)
{
    static PC_COLOR fresh[HEIGHT][WIDTH], again[HEIGHT][WIDTH];

    draw_woman(g, target, false, fresh);
    draw_woman(g, target, true, again);
    CHECK(memcmp(fresh, again, sizeof(fresh)) == 0);
}

int main(void)
{
    static PC_WORLD before;
    PC_IMAGE *target = pc_create_image(WIDTH, HEIGHT);
    PC_GRAPHICS *g = pc_create_image_graphics(target);

    CHECK(g != NULL);
    start(g);
    CHECK(state.start.open && !state.start.man);
    before = state.world;
    send(PC_EVENT_KEY_DOWN, 'f', 0.0f);
    step(240, 0.0f);
    CHECK(memcmp(&before, &state.world, sizeof(before)) == 0);

    step(1, 1.0f);
    CHECK(state.start.man);
    send(PC_EVENT_KEY_DOWN, 'a', 0.0f);
    CHECK(!state.start.man);
    send(PC_EVENT_CLICK, 391, 191.0f); /* the man's portrait */
    CHECK(state.start.man && state.start.open);

    pc_unload_drive_scene(&state); /* as after a device reset */
    CHECK(pc_load_drive_scene(&state, g, NULL));
    CHECK(state.start.open && state.start.man);
    pc_draw_stage(&stage, 0.5f, g);

    send(PC_EVENT_KEY_DOWN, '\r', 0.0f);
    CHECK(!state.start.open && state.walker_art[0][0] != NULL);
    CHECK(state.world.players[0].walker.person.kind == PC_PERSON_COURIER_MAN);
    step(1, 0.0f);
    CHECK(!state.input.seat && pc_is_on_foot(&state.world.players[0]));
    stop();

    start(g); /* the mouse alone: the ENTER key */
    send(PC_EVENT_CLICK, 364, 331.0f);
    CHECK(!state.start.open);
    CHECK(state.world.players[0].walker.person.kind == PC_PERSON_COURIER_WOMAN);
    stop();

    test_reload(g, target);

    pc_destroy_graphics(g);
    pc_destroy_image(target);
    return report();
}
