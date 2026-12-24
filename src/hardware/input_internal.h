/* What input.c shares with keyboard.c and gamepad.c. */
#ifndef _PC_INPUT_INTERNAL_H
#define _PC_INPUT_INTERNAL_H

#include "pc/controls.h"

/* keyboard.c */
void _pc_read_keyboard(PC_CONTROLS *controls);

/* gamepad.c */
void _pc_install_gamepads(void);
void _pc_uninstall_gamepads(void);
/* Picks the device to read again; call when one is added or removed. */
void _pc_refresh_gamepads(void);
void _pc_read_gamepad(PC_GAMEPAD_STATE *pad);

#endif
