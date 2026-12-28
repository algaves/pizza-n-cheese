/* SDL's event callback; see app.c. */
#define SDL_MAIN_USE_CALLBACKS
#define SDL_MAIN_NOIMPL /* app.c has main */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <stdio.h>

#include "app_internal.h"
#include "sdl_internal.h"
#include "pc/input.h"
#include "pc/system.h"

/* What is done once, not held: the key that the button stands for, or 0. */
static int get_button_key(Uint8 button)
{
    switch (button) {
    case SDL_GAMEPAD_BUTTON_NORTH:
        return 'f';
    case SDL_GAMEPAD_BUTTON_SOUTH:
        return '\r';
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
        return 'a';
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
        return 'd';
    default:
        return 0;
    }
}

static void press_key(int code)
{
    PC_EVENT pushed = {0};

    if (code != 0) {
        pushed.type = PC_EVENT_KEY_DOWN;
        pushed.code = code;
        pc_push_event(&_pc_program.stage.events, &pushed);
    }
}

/* The textures went with the device: load everything the app loaded again. */
static bool reload_app(void)
{
    PC_APP *app = &_pc_program.app;

    _pc_unload_counter();
    if (app->unload != NULL) {
        app->unload(app->state);
    }
    if (app->load != NULL &&
        !app->load(app->state, _pc_program.graphics, _pc_program.audio)) {
        return false;
    }
    _pc_program.last_time = pc_get_time(); /* loading is not simulated */
    return true;
}

SDL_AppResult SDL_AppEvent(void *appstate, SDL_Event *event)
{
    (void)appstate;
    pc_handle_input_event(event);

    if (event->type == SDL_EVENT_QUIT) {
        return SDL_APP_SUCCESS;
    }
    if (event->type == SDL_EVENT_RENDER_DEVICE_LOST) {
        fprintf(stderr, "The graphics device was lost.\n");
        return SDL_APP_FAILURE;
    }
    if (event->type == SDL_EVENT_RENDER_DEVICE_RESET && !reload_app()) {
        fprintf(stderr, "Cannot reload after the graphics device reset.\n");
        return SDL_APP_FAILURE;
    }
    if (event->type == SDL_EVENT_MOUSE_WHEEL) {
        PC_EVENT pushed = {0};

        pushed.type = PC_EVENT_ZOOM;
        pushed.value = event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED
                           ? -event->wheel.y
                           : event->wheel.y;
        pc_push_event(&_pc_program.stage.events, &pushed);
    }
    if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
        event->button.button == SDL_BUTTON_LEFT) {
        SDL_Event at = *event; /* in the renderer's pixels */
        PC_EVENT pushed = {0};

        SDL_ConvertEventToRenderCoordinates(
            _pc_get_graphics_renderer(_pc_program.graphics), &at);
        pushed.type = PC_EVENT_CLICK;
        pushed.code = (int32_t)at.button.x;
        pushed.value = at.button.y;
        pc_push_event(&_pc_program.stage.events, &pushed);
    }
    if (event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        press_key(get_button_key(event->gbutton.button));
    }
    if (event->type == SDL_EVENT_KEY_DOWN || event->type == SDL_EVENT_KEY_UP) {
        SDL_Keycode key = event->key.key;

        if (key == SDLK_ESCAPE) {
            return SDL_APP_SUCCESS;
        }
        if (key == SDLK_F11 ||
            (key == SDLK_RETURN && (event->key.mod & SDL_KMOD_ALT) != 0)) {
#ifndef __EMSCRIPTEN__ /* a refused request leaves the page's canvas stuck */
            if (event->type == SDL_EVENT_KEY_DOWN && !event->key.repeat) {
                pc_set_window_fullscreen(
                    _pc_program.window,
                    !pc_is_window_fullscreen(_pc_program.window));
            }
#endif
            return SDL_APP_CONTINUE;
        }
        /* These have keycodes of 128 or more, or none below: stand in. */
        if (key == SDLK_LEFT) {
            key = 'a';
        } else if (key == SDLK_RIGHT) {
            key = 'd';
        } else if (key == SDLK_KP_ENTER) {
            key = '\r';
        }
        if (!event->key.repeat && key != SDLK_UNKNOWN && key < 128) {
            PC_EVENT pushed = {0};

            pushed.type = event->type == SDL_EVENT_KEY_DOWN
                              ? PC_EVENT_KEY_DOWN
                              : PC_EVENT_KEY_UP;
            pushed.code = (int32_t)key;
            pc_push_event(&_pc_program.stage.events, &pushed);
        }
    }
    return SDL_APP_CONTINUE;
}
