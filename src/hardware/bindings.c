/* The one table of which key and button does each action. */
#include "bindings_internal.h"

#define DEFAULTS                                                   \
    {                                                              \
        {SDL_SCANCODE_W, PC_PAD_NONE},                             \
        {SDL_SCANCODE_S, PC_PAD_NONE},                             \
        {SDL_SCANCODE_A, PC_PAD_NONE},                             \
        {SDL_SCANCODE_D, PC_PAD_NONE},                             \
        {SDL_SCANCODE_SPACE, PC_PAD_SOUTH},                        \
        {SDL_SCANCODE_H, PC_PAD_LEFT_STICK},                       \
        {SDL_SCANCODE_Q, PC_PAD_NONE},                             \
        {SDL_SCANCODE_E, PC_PAD_NONE},                             \
        {SDL_SCANCODE_F, PC_PAD_NORTH},                            \
        {SDL_SCANCODE_LSHIFT, PC_PAD_EAST},                        \
        {SDL_SCANCODE_R, PC_PAD_WEST},                             \
        {SDL_SCANCODE_M, PC_PAD_BACK},                             \
        {SDL_SCANCODE_B, PC_PAD_LEFT_SHOULDER},                    \
        {SDL_SCANCODE_U, PC_PAD_RIGHT_STICK},                      \
    }

_PC_BOUND _pc_bound[PC_BINDING_COUNT] = DEFAULTS;
const _PC_BOUND _pc_default_bound[PC_BINDING_COUNT] = DEFAULTS;

static int awaited = -1;
static unsigned revision;

int _pc_get_bound_scancode(int scancode)
{
    return scancode == SDL_SCANCODE_RSHIFT ? SDL_SCANCODE_LSHIFT : scancode;
}

bool _pc_is_reserved_key(int scancode)
{
    switch (scancode) {
    case SDL_SCANCODE_ESCAPE:
    case SDL_SCANCODE_RETURN:
    case SDL_SCANCODE_KP_ENTER:
    case SDL_SCANCODE_BACKSPACE:
    case SDL_SCANCODE_LEFT:
    case SDL_SCANCODE_RIGHT:
    case SDL_SCANCODE_UP:
    case SDL_SCANCODE_DOWN:
    case SDL_SCANCODE_F11:
        return true;
    default:
        return false;
    }
}

bool _pc_is_bindable_button(int button)
{
    return (button >= PC_PAD_SOUTH && button <= PC_PAD_BACK) ||
           (button >= PC_PAD_LEFT_STICK && button <= PC_PAD_RIGHT_SHOULDER);
}

int _pc_find_bound_key(int scancode)
{
    int i;

    for (i = 0; i < PC_BINDING_COUNT; i++) {
        if (_pc_bound[i].key == _pc_get_bound_scancode(scancode)) {
            return i;
        }
    }
    return -1;
}

void _pc_bind(int scancode, int button)
{
    _PC_BOUND *bound = &_pc_bound[awaited];
    int i;

    for (i = 0; i < PC_BINDING_COUNT; i++) {
        if (scancode != 0 && _pc_bound[i].key == scancode) {
            _pc_bound[i].key = bound->key;
        }
        if (button >= 0 && _pc_bound[i].pad == button) {
            _pc_bound[i].pad = bound->pad;
        }
    }
    if (scancode != 0) {
        bound->key = scancode;
    }
    if (button >= 0) {
        bound->pad = button;
    }
    pc_cancel_binding();
    _pc_save_bindings();
}

PC_PAD_BUTTON pc_get_pad_button(PC_BINDING binding)
{
    return (PC_PAD_BUTTON)_pc_bound[binding].pad;
}

bool pc_is_pad_button_free(PC_PAD_BUTTON button)
{
    int i;

    for (i = 0; i < PC_BINDING_COUNT; i++) {
        if (_pc_bound[i].pad == (int)button) {
            return false;
        }
    }
    return true;
}

void pc_await_binding(PC_BINDING binding)
{
    awaited = binding;
    revision++;
}

int pc_get_awaited_binding(void)
{
    return awaited;
}

void pc_cancel_binding(void)
{
    awaited = -1;
    revision++;
}

void pc_reset_bindings(void)
{
    SDL_memcpy(_pc_bound, _pc_default_bound, sizeof(_pc_bound));
    pc_cancel_binding();
    _pc_save_bindings();
}

unsigned pc_get_bindings_revision(void)
{
    return revision;
}
