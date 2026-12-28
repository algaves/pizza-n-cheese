#ifndef _PC_APP_BUTTONS_H
#define _PC_APP_BUTTONS_H

/* app_buttons.c: the gamepad's button and stick, pushed as keys. */

#include <SDL3/SDL.h>

void _pc_press_button(const SDL_GamepadButtonEvent *button);
void _pc_press_stick(const SDL_GamepadAxisEvent *axis);

#endif
