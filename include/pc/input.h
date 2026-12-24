/*
 * Keyboard and gamepads through SDL. The first gamepad (else the first
 * joystick) is combined with the keyboard by pc_combine_controls. On Windows
 * SDL drives XInput and DirectInput devices; on Linux, evdev.
 */
#ifndef PC_INPUT_H
#define PC_INPUT_H

#include "pc/controls.h"

union SDL_Event;

/*
 * Loads assets/gamecontrollerdb.txt and opens gamepad and joystick support.
 * A failure there is reported and leaves the keyboard working, so there is
 * nothing for the caller to check.
 */
void pc_install_input(void);
void pc_uninstall_input(void);

/* Pass every event: opens and closes devices as they come and go. */
void pc_handle_input_event(const union SDL_Event *event);

/* Current keyboard and joystick state, combined. */
void pc_read_controls(PC_CONTROLS *controls);

#endif
