/*
 * What a press means: to an awaited binding, or else to the scene, whose
 * events carry fixed codes whatever is bound (w, a, s, d, f, r, m, b, u).
 */
#include "bindings_internal.h"

bool _pc_capture_event(const SDL_Event *event)
{
    const int awaited = pc_get_awaited_binding();

    if (awaited < 0) {
        return false;
    }
    if (event->type == SDL_EVENT_KEY_DOWN) {
        const int code = event->key.scancode;

        if (code == SDL_SCANCODE_F11 ||
            (code == SDL_SCANCODE_RETURN &&
             (event->key.mod & SDL_KMOD_ALT) != 0)) {
            return false;
        }
        if (code == SDL_SCANCODE_ESCAPE) {
            pc_cancel_binding();
        } else if (!event->key.repeat && code != SDL_SCANCODE_UNKNOWN &&
                   !_pc_is_reserved_key(code)) {
            _pc_bind(_pc_get_bound_scancode(code), PC_PAD_NONE);
        }
        return true;
    }
    if (event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        const int button = event->gbutton.button;

        /* Where only a key can go, any button gets out. */
        if (button == SDL_GAMEPAD_BUTTON_START ||
            _pc_bound[awaited].pad == PC_PAD_NONE) {
            pc_cancel_binding();
        } else if (_pc_is_bindable_button(button)) {
            _pc_bind(0, button);
        }
        return true;
    }
    if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        pc_cancel_binding();
        return true;
    }
    return event->type == SDL_EVENT_MOUSE_WHEEL;
}

/* What is done once in play, and the four that also move in a window. */
static int get_action_code(int binding)
{
    static const char codes[PC_BINDING_COUNT] = {
        [PC_BIND_ACCELERATE] = 'w', [PC_BIND_BRAKE] = 's',
        [PC_BIND_LEFT] = 'a',       [PC_BIND_RIGHT] = 'd',
        [PC_BIND_SEAT] = 'f',       [PC_BIND_REPAIR] = 'r',
        [PC_BIND_SOUND] = 'm',      [PC_BIND_SAIL] = 'b',
        [PC_BIND_UNITS] = 'u'};

    return codes[binding];
}

int _pc_get_key_code(int scancode, int keycode)
{
    const int binding = _pc_find_bound_key(scancode);

    switch (scancode) { /* the window keys */
    case SDL_SCANCODE_UP:
        return 'w';
    case SDL_SCANCODE_DOWN:
        return 's';
    case SDL_SCANCODE_LEFT:
        return 'a';
    case SDL_SCANCODE_RIGHT:
        return 'd';
    case SDL_SCANCODE_RETURN:
    case SDL_SCANCODE_KP_ENTER:
        return '\r';
    default:
        break;
    }
    if (binding >= 0) {
        return get_action_code(binding);
    }
    /* Esc and Backspace go back; P pauses while no action has it. */
    return keycode == SDLK_ESCAPE || keycode == SDLK_BACKSPACE ||
                   keycode == SDLK_P
               ? keycode
               : 0;
}

void _pc_get_button_codes(int button, int *code, int *window)
{
    int i, action = 0;

    for (i = 0; i < PC_BINDING_COUNT; i++) {
        /* The four that move are the sticks' and triggers'. */
        if (_pc_bound[i].pad == button) {
            action = get_action_code(i);
        }
    }
    *window = button == SDL_GAMEPAD_BUTTON_SOUTH        ? '\r'
              : button == SDL_GAMEPAD_BUTTON_EAST       ? '\b'
              : button == SDL_GAMEPAD_BUTTON_START      ? 'p'
              : button == SDL_GAMEPAD_BUTTON_DPAD_UP    ? 'w'
              : button == SDL_GAMEPAD_BUTTON_DPAD_DOWN  ? 's'
              : button == SDL_GAMEPAD_BUTTON_DPAD_LEFT  ? 'a'
              : button == SDL_GAMEPAD_BUTTON_DPAD_RIGHT ? 'd'
                                                        : 0;
    *code = action != 0 ? action : *window;
    if (action == 0) {
        *window = 0;
    }
}
