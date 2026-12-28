/*
 * Rebinding: what a press gives the scene, awaiting and swapping, DEFAULT and
 * the file. It writes only to the file named here, in the working folder.
 */
#include <stdio.h>
#include <string.h>

#include "bindings_internal.h"

#include "check.h"

#define PATH "test_bindings.txt"

static bool key(int scancode, int mod)
{
    SDL_Event event = {0};

    event.type = SDL_EVENT_KEY_DOWN;
    event.key.scancode = (SDL_Scancode)scancode;
    event.key.mod = (SDL_Keymod)mod;
    return _pc_capture_event(&event);
}

static bool button(int which)
{
    SDL_Event event = {0};

    event.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    event.gbutton.button = (Uint8)which;
    return _pc_capture_event(&event);
}

static int code_of(int scancode)
{
    return _pc_get_key_code(scancode, (int)SDL_GetKeyFromScancode(
                                          (SDL_Scancode)scancode,
                                          SDL_KMOD_NONE, false));
}

static int code_of_button(int which, int *window)
{
    int code, in_window;

    _pc_get_button_codes(which, &code, &in_window);
    if (window != NULL) {
        *window = in_window;
    }
    return code;
}

static bool is_default(void)
{
    return memcmp(_pc_bound, _pc_default_bound, sizeof(_pc_bound)) == 0;
}

static void write_file(const char *text)
{
    FILE *file = fopen(PATH, "wb");

    CHECK(file != NULL);
    if (file != NULL) {
        fputs(text, file);
        fclose(file);
    }
}

static void test_codes(void)
{
    CHECK(code_of(SDL_SCANCODE_W) == 'w' && code_of(SDL_SCANCODE_UP) == 'w');
    CHECK(code_of(SDL_SCANCODE_R) == 'r' && code_of(SDL_SCANCODE_F) == 'f');
    CHECK(code_of(SDL_SCANCODE_H) == 0 && code_of(SDL_SCANCODE_Z) == 0);
    CHECK(code_of(SDL_SCANCODE_P) == 'p');
    CHECK(code_of(SDL_SCANCODE_ESCAPE) == 27);
    CHECK(code_of(SDL_SCANCODE_BACKSPACE) == '\b');
    CHECK(code_of(SDL_SCANCODE_KP_ENTER) == '\r');
}

static void test_keys(void)
{
    const unsigned before = pc_get_bindings_revision();
    char name[12];

    CHECK(!key(SDL_SCANCODE_J, 0)); /* nothing awaits */
    pc_await_binding(PC_BIND_REPAIR);
    CHECK(pc_get_bindings_revision() != before);
    CHECK(!key(SDL_SCANCODE_F11, 0));
    CHECK(!key(SDL_SCANCODE_RETURN, SDL_KMOD_LALT));
    CHECK(key(SDL_SCANCODE_RETURN, 0) && key(SDL_SCANCODE_UP, 0));
    CHECK(pc_get_awaited_binding() == PC_BIND_REPAIR && is_default());
    CHECK(key(SDL_SCANCODE_ESCAPE, 0));
    CHECK(pc_get_awaited_binding() < 0 && is_default());

    pc_await_binding(PC_BIND_REPAIR);
    CHECK(key(SDL_SCANCODE_J, 0));
    CHECK(pc_get_awaited_binding() < 0);
    CHECK(code_of(SDL_SCANCODE_J) == 'r' && code_of(SDL_SCANCODE_R) == 0);
    CHECK(strcmp(pc_get_key_name(PC_BIND_REPAIR, name, sizeof(name)), "J") ==
          0);

    pc_await_binding(PC_BIND_HORN); /* a taken key swaps */
    CHECK(key(SDL_SCANCODE_J, 0));
    CHECK(code_of(SDL_SCANCODE_J) == 0 && code_of(SDL_SCANCODE_H) == 'r');

    pc_await_binding(PC_BIND_HORN); /* P no longer pauses */
    CHECK(key(SDL_SCANCODE_P, 0));
    CHECK(code_of(SDL_SCANCODE_P) == 0);

    pc_await_binding(PC_BIND_SAIL); /* the two Shifts are one */
    CHECK(key(SDL_SCANCODE_RSHIFT, 0));
    CHECK(code_of(SDL_SCANCODE_LSHIFT) == 'b');
    CHECK(_pc_bound[PC_BIND_RUN].key == SDL_SCANCODE_B);
    CHECK(strcmp(pc_get_key_name(PC_BIND_SAIL, name, sizeof(name)),
                 "SHIFT") == 0);
    pc_reset_bindings();
    CHECK(is_default());
}

static void test_buttons(void)
{
    _PC_BOUND kept[PC_BINDING_COUNT];
    int window;

    CHECK(code_of_button(SDL_GAMEPAD_BUTTON_SOUTH, &window) == '\r');
    CHECK(window == 0);
    pc_await_binding(PC_BIND_SEAT);
    CHECK(button(SDL_GAMEPAD_BUTTON_DPAD_UP));
    CHECK(pc_get_awaited_binding() == PC_BIND_SEAT);
    CHECK(button(SDL_GAMEPAD_BUTTON_SOUTH));
    CHECK(pc_get_pad_button(PC_BIND_SEAT) == PC_PAD_SOUTH);
    CHECK(pc_get_pad_button(PC_BIND_HANDBRAKE) == PC_PAD_NORTH);
    CHECK(code_of_button(SDL_GAMEPAD_BUTTON_SOUTH, &window) == 'f');
    CHECK(window == '\r');
    CHECK(code_of_button(SDL_GAMEPAD_BUTTON_NORTH, NULL) == 0);

    memcpy(kept, _pc_bound, sizeof(kept));
    pc_await_binding(PC_BIND_ACCELERATE); /* a trigger's: B gets out */
    CHECK(button(SDL_GAMEPAD_BUTTON_EAST));
    CHECK(pc_get_awaited_binding() < 0);
    pc_await_binding(PC_BIND_REPAIR);
    CHECK(button(SDL_GAMEPAD_BUTTON_START)); /* and Start anywhere */
    CHECK(pc_get_awaited_binding() < 0);
    CHECK(memcmp(kept, _pc_bound, sizeof(kept)) == 0);

    CHECK(pc_is_pad_button_free(PC_PAD_RIGHT_SHOULDER));
    pc_await_binding(PC_BIND_REPAIR);
    CHECK(button(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER));
    CHECK(!pc_is_pad_button_free(PC_PAD_RIGHT_SHOULDER));
    CHECK(pc_is_pad_button_free(PC_PAD_WEST));
    pc_reset_bindings();
    CHECK(is_default());
}

static void test_file(void)
{
    static const char *const bad[] = {
        "", "junk", "pizza-n-cheese controls 1\n26 -1\n"};
    _PC_BOUND kept[PC_BINDING_COUNT];
    char text[1024], changed[1100];
    size_t length, i;
    char *saved;

    remove(PATH);
    _pc_use_bindings_file(PATH);
    CHECK(is_default());
    pc_await_binding(PC_BIND_HORN);
    CHECK(key(SDL_SCANCODE_J, 0));
    memcpy(kept, _pc_bound, sizeof(kept));
    saved = SDL_LoadFile(PATH, &length);
    CHECK(saved != NULL && length < sizeof(text));
    if (saved == NULL || length >= sizeof(text)) {
        return;
    }
    memcpy(text, saved, length + 1);
    SDL_free(saved);
    _pc_use_bindings_file(PATH);
    CHECK(memcmp(kept, _pc_bound, sizeof(kept)) == 0);

    for (i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        write_file(bad[i]);
        _pc_use_bindings_file(PATH);
        CHECK(is_default());
    }
    snprintf(changed, sizeof(changed), "%sextra\n", text);
    write_file(changed);
    _pc_use_bindings_file(PATH);
    CHECK(is_default());
    /* The horn's line (J, left stick) out of range, reserved and repeated. */
    {
        static const char *const lines[] = {"99999 7\n", "41 7\n", "26 7\n",
                                            "13 40\n", "13 0\n"};
        char *horn = strstr(text, "\n13 7\n");

        CHECK(horn != NULL);
        for (i = 0; horn != NULL && i < sizeof(lines) / sizeof(lines[0]);
             i++) {
            snprintf(changed, sizeof(changed), "%.*s%s%s",
                     (int)(horn + 1 - text), text, lines[i], horn + 6);
            write_file(changed);
            _pc_use_bindings_file(PATH);
            CHECK(is_default());
        }
    }
    remove(PATH);
}

int main(void)
{
    test_codes();
    test_keys();
    test_buttons();
    test_file();
    return report();
}
