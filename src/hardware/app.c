/* SDL's main callbacks; see pc/app.h for the order of things. */
#define SDL_MAIN_USE_CALLBACKS
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pc/app.h"
#include "pc/audio.h"
#include "pc/input.h"
#include "pc/system.h"
#include "pc/timestep.h"
#include "pc/window.h"

/* Static, so SDL_AppQuit finds zeros for whatever never started. */
static struct {
    PC_APP app;
    PC_WINDOW *window;
    PC_GRAPHICS *graphics;
    PC_AUDIO *audio;
    PC_STAGE stage;
    PC_TIMESTEP timestep;
    double last_time;
    bool input_installed, load_called, stage_started;
} program;

static bool parse_arguments(PC_APP *app, int argc, char **argv)
{
    int i;

    for (i = 1; i < argc; i++) {
        char *end;
        const double fps = strtod(argv[i], &end);

        if (strcmp(argv[i], "--renderer=cpu") == 0) {
            app->renderer = PC_RENDERER_CPU;
        } else if (strcmp(argv[i], "--renderer=gpu") == 0) {
            app->renderer = PC_RENDERER_GPU;
        } else if (end != argv[i] && *end == '\0' && fps >= 10.0 &&
                   fps <= 1000.0) {
            app->fps = fps;
        } else {
            fprintf(stderr,
                    "Usage: %s [fps (10..1000)] [--renderer=cpu|gpu]\n",
                    argv[0]);
            return false;
        }
    }
    return true;
}

SDL_AppResult SDL_AppInit(void **appstate, int argc, char **argv)
{
    PC_APP *app = &program.app;
    const char *name;

    (void)appstate;
    app->width = 640;
    app->height = 480;
    app->fps = 60.0;
    app->renderer = PC_DEFAULT_RENDERER;

    if (!parse_arguments(app, argc, argv) || !pc_install_system() ||
        !pc_configure_app(app, argc, argv) || app->scene == NULL) {
        return SDL_APP_FAILURE;
    }

    program.window = pc_create_window(app->title, app->width, app->height);
    if (program.window == NULL) {
        return SDL_APP_FAILURE;
    }
    program.graphics = pc_create_graphics(program.window, app->renderer);
    if (program.graphics == NULL) {
        return SDL_APP_FAILURE;
    }
    name = pc_get_graphics_name(program.graphics);
    printf("Renderer: %s\n", name);
    if (app->renderer == PC_RENDERER_GPU && strcmp(name, "software") == 0) {
        fprintf(stderr, "No GPU renderer: drawing with the CPU.\n");
    }

    pc_install_input();
    program.input_installed = true;
    program.audio = pc_create_audio();

    program.load_called = true;
    if (app->load != NULL &&
        !app->load(app->state, program.graphics, program.audio)) {
        return SDL_APP_FAILURE;
    }
    program.stage_started =
        pc_start_stage(&program.stage, app->scene, app->state);
    if (!program.stage_started) {
        return SDL_APP_FAILURE;
    }

#ifndef __EMSCRIPTEN__ /* there the browser sets the frame rate */
    {
        char rate[32];

        snprintf(rate, sizeof(rate), "%f", app->fps);
        SDL_SetHint(SDL_HINT_MAIN_CALLBACK_RATE, rate);
    }
#endif
    program.last_time = pc_get_time(); /* loading is not simulated */
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void *appstate, SDL_Event *event)
{
    (void)appstate;
    pc_handle_input_event(event);

    if (event->type == SDL_EVENT_QUIT) {
        return SDL_APP_SUCCESS;
    }
    if (event->type == SDL_EVENT_KEY_DOWN || event->type == SDL_EVENT_KEY_UP) {
        const SDL_Keycode key = event->key.key;

        if (key == SDLK_ESCAPE) {
            return SDL_APP_SUCCESS;
        }
        if (!event->key.repeat && key != SDLK_UNKNOWN && key < 128) {
            PC_EVENT pushed = {0};

            pushed.type = event->type == SDL_EVENT_KEY_DOWN
                              ? PC_EVENT_KEY_DOWN
                              : PC_EVENT_KEY_UP;
            pushed.code = (int32_t)key;
            pc_push_event(&program.stage.events, &pushed);
        }
    }
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void *appstate)
{
    const double now = pc_get_time();
    PC_CONTROLS input;
    int steps;

    (void)appstate;
    pc_read_controls(&input);
    steps = pc_advance_timestep(&program.timestep,
                                (now - program.last_time) * 1000.0);
    program.last_time = now;
    while (steps-- > 0 && program.stage.running) {
        pc_step_stage(&program.stage, &input);
    }
    if (!program.stage.running) {
        return SDL_APP_SUCCESS;
    }

    pc_set_graphics_view(program.graphics, NULL);
    pc_draw_stage(&program.stage, pc_get_timestep_alpha(&program.timestep),
                  program.graphics);
    pc_present_graphics(program.graphics);
    return SDL_APP_CONTINUE;
}

void SDL_AppQuit(void *appstate, SDL_AppResult result)
{
    (void)appstate;
    (void)result;
    if (program.stage_started) {
        pc_stop_stage(&program.stage);
    }
    if (program.load_called && program.app.unload != NULL) {
        program.app.unload(program.app.state);
    }
    pc_destroy_audio(program.audio);
    if (program.input_installed) {
        pc_uninstall_input();
    }
    if (program.graphics != NULL) {
        pc_destroy_graphics(program.graphics);
    }
    pc_destroy_window(program.window);
    pc_uninstall_system();
}
