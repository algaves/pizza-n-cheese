/*
 * Reads the keyboard and joysticks through Allegro. The first gamepad (else
 * the first joystick) is combined with the keyboard by pc_combine_controls;
 * its triggers are delivered as 0 at rest to 1, even if the device rests
 * at -1.
 * On Windows Allegro drives
 * both XInput and DirectInput devices; on Linux, evdev.
 */
#ifndef PC_INPUT_H
#define PC_INPUT_H

#include <stdbool.h>

#include "pc/controls.h"

struct ALLEGRO_EVENT_QUEUE;
union ALLEGRO_EVENT;

/*
 * Installs keyboard and joystick support and loads
 * assets/gamecontrollerdb.txt if present. Returns false only without a
 * keyboard: a missing joystick is not an error.
 */
bool pc_install_input(void);

/* Keyboard and joystick events, including hot plugging. */
void pc_register_input_events(struct ALLEGRO_EVENT_QUEUE *queue);

/* Pass every event; reconfigures the joysticks when one comes or goes. */
void pc_handle_input_event(const union ALLEGRO_EVENT *event);

/* Current keyboard and joystick state, combined. */
void pc_read_controls(PC_CONTROLS *controls);

#endif
