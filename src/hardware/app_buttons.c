/*
 * The gamepad's presses as keys, for the windows and for what is done once in
 * play (see app_events.c).
 */
#include <stdlib.h>

#include <SDL3/SDL.h>

#include "app_internal.h"
#include "app_buttons.h"

/*
 * What is done once, not held: the key that the button stands for, or 0. The
 * lower and right face buttons are also held in play, where the scene ignores
 * the keys they stand for.
 */
static int get_button_key(Uint8 button)
{
    switch (button) {
    case SDL_GAMEPAD_BUTTON_NORTH:
        return 'f';
    case SDL_GAMEPAD_BUTTON_SOUTH:
        return '\r';
    case SDL_GAMEPAD_BUTTON_EAST:
        return '\b'; /* back, in a window */
    case SDL_GAMEPAD_BUTTON_WEST:
        return 'r';
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
        return 'b';
    case SDL_GAMEPAD_BUTTON_BACK:
        return 'm';
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK:
        return 'u';
    case SDL_GAMEPAD_BUTTON_START:
        return 'p';
    case SDL_GAMEPAD_BUTTON_DPAD_UP:
        return 'w';
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
        return 's';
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

#define STICK_ON 16000 /* of 32767: past it, one press */
#define STICK_OFF 9000 /* and under it, the next may come */

/* The left stick as the keys that move in a window; in play they do nothing. */
void _pc_press_stick(const SDL_GamepadAxisEvent *axis)
{
    static int held[2]; /* -1, 0 or 1, across and down */
    const int down = axis->axis == SDL_GAMEPAD_AXIS_LEFTY;
    int now;

    if (axis->axis != SDL_GAMEPAD_AXIS_LEFTX && !down) {
        return;
    }
    now = axis->value > STICK_ON    ? 1
          : axis->value < -STICK_ON ? -1
          : abs(axis->value) < STICK_OFF ? 0
                                         : held[down];
    if (now != held[down] && now != 0) {
        press_key(down ? (now > 0 ? 's' : 'w') : (now > 0 ? 'd' : 'a'));
    }
    held[down] = now;
}

void _pc_press_button(const SDL_GamepadButtonEvent *button)
{
    press_key(get_button_key(button->button));
}
