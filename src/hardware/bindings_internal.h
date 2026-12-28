/* What bindings*.c share with each other and with the devices' files. */
#ifndef _PC_BINDINGS_INTERNAL_H
#define _PC_BINDINGS_INTERNAL_H

#include <SDL3/SDL.h>

#include "pc/bindings.h"

typedef struct _PC_BOUND {
    int key; /* SDL_Scancode */
    int pad; /* PC_PAD_BUTTON */
} _PC_BOUND;

/* bindings.c */
extern _PC_BOUND _pc_bound[PC_BINDING_COUNT];
extern const _PC_BOUND _pc_default_bound[PC_BINDING_COUNT];
/* The two Shifts are one key. */
int _pc_get_bound_scancode(int scancode);
bool _pc_is_reserved_key(int scancode);
bool _pc_is_bindable_button(int button);
/* The action of a key, or -1. */
int _pc_find_bound_key(int scancode);
/* Binds what was pressed to the awaited action, swapping, and saves. */
void _pc_bind(int scancode, int button);

/* bindings_file.c: loads from path, and saves there from now on. */
void _pc_use_bindings_file(const char *path);
void _pc_save_bindings(void);

/* bindings_press.c */
/*
 * True if the event was taken by an awaited binding and goes no farther. F11
 * and Alt+Enter never are.
 */
bool _pc_capture_event(const SDL_Event *event);
/* The code of the key's event for the scene, or 0 for none. */
int _pc_get_key_code(int scancode, int keycode);
/*
 * The same for a button: code, and in window what it is in a window if code is
 * an action's and it is also Enter or Back there; else 0.
 */
void _pc_get_button_codes(int button, int *code, int *window);

#endif
