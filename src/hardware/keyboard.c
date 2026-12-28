#include <SDL3/SDL.h>

#include "input_internal.h"

/* By scancode: the keys keep their place on any layout. */
void _pc_read_keyboard(PC_CONTROLS *controls)
{
    const bool *keys = SDL_GetKeyboardState(NULL);

    controls->throttle = keys[SDL_SCANCODE_W] - keys[SDL_SCANCODE_S];
    controls->steering = keys[SDL_SCANCODE_D] - keys[SDL_SCANCODE_A];
    controls->handbrake = keys[SDL_SCANCODE_SPACE];
    controls->horn = keys[SDL_SCANCODE_H];
    controls->walk_x = controls->steering;
    controls->walk_y = controls->throttle;
    controls->sprint = keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT];
    /* Q and E, or the keypad's: - and = move between layouts. */
    controls->zoom =
        (keys[SDL_SCANCODE_E] || keys[SDL_SCANCODE_KP_PLUS]) -
        (keys[SDL_SCANCODE_Q] || keys[SDL_SCANCODE_KP_MINUS]);
}
