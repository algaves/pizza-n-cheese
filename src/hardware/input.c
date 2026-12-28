#include <SDL3/SDL.h>

#include <stdio.h>

#include "pc/input.h"
#include "bindings_internal.h"
#include "input_internal.h"

/* Where the desktop keeps the bindings; on the web it lasts the session. */
static void load_bindings(void)
{
    char *folder = SDL_GetPrefPath("algaves", "pizza-n-cheese");
    char path[1024];

    if (folder != NULL &&
        (size_t)snprintf(path, sizeof(path), "%scontrols.txt", folder) <
            sizeof(path)) {
        _pc_use_bindings_file(path);
    }
    SDL_free(folder);
}

void pc_install_input(void)
{
    load_bindings();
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
