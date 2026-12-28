/*
 * The menu's windows, on the tests' city: by keys and by clicks, the world
 * waits behind them, and QUIT stops the stage. With a folder as argument it
 * saves a picture of each window there.
 */
#include <stdio.h>
#include <string.h>

#include "pc/drive_scene.h"
#include "pc/image.h"

#include "check.h"
#include "menu_internal.h"

static PC_STAGE stage;
static PC_DRIVE_SCENE state;
static PC_GRAPHICS *graphics;
static PC_IMAGE *target;

static void step(int count)
{
    static const PC_CONTROLS none;

    while (count-- > 0) {
        pc_step_stage(&stage, &none);
    }
}

static void send(int type, int code, float value)
{
    PC_EVENT event = {0};

    event.type = (uint16_t)type;
    event.code = code;
    event.value = value;
    pc_push_event(&stage.events, &event);
    step(1);
    pc_draw_stage(&stage, 1.0f, graphics);
}

static void keys(const char *codes)
{
    for (; *codes != '\0'; codes++) {
        send(PC_EVENT_KEY_DOWN, *codes, 0.0f);
    }
}

/* At a dot of the 480 x 360, in a 640 x 480 window. */
static void click(int x, int y)
{
    send(PC_EVENT_CLICK, x + 80, y + 60.0f);
}

static void start(PC_MENU_WINDOW window)
{
    memset(&state, 0, sizeof(state));
    state.menu.window = window;
    state.start.open = window != PC_MENU_NONE;
    CHECK(pc_load_drive_scene(&state, graphics, NULL));
    CHECK(pc_start_stage(&stage, &pc_drive_scene, &state));
    pc_draw_stage(&stage, 1.0f, graphics); /* a click needs the window's size */
}

static void stop(void)
{
    pc_stop_stage(&stage);
    pc_unload_drive_scene(&state);
}

static void test_pause(void)
{
    static PC_WORLD before;

    start(PC_MENU_NONE); /* zeroed: in play */
    step(30);
    before = state.world;
    step(1);
    CHECK(memcmp(&before, &state.world, sizeof(before)) != 0);

    keys("\b"); /* the gamepad's right face button, sprinting, is not Esc */
    CHECK(state.menu.window == PC_MENU_NONE);
    keys("\x1b");
    CHECK(state.menu.window == PC_MENU_PAUSE);
    before = state.world;
    step(240);
    CHECK(memcmp(&before, &state.world, sizeof(before)) == 0);
    keys("\x1b");
    CHECK(state.menu.window == PC_MENU_NONE);
    keys("p");
    CHECK(state.menu.window == PC_MENU_PAUSE);
    keys("p");
    CHECK(state.menu.window == PC_MENU_NONE);
    keys("p\r"); /* RESUME */
    CHECK(state.menu.window == PC_MENU_NONE);

    keys("ps\r"); /* OPTIONS, and back to the entry that opened it */
    CHECK(state.menu.window == PC_MENU_OPTIONS);
    keys("\b");
    CHECK(state.menu.window == PC_MENU_PAUSE && state.menu.focus == 1);
    keys("s\r");
    CHECK(state.menu.window == PC_MENU_CONTROLS);
    keys("ssssssssssss");
    CHECK(state.menu.scroll == _PC_CONTROL_ROWS - _PC_CONTROL_SHOWN);
    send(PC_EVENT_ZOOM, 0, 1.0f);
    CHECK(state.menu.scroll == _PC_CONTROL_ROWS - _PC_CONTROL_SHOWN - 1);
    click(427, 92); /* the arrow up */
    CHECK(state.menu.scroll == _PC_CONTROL_ROWS - _PC_CONTROL_SHOWN - 2);
    keys("\r"); /* BACK */
    CHECK(state.menu.window == PC_MENU_PAUSE);
    keys("s\r"); /* MAIN MENU, then PLAY goes on with the game */
    CHECK(state.menu.window == PC_MENU_MAIN);
    keys("\r");
    CHECK(state.menu.window == PC_MENU_NONE && !state.start.open);
    stop();
}

static void test_options(void)
{
    start(PC_MENU_MAIN);
    click(195, 183); /* OPTIONS */
    CHECK(state.menu.window == PC_MENU_OPTIONS);
    keys("aaa"); /* MASTER */
    CHECK(state.menu.quieter[0] == 3 && state.menu.quieter[1] == 0);
    keys("sad");
    CHECK(state.menu.channel == 1 && state.menu.quieter[1] == 0);
    click(180, 174); /* the knob's left */
    CHECK(state.menu.quieter[1] == 1);
    click(260, 80); /* the glass, at 4 */
    CHECK(state.menu.quieter[1] == 6);
    keys("ssd");
    CHECK(state.instrument.miles);
    keys("\r");
    CHECK(!state.instrument.miles);
    keys("sd");
    CHECK(state.muted);
    click(320, 179); /* ON */
    CHECK(!state.muted);
    keys("m");
    CHECK(state.muted);
    keys("sd"); /* FULL: no window here to fill */
    click(116, 259); /* CONTROLS, and back */
    CHECK(state.menu.window == PC_MENU_CONTROLS);
    keys("\x1b");
    CHECK(state.menu.window == PC_MENU_OPTIONS);
    click(116, 286); /* BACK */
    CHECK(state.menu.window == PC_MENU_MAIN && state.menu.focus == 1);
    stop();
}

static void test_main_and_quit(void)
{
    static PC_WORLD before;

    start(PC_MENU_MAIN);
    before = state.world;
    step(240);
    keys("fr");
    CHECK(memcmp(&before, &state.world, sizeof(before)) == 0);
    click(376, 309); /* the ESC key: asks, with NO ready */
    CHECK(state.menu.window == PC_MENU_QUIT && state.menu.focus == 1);
    keys("\r");
    CHECK(state.menu.window == PC_MENU_MAIN && stage.running);

    keys("\r"); /* PLAY: the courier, and back from there */
    CHECK(state.menu.window == PC_MENU_NONE && state.start.open);
    keys("\b");
    CHECK(state.menu.window == PC_MENU_MAIN);
    pc_unload_drive_scene(&state); /* as after a device reset */
    CHECK(pc_load_drive_scene(&state, graphics, NULL));
    keys("\r");
    keys("d\r");
    CHECK(!state.start.open && state.start.man);
    CHECK(state.walker_art[0][0] != NULL);

    keys("\x1bsss\r"); /* MAIN MENU */
    keys("ddd\r");     /* QUIT */
    CHECK(state.menu.window == PC_MENU_QUIT);
    click(183, 204); /* YES */
    CHECK(!stage.running);
    pc_unload_drive_scene(&state);
}

static void save(const char *folder, const char *name, int width)
{
    char path[1024];

    pc_draw_stage(&stage, 1.0f, graphics);
    snprintf(path, sizeof(path), "%s/%s_%d.png", folder, name, width);
    CHECK(pc_save_image(target, path));
}

static void capture(const char *folder, int width, int height)
{
    pc_destroy_graphics(graphics);
    pc_destroy_image(target);
    target = pc_create_image(width, height);
    graphics = pc_create_image_graphics(target);

    start(PC_MENU_MAIN);
    keys("m"); /* the first frame has no ground without a step */
    keys("m");
    save(folder, "main", width);
    keys("\x1b");
    save(folder, "quit", width);
    keys("\rd\r");
    save(folder, "options", width);
    keys("\bd\r");
    save(folder, "controls", width);
    keys("sssssss");
    save(folder, "controls_end", width);
    keys("\b\b");
    CHECK(state.menu.window == PC_MENU_QUIT);
    keys("\rad\r"); /* to PLAY, somewhere along the glass */
    state.menu.window = PC_MENU_NONE;
    save(folder, "courier", width);
    keys("\r");
    step(30);
    keys("p");
    save(folder, "pause", width);
    stop();
}

int main(int argc, char **argv)
{
    target = pc_create_image(640, 480);
    graphics = pc_create_image_graphics(target);
    CHECK(graphics != NULL);
    test_pause();
    test_options();
    test_main_and_quit();
    if (argc > 1) {
        capture(argv[1], 640, 480);
        capture(argv[1], 1280, 720);
    }
    pc_destroy_graphics(graphics);
    pc_destroy_image(target);
    return report();
}
