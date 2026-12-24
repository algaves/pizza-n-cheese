/* Driving demo. Usage: pizza-n-cheese [frames per second] */
#include <stdio.h>
#include <stdlib.h>

#include <allegro5/allegro.h>
#include <allegro5/allegro_image.h>
#include <allegro5/allegro_primitives.h>

#include "pc/render.h"
#include "pc/world.h"
#include "pc/timestep.h"

#define SCREEN_W 640
#define SCREEN_H 480
#define DEFAULT_FPS 60.0

static void must_init(bool ok, const char *what)
{
    if (!ok) {
        fprintf(stderr, "Failed to initialize: %s\n", what);
        exit(EXIT_FAILURE);
    }
}

static double parse_fps(int argc, char **argv)
{
    const double fps = argc > 1 ? strtod(argv[1], NULL) : DEFAULT_FPS;

    return fps >= 10.0 && fps <= 1000.0 ? fps : DEFAULT_FPS;
}

static PC_WORLD_INPUT read_input(void)
{
    ALLEGRO_KEYBOARD_STATE keys;
    PC_WORLD_INPUT input;

    al_get_keyboard_state(&keys);
    input.throttle = al_key_down(&keys, ALLEGRO_KEY_W) -
                     al_key_down(&keys, ALLEGRO_KEY_S);
    input.steering = al_key_down(&keys, ALLEGRO_KEY_D) -
                     al_key_down(&keys, ALLEGRO_KEY_A);
    input.handbrake = al_key_down(&keys, ALLEGRO_KEY_SPACE);

    return input;
}

/* Assets are copied next to the executable by the build. */
static ALLEGRO_BITMAP *load_asset_bitmap(const char *name)
{
    ALLEGRO_PATH *path = al_get_standard_path(ALLEGRO_RESOURCES_PATH);
    ALLEGRO_BITMAP *bitmap;

    al_append_path_component(path, "assets");
    al_set_path_filename(path, name);
    bitmap = al_load_bitmap(al_path_cstr(path, ALLEGRO_NATIVE_PATH_SEP));
    al_destroy_path(path);

    return bitmap;
}

int main(int argc, char **argv)
{
    ALLEGRO_DISPLAY *display;
    ALLEGRO_EVENT_QUEUE *queue;
    ALLEGRO_TIMER *timer;
    ALLEGRO_BITMAP *car_image;
    ALLEGRO_EVENT event;
    PC_WORLD game, previous;
    PC_TIMESTEP timestep = {0.0};
    double last_time;
    bool running = true;
    bool redraw = true;

    must_init(al_init(), "allegro");
    must_init(al_install_keyboard(), "keyboard");
    must_init(al_init_image_addon(), "image addon");
    must_init(al_init_primitives_addon(), "primitives addon");

    display = al_create_display(SCREEN_W, SCREEN_H);
    must_init(display != NULL, "display");
    queue = al_create_event_queue();
    must_init(queue != NULL, "event queue");
    timer = al_create_timer(1.0 / parse_fps(argc, argv));
    must_init(timer != NULL, "timer");

    /* The sprite is drawn at 1/24 of its size, so filter it with mipmaps. */
    al_set_new_bitmap_flags(ALLEGRO_MIN_LINEAR | ALLEGRO_MAG_LINEAR |
                            ALLEGRO_MIPMAP);
    car_image = load_asset_bitmap("car_image.png");
    must_init(car_image != NULL, "assets/car_image.png");

    al_set_window_title(display, "Pizza n' Cheese");
    al_register_event_source(queue, al_get_keyboard_event_source());
    al_register_event_source(queue, al_get_display_event_source(display));
    al_register_event_source(queue, al_get_timer_event_source(timer));

    pc_init_world(&game);
    previous = game;
    last_time = al_get_time();
    al_start_timer(timer);

    while (running) {
        al_wait_for_event(queue, &event);

        switch (event.type) {
        case ALLEGRO_EVENT_TIMER: {
            const double now = al_get_time();
            const PC_WORLD_INPUT input = read_input();
            int steps = pc_advance_timestep(&timestep,
                                             (now - last_time) * 1000.0);

            while (steps-- > 0) {
                previous = game;
                pc_step_world(&game, &input);
            }
            last_time = now;
            redraw = true;
            break;
        }
        case ALLEGRO_EVENT_KEY_DOWN:
            if (event.keyboard.keycode == ALLEGRO_KEY_ESCAPE) {
                running = false;
            }
            break;
        case ALLEGRO_EVENT_DISPLAY_CLOSE:
            running = false;
            break;
        default:
            break;
        }

        if (redraw && al_is_event_queue_empty(queue)) {
            pc_draw_world(&previous, &game, pc_get_timestep_alpha(&timestep),
                         car_image, SCREEN_W, SCREEN_H);
            al_flip_display();
            redraw = false;
        }
    }

    al_destroy_bitmap(car_image);
    al_destroy_timer(timer);
    al_destroy_event_queue(queue);
    al_destroy_display(display);

    return EXIT_SUCCESS;
}
