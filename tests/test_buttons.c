/* The keys that the gamepad's buttons and left stick are pushed as. */
#include <SDL3/SDL_gamepad.h>

#include "app_internal.h"
#include "check.h"

struct _PC_PROGRAM _pc_program; /* in place of app.c's */

/* The key pushed since the last call, or 0. */
static int pushed(void)
{
    PC_EVENT event;

    if (!pc_pop_event(&_pc_program.stage.events, &event)) {
        return 0;
    }
    CHECK(event.type == PC_EVENT_KEY_DOWN);
    CHECK(event.value == 0.0f);
    return event.code;
}

static int button(int which)
{
    _pc_press_button(which);
    return pushed();
}

static int stick(int axis, int value)
{
    _pc_press_stick(axis, value);
    return pushed();
}

int main(void)
{
    CHECK(button(SDL_GAMEPAD_BUTTON_SOUTH) == '\r');
    CHECK(button(SDL_GAMEPAD_BUTTON_EAST) == '\b');
    CHECK(button(SDL_GAMEPAD_BUTTON_WEST) == 'r');
    CHECK(button(SDL_GAMEPAD_BUTTON_NORTH) == 'f');
    CHECK(button(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) == 'b');
    CHECK(button(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) == 0); /* handbrake */
    CHECK(button(SDL_GAMEPAD_BUTTON_BACK) == 'm');
    CHECK(button(SDL_GAMEPAD_BUTTON_RIGHT_STICK) == 'u');
    CHECK(button(SDL_GAMEPAD_BUTTON_LEFT_STICK) == 0); /* the horn */
    CHECK(button(SDL_GAMEPAD_BUTTON_START) == 'p');
    CHECK(button(SDL_GAMEPAD_BUTTON_DPAD_UP) == 'w');
    CHECK(button(SDL_GAMEPAD_BUTTON_DPAD_DOWN) == 's');
    CHECK(button(SDL_GAMEPAD_BUTTON_DPAD_LEFT) == 'a');
    CHECK(button(SDL_GAMEPAD_BUTTON_DPAD_RIGHT) == 'd');

    CHECK(stick(SDL_GAMEPAD_AXIS_LEFTX, 20000) == 'd');
    CHECK(stick(SDL_GAMEPAD_AXIS_LEFTX, 12000) == 0);
    CHECK(stick(SDL_GAMEPAD_AXIS_LEFTX, 20000) == 0); /* not let go */
    CHECK(stick(SDL_GAMEPAD_AXIS_LEFTX, 5000) == 0);
    CHECK(stick(SDL_GAMEPAD_AXIS_LEFTX, 20000) == 'd');
    CHECK(stick(SDL_GAMEPAD_AXIS_LEFTX, -20000) == 'a');
    CHECK(stick(SDL_GAMEPAD_AXIS_LEFTY, -32768) == 'w');
    CHECK(stick(SDL_GAMEPAD_AXIS_LEFTY, 32767) == 's');
    CHECK(stick(SDL_GAMEPAD_AXIS_RIGHTY, 32767) == 0);

    return report();
}
