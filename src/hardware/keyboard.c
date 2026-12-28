#include <SDL3/SDL.h>

#include "bindings_internal.h"
#include "input_internal.h"

static bool is_held(const bool *keys, PC_BINDING binding)
{
    const int code = _pc_bound[binding].key;

    return keys[code] ||
           (code == SDL_SCANCODE_LSHIFT && keys[SDL_SCANCODE_RSHIFT]);
}

/* The keypad's + and - zoom too, while no action has them. */
static bool is_spare_held(const bool *keys, SDL_Scancode code)
{
    return keys[code] && _pc_find_bound_key(code) < 0;
}

/* By scancode: the keys keep their place on any layout. */
void _pc_read_keyboard(PC_CONTROLS *controls)
{
    const bool *keys = SDL_GetKeyboardState(NULL);

    controls->throttle = is_held(keys, PC_BIND_ACCELERATE) -
                         is_held(keys, PC_BIND_BRAKE);
    controls->steering =
        is_held(keys, PC_BIND_RIGHT) - is_held(keys, PC_BIND_LEFT);
    controls->handbrake = is_held(keys, PC_BIND_HANDBRAKE);
    controls->horn = is_held(keys, PC_BIND_HORN);
    controls->walk_x = controls->steering;
    controls->walk_y = controls->throttle;
    controls->sprint = is_held(keys, PC_BIND_RUN);
    /* - and = move between layouts, hence keys beside them or the keypad's. */
    controls->zoom = (is_held(keys, PC_BIND_ZOOM_IN) ||
                      is_spare_held(keys, SDL_SCANCODE_KP_PLUS)) -
                     (is_held(keys, PC_BIND_ZOOM_OUT) ||
                      is_spare_held(keys, SDL_SCANCODE_KP_MINUS));
}
