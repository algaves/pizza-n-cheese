/* The first gamepad, else the first joystick. */
#include <stdio.h>

#include <SDL3/SDL.h>

#include "pc/system.h"
#include "bindings_internal.h"
#include "input_internal.h"

/*
 * Buttons of a joystick without a gamepad mapping. Their positions differ
 * between devices: give the device a mapping in SDL_GAMECONTROLLERCONFIG to
 * choose.
 */
enum {
    FALLBACK_ACCELERATE,
    FALLBACK_BRAKE,
    FALLBACK_HANDBRAKE,
    FALLBACK_HORN
};

/* At most one of them is open. */
static SDL_Gamepad *gamepad;
static SDL_Joystick *joystick;

/*
 * The build downloads the file. Without it only the devices SDL knows itself
 * are gamepads.
 */
static void load_gamepad_mappings(void)
{
    char path[1024];

    if (!pc_get_asset_path(path, sizeof path, "gamecontrollerdb.txt")) {
        fprintf(stderr, "Path of the gamepad mappings is too long\n");
    } else if (SDL_AddGamepadMappingsFromFile(path) < 0) {
        fprintf(stderr, "No gamepad mappings from %s: %s\n", path,
                SDL_GetError());
    }
}

/* SDL sends ADDED events for the devices present now, which opens them. */
void _pc_install_gamepads(void)
{
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD | SDL_INIT_JOYSTICK)) {
        fprintf(stderr, "No joystick support, using the keyboard only: %s\n",
                SDL_GetError());
        return;
    }
    load_gamepad_mappings();
}

static void close_devices(void)
{
    SDL_CloseGamepad(gamepad);
    SDL_CloseJoystick(joystick);
    gamepad = NULL;
    joystick = NULL;
}

void _pc_uninstall_gamepads(void)
{
    close_devices();
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD | SDL_INIT_JOYSTICK);
}

void _pc_refresh_gamepads(void)
{
    int gamepads = 0, joysticks = 0;
    SDL_JoystickID *gamepad_ids = SDL_GetGamepads(&gamepads);
    SDL_JoystickID *joystick_ids = SDL_GetJoysticks(&joysticks);
    SDL_Gamepad *new_gamepad = NULL;
    SDL_Joystick *new_joystick = NULL;

    /* Open before closing: SDL counts references, so a kept device stays. */
    if (gamepads > 0) {
        new_gamepad = SDL_OpenGamepad(gamepad_ids[0]);
    } else if (joysticks > 0) {
        new_joystick = SDL_OpenJoystick(joystick_ids[0]);
    }
    if ((gamepads > 0 || joysticks > 0) && !new_gamepad && !new_joystick) {
        fprintf(stderr, "Cannot open the joystick: %s\n", SDL_GetError());
    }
    close_devices();
    gamepad = new_gamepad;
    joystick = new_joystick;

    SDL_free(gamepad_ids);
    SDL_free(joystick_ids);
}

/* -32768..32767 to -1..1; triggers only use the positive half. */
static float normalize_axis(Sint16 value)
{
    return value < -SDL_JOYSTICK_AXIS_MAX
               ? -1.0f
               : (float)value / SDL_JOYSTICK_AXIS_MAX;
}

static float gamepad_axis(SDL_GamepadAxis axis)
{
    return normalize_axis(SDL_GetGamepadAxis(gamepad, axis));
}

static bool gamepad_button(int button)
{
    return SDL_GetGamepadButton(gamepad, (SDL_GamepadButton)button);
}

static bool is_pressed(PC_BINDING binding)
{
    return gamepad_button(pc_get_pad_button(binding));
}

/* The buttons of the three held actions; see pc/bindings.h. */
static void read_buttons(PC_GAMEPAD_STATE *pad)
{
    pad->handbrake =
        is_pressed(PC_BIND_HANDBRAKE) ||
        (pc_is_pad_button_free(PC_PAD_RIGHT_SHOULDER) &&
         gamepad_button(PC_PAD_RIGHT_SHOULDER));
    pad->horn = is_pressed(PC_BIND_HORN);
    /* On foot the lower button runs too, while it is the handbrake's. */
    pad->sprint =
        is_pressed(PC_BIND_RUN) ||
        (pc_get_pad_button(PC_BIND_HANDBRAKE) == PC_PAD_SOUTH &&
         gamepad_button(PC_PAD_SOUTH));
}

/* Missing sticks and buttons read as 0. */
void _pc_read_gamepad(PC_GAMEPAD_STATE *pad)
{
    *pad = (PC_GAMEPAD_STATE){0};

    if (gamepad != NULL) {
        pad->steer = gamepad_axis(SDL_GAMEPAD_AXIS_LEFTX);
        /* Up is negative, and zooms in. */
        pad->zoom = -gamepad_axis(SDL_GAMEPAD_AXIS_RIGHTY);
        pad->accelerator = gamepad_axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
        pad->brake = gamepad_axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
        pad->walk_x = pad->steer;
        pad->walk_y = -gamepad_axis(SDL_GAMEPAD_AXIS_LEFTY);
        read_buttons(pad);
    } else if (joystick != NULL) {
        /*
         * shortcut: only axes 0 and 1 (walking), buttons and the hat (zoom), as the rest
         * position of other axes is unknown; map pedals and wheels with SDL_GAMECONTROLLERCONFIG.
         */
        pad->steer = normalize_axis(SDL_GetJoystickAxis(joystick, 0));
        pad->accelerator =
            SDL_GetJoystickButton(joystick, FALLBACK_ACCELERATE) ? 1.0f : 0.0f;
        pad->brake =
            SDL_GetJoystickButton(joystick, FALLBACK_BRAKE) ? 1.0f : 0.0f;
        pad->handbrake = SDL_GetJoystickButton(joystick, FALLBACK_HANDBRAKE);
        pad->horn = SDL_GetJoystickButton(joystick, FALLBACK_HORN);
        pad->walk_x = pad->steer;
        pad->walk_y = -normalize_axis(SDL_GetJoystickAxis(joystick, 1));
        pad->sprint = pad->handbrake; /* of no use on foot */
        {
            const Uint8 hat = SDL_GetJoystickHat(joystick, 0);

            pad->zoom = ((hat & SDL_HAT_UP) != 0) - ((hat & SDL_HAT_DOWN) != 0);
        }
    }
}
