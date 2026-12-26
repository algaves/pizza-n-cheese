/* SDL's main callbacks; see pc/app.h for the order of things. */
#define SDL_MAIN_USE_CALLBACKS
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <stdio.h>

#include "app_internal.h"
#include "pc/input.h"
#include "pc/system.h"

struct _PC_PROGRAM _pc_program;

SDL_AppResult SDL_AppInit(void **appstate, int argc, char **argv)
{
    PC_APP *app = &_pc_program.app;
    const char *name;

    (void)appstate;
    app->width = 640;
    app->height = 480;
    app->fps = 60.0;
    app->renderer = PC_DEFAULT_RENDERER;

    if (!_pc_parse_arguments(app, argc, argv) || !pc_install_system() ||
        !pc_configure_app(app) || app->scene == NULL) {
        return SDL_APP_FAILURE;
    }

    _pc_program.window = pc_create_window(app->title, app->width, app->height);
    if (_pc_program.window == NULL) {
        return SDL_APP_FAILURE;
    }
    if (app->fullscreen) {
        pc_set_window_fullscreen(_pc_program.window, true);
    }
    _pc_program.graphics =
        pc_create_graphics(_pc_program.window, app->renderer);
    if (_pc_program.graphics == NULL) {
        return SDL_APP_FAILURE;
    }
    name = pc_get_graphics_name(_pc_program.graphics);
    printf("Renderer: %s\n", name);
    if (app->renderer == PC_RENDERER_GPU && strcmp(name, "software") == 0) {
        fprintf(stderr, "No GPU renderer: drawing with the CPU.\n");
    }

    pc_install_input();
    _pc_program.input_installed = true;
    _pc_program.audio = pc_create_audio();

    _pc_program.load_called = true;
    if (app->load != NULL &&
        !app->load(app->state, _pc_program.graphics, _pc_program.audio)) {
        return SDL_APP_FAILURE;
    }
    _pc_program.stage_started =
        pc_start_stage(&_pc_program.stage, app->scene, app->state);
    if (!_pc_program.stage_started) {
        return SDL_APP_FAILURE;
    }

#ifndef __EMSCRIPTEN__ /* there the browser sets the frame rate */
    {
        char rate[32];

        snprintf(rate, sizeof(rate), "%f", app->fps);
        SDL_SetHint(SDL_HINT_MAIN_CALLBACK_RATE, rate);
    }
#endif
    _pc_program.last_time = pc_get_time(); /* loading is not simulated */
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void *appstate)
{
    const double now = pc_get_time();
    PC_CONTROLS input;
    int steps;

    (void)appstate;
    pc_read_controls(&input);
    steps = pc_advance_timestep(&_pc_program.timestep,
                                (now - _pc_program.last_time) * 1000.0);
    _pc_program.last_time = now;
    while (steps-- > 0 && _pc_program.stage.running) {
        pc_step_stage(&_pc_program.stage, &input);
    }
    if (!_pc_program.stage.running) {
        return SDL_APP_SUCCESS;
    }

    pc_set_graphics_view(_pc_program.graphics, NULL);
    pc_draw_stage(&_pc_program.stage,
                  pc_get_timestep_alpha(&_pc_program.timestep),
                  _pc_program.graphics);
    _pc_draw_counter(_pc_program.graphics);
    pc_present_graphics(_pc_program.graphics);
    /* With the present: the CPU renderer draws what was queued there. */
    _pc_count_frame(now, pc_get_time());
    return SDL_APP_CONTINUE;
}

void SDL_AppQuit(void *appstate, SDL_AppResult result)
{
    (void)appstate;
    (void)result;
    if (_pc_program.stage_started) {
        pc_stop_stage(&_pc_program.stage);
    }
    if (_pc_program.load_called && _pc_program.app.unload != NULL) {
        _pc_program.app.unload(_pc_program.app.state);
    }
    pc_destroy_audio(_pc_program.audio);
    if (_pc_program.input_installed) {
        pc_uninstall_input();
    }
    _pc_unload_counter();
    if (_pc_program.graphics != NULL) {
        pc_destroy_graphics(_pc_program.graphics);
    }
    pc_destroy_window(_pc_program.window);
    pc_uninstall_system();
}
