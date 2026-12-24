#include "sdl_internal.h"

#include <stdio.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

struct PC_WINDOW {
    SDL_Window *handle;
};

PC_WINDOW *pc_create_window(const char *title, int width, int height)
{
    PC_WINDOW *window = SDL_malloc(sizeof(*window));

    if (window != NULL) {
        SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE;

#ifdef __EMSCRIPTEN__
        flags |= SDL_WINDOW_FILL_DOCUMENT; /* follows the browser's size */
#endif
        window->handle = SDL_CreateWindow(title, width, height, flags);
        if (window->handle != NULL) {
            SDL_SetWindowMinimumSize(window->handle, 320, 240);
#ifdef __EMSCRIPTEN__
            /* SDL would take F11 from the browser, whose fullscreen works. */
            emscripten_run_script(
                "for (const type of ['keydown', 'keyup'])"
                "  window.addEventListener(type, function(e) {"
                "    if (e.code === 'F11') e.stopImmediatePropagation();"
                "  }, true);");
#endif
            return window;
        }
        SDL_free(window);
    }
    fprintf(stderr, "Failed to create the window: %s\n", SDL_GetError());
    return NULL;
}

void pc_destroy_window(PC_WINDOW *window)
{
    if (window != NULL) {
        SDL_DestroyWindow(window->handle);
        SDL_free(window);
    }
}

void pc_set_window_fullscreen(PC_WINDOW *window, bool fullscreen)
{
    if (!SDL_SetWindowFullscreen(window->handle, fullscreen)) {
        fprintf(stderr, "Cannot change fullscreen: %s\n", SDL_GetError());
    }
}

bool pc_is_window_fullscreen(const PC_WINDOW *window)
{
    return (SDL_GetWindowFlags(window->handle) & SDL_WINDOW_FULLSCREEN) != 0;
}

SDL_Window *_pc_get_window_handle(PC_WINDOW *window)
{
    return window->handle;
}
