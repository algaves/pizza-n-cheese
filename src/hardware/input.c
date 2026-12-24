#include <SDL3/SDL.h>

#include "pc/input.h"
#include "input_internal.h"

void pc_install_input(void)
{
    _pc_install_gamepads();
}

void pc_uninstall_input(void)
{
    _pc_uninstall_gamepads();
}

void pc_handle_input_event(const union SDL_Event *event)
{
    switch (event->type) {
    case SDL_EVENT_JOYSTICK_ADDED:
    case SDL_EVENT_JOYSTICK_REMOVED:
    case SDL_EVENT_GAMEPAD_ADDED:
    case SDL_EVENT_GAMEPAD_REMOVED:
        _pc_refresh_gamepads();
        break;
    default:
        break;
    }
}

void pc_read_controls(PC_CONTROLS *controls)
{
    PC_CONTROLS keyboard, joystick;
    PC_GAMEPAD_STATE pad;

    _pc_read_keyboard(&keyboard);
    _pc_read_gamepad(&pad);
    pc_map_gamepad(&joystick, &pad);
    pc_combine_controls(controls, &keyboard, &joystick);
}
