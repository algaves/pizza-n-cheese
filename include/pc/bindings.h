/*
 * Which key and gamepad button does each action (the menu's CONTROLS window).
 * The window keys (Enter, keypad Enter, Esc, Backspace, the arrows, F11, the
 * gamepad's Start and directional pad), the sticks and the triggers are fixed.
 * src/hardware/bindings*.c; no SDL here.
 */
#ifndef PC_BINDINGS_H
#define PC_BINDINGS_H

#include <stdbool.h>
#include <stddef.h>

typedef enum PC_BINDING {
    PC_BIND_ACCELERATE,
    PC_BIND_BRAKE,
    PC_BIND_LEFT,
    PC_BIND_RIGHT,
    PC_BIND_HANDBRAKE,
    PC_BIND_HORN,
    PC_BIND_ZOOM_OUT,
    PC_BIND_ZOOM_IN,
    PC_BIND_SEAT, /* van, boat */
    PC_BIND_RUN,
    PC_BIND_REPAIR,
    PC_BIND_SOUND,
    PC_BIND_SAIL,
    PC_BIND_UNITS,
    PC_BINDING_COUNT
} PC_BINDING;

/* A gamepad's buttons that can be bound, numbered as SDL does. */
typedef enum PC_PAD_BUTTON {
    PC_PAD_NONE = -1, /* the action is a stick's or a trigger's */
    PC_PAD_SOUTH = 0,
    PC_PAD_EAST,
    PC_PAD_WEST,
    PC_PAD_NORTH,
    PC_PAD_BACK,
    PC_PAD_LEFT_STICK = 7,
    PC_PAD_RIGHT_STICK,
    PC_PAD_LEFT_SHOULDER,
    PC_PAD_RIGHT_SHOULDER
} PC_PAD_BUTTON;

/*
 * The name of the action's key on the layout in use, in capitals and ASCII,
 * cut to fit size. Returns name.
 */
const char *pc_get_key_name(PC_BINDING binding, char *name, size_t size);
PC_PAD_BUTTON pc_get_pad_button(PC_BINDING binding);
/* No action has it: the right shoulder is then a second handbrake. */
bool pc_is_pad_button_free(PC_PAD_BUTTON button);

/*
 * The next key or button pressed is bound to it, and whoever had that one gets
 * this action's in exchange. Esc, Start or a click leave it as it was, and any
 * button does where the action has none.
 */
void pc_await_binding(PC_BINDING binding);
int pc_get_awaited_binding(void); /* -1 for none */
void pc_cancel_binding(void);
/* The defaults back, and saved. */
void pc_reset_bindings(void);
/* Changes with every change above: what shows them is drawn again. */
unsigned pc_get_bindings_revision(void);

#endif
