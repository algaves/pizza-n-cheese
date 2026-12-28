/*
 * The menu's windows, on the tests' city: by keys and by clicks, the world
 * waits behind them, and QUIT stops the stage. With a folder as argument it
 * saves a picture of each window there.
 */
#include <stdio.h>
#include <string.h>

#include "pc/bindings.h"
#include "pc/drive_scene.h"
#include "pc/image.h"

#include "check.h"
#include "drive_scene_internal.h"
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

/* In CONTROLS: what asks for a key, and the foot's two entries. */
static void test_rows(void)
{
    char name[8];

    state.menu.row = 0;
    state.menu.scroll = 0;
    keys("sd\r"); /* BRAKE has one key */
    CHECK(pc_get_awaited_binding() == PC_BIND_BRAKE);
    keys("s\x1b"); /* deaf while it waits */
    CHECK(state.menu.window == PC_MENU_CONTROLS && state.menu.row == 1);
    pc_cancel_binding();
    keys("sd\r"); /* STEER's second */
    CHECK(pc_get_awaited_binding() == PC_BIND_RIGHT);
    pc_cancel_binding();
    click(70, 98); /* a row asks too */
    CHECK(pc_get_awaited_binding() == PC_BIND_ACCELERATE);
    CHECK(strcmp(pc_get_key_name(PC_BIND_ACCELERATE, name, sizeof(name)),
                 "W") == 0);
    pc_cancel_binding();
    click(375, 284); /* DEFAULT */
    CHECK(state.menu.row == _PC_CONTROL_ROWS && state.menu.focus == 1);
    keys("a");
    CHECK(state.menu.focus == 0); /* BACK */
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

/* A lower button that is also an action is only Enter in a window. */
static void test_button_in_window(void)
{
    start(PC_MENU_NONE);
    keys("\x1b");
    send(PC_EVENT_KEY_DOWN, 'f', (float)'\r'); /* RESUME */
    CHECK(state.menu.window == PC_MENU_NONE && !state.input.seat);
    step(1);
    keys("\x1b");
    send(PC_EVENT_KEY_DOWN, 'm', (float)'\r');
    CHECK(state.menu.window == PC_MENU_NONE && !state.muted);
    send(PC_EVENT_KEY_DOWN, 'm', (float)'\r'); /* in play: the action */
    CHECK(state.muted);
    stop();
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
    keys("ssssssssssss"); /* the list follows the focus */
    CHECK(state.menu.row == 12);
    CHECK(state.menu.scroll == 12 - _PC_CONTROL_SHOWN + 1);
    keys("\r"); /* PAUSE is fixed */
    CHECK(pc_get_awaited_binding() < 0);
    send(PC_EVENT_ZOOM, 0, 1.0f);
    CHECK(state.menu.scroll == 12 - _PC_CONTROL_SHOWN);
    click(427, 92); /* the arrow up */
    CHECK(state.menu.scroll == 12 - _PC_CONTROL_SHOWN - 1);
    test_rows();
    keys("\b");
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

/* One scene, resized: the words are the same as if it had started so. */
static void test_resize(void)
{
    static const int sizes[2][2] = {{640, 480}, {1280, 720}};
    int size, window;

    start(PC_MENU_MAIN);
    for (size = 0; size < 2; size++) {
        for (window = PC_MENU_MAIN; window <= PC_MENU_QUIT; window++) {
            PC_IMAGE *used, *fresh;
            int pitch;

            state.menu.window = (PC_MENU_WINDOW)window;
            state.menu.focus = 0;
            state.menu.depth = 1;
            state.menu.focused[0] = 0;
            used = _pc_compose_menu(&state, sizes[size][0], sizes[size][1]);
            {
                /* Keep what has piled up, and compose with nothing loaded. */
                const PC_MENU kept = state.menu;

                memset(state.menu.pieces, 0, sizeof(state.menu.pieces));
                memset(state.menu.letters, 0, sizeof(state.menu.letters));
                state.menu.logo = NULL;
                state.menu.mark = NULL;
                state.menu.picture = NULL;
                fresh = _pc_compose_menu(&state, sizes[size][0],
                                         sizes[size][1]);
                _pc_unload_menu(&state);
                state.menu = kept;
            }
            CHECK(used != NULL && fresh != NULL);
            if (used != NULL && fresh != NULL) {
                CHECK(memcmp(pc_get_image_pixels(used, &pitch),
                             pc_get_image_pixels(fresh, &pitch),
                             4u * sizes[size][0] * sizes[size][1]) == 0);
            }
            pc_destroy_image(used);
            pc_destroy_image(fresh);
        }
    }
    stop();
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
    keys("\r");
    save(folder, "controls_waiting", width);
    pc_cancel_binding();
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
    test_button_in_window();
    test_options();
    test_main_and_quit();
    test_resize();
    if (argc > 1) {
        capture(argv[1], 640, 480);
        capture(argv[1], 1280, 720);
    }
    pc_destroy_graphics(graphics);
    pc_destroy_image(target);
    return report();
}
