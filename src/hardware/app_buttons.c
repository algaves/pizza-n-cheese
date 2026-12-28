/*
 * The gamepad's presses as keys, for the windows and for what is done once in
 * play (see app_events.c).
 */
#include <stdlib.h>

#include <SDL3/SDL.h>

#include "app_internal.h"
#include "bindings_internal.h"

/* window: what it is instead while a window is open, or 0 (pc/event.h). */
static void press_key(int code, int window)
{
    PC_EVENT pushed = {0};

    if (code != 0) {
        pushed.type = PC_EVENT_KEY_DOWN;
        pushed.code = code;
        pushed.value = (float)window;
        pc_push_event(&_pc_program.stage.events, &pushed);
    }
}

#define STICK_ON 16000 /* of 32767: past it, one press */
#define STICK_OFF 9000 /* and under it, the next may come */

/* The left stick as the keys that move in a window; in play they do nothing. */
void _pc_press_stick(int axis, int value)
{
    static int held[2]; /* -1, 0 or 1, across and down */
    const int down = axis == SDL_GAMEPAD_AXIS_LEFTY;
    int now;

    if (axis != SDL_GAMEPAD_AXIS_LEFTX && !down) {
        return;
    }
    now = value > STICK_ON    ? 1
          : value < -STICK_ON ? -1
          : abs(value) < STICK_OFF ? 0
                                         : held[down];
    if (now != held[down] && now != 0) {
        press_key(down ? (now > 0 ? 's' : 'w') : (now > 0 ? 'd' : 'a'), 0);
    }
    held[down] = now;
}

void _pc_press_button(int button)
{
    int code, window;

    _pc_get_button_codes(button, &code, &window);
    press_key(code, window);
}
