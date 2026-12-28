/* The names that the keys are written with. */
#include <stdio.h>

#include "bindings_internal.h"

const char *pc_get_key_name(PC_BINDING binding, char *name, size_t size)
{
    const SDL_Scancode code = (SDL_Scancode)_pc_bound[binding].key;
    const char *full = SDL_GetKeyName(
        SDL_GetKeyFromScancode(code, SDL_KMOD_NONE, false));
    const char *prefix = "";
    size_t i;

    /* The fonts are ASCII: a layout's own letters give the key's place. */
    for (i = 0; full[i] != '\0'; i++) {
        if ((unsigned char)full[i] > 126) {
            full = SDL_GetScancodeName(code);
            break;
        }
    }
    if (full[0] == '\0') {
        full = SDL_GetScancodeName(code);
    }
    if (code == SDL_SCANCODE_LSHIFT) {
        full = "SHIFT";
    } else if (SDL_strncmp(full, "Left ", 5) == 0) {
        full += 5;
    } else if (SDL_strncmp(full, "Keypad ", 7) == 0) {
        full += 7;
        prefix = "KP ";
    } else if (SDL_strncmp(full, "Right ", 6) == 0) {
        full += 6;
        prefix = "R";
    }
    snprintf(name, size, "%s%s", prefix, full);
    for (i = 0; name[i] != '\0'; i++) {
        name[i] = (char)SDL_toupper((unsigned char)name[i]);
    }
    return name;
}
