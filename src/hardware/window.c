#include "sdl_internal.h"

#include <stdio.h>

struct PC_WINDOW {
    SDL_Window *handle;
};

PC_WINDOW *pc_create_window(const char *title, int width, int height)
{
    PC_WINDOW *window = SDL_malloc(sizeof(*window));

    if (window != NULL) {
        window->handle = SDL_CreateWindow(title, width, height, 0);
        if (window->handle != NULL) {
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

SDL_Window *_pc_get_window_handle(PC_WINDOW *window)
{
    return window->handle;
}
