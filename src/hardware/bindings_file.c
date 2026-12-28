/*
 * The bindings' file: a line that names it, then "key button" for each action
 * in PC_BINDING's order. Anything else in it means the defaults.
 */
#include <stdio.h>

#include "bindings_internal.h"

#define HEADER "pizza-n-cheese controls 1\n"

static char file[1024]; /* empty: nothing is saved */

static bool is_valid(const _PC_BOUND *bound)
{
    int i, j;

    for (i = 0; i < PC_BINDING_COUNT; i++) {
        const _PC_BOUND *b = &bound[i];
        const bool has_pad = _pc_default_bound[i].pad != PC_PAD_NONE;

        if (b->key <= 0 || b->key >= SDL_SCANCODE_COUNT ||
            _pc_is_reserved_key(b->key) ||
            _pc_get_bound_scancode(b->key) != b->key ||
            (has_pad ? !_pc_is_bindable_button(b->pad)
                     : b->pad != PC_PAD_NONE)) {
            return false;
        }
        for (j = 0; j < i; j++) {
            if (bound[j].key == b->key ||
                (has_pad && bound[j].pad == b->pad)) {
                return false;
            }
        }
    }
    return true;
}

static bool parse(const char *text, _PC_BOUND *bound)
{
    int i, used;

    if (SDL_strncmp(text, HEADER, sizeof(HEADER) - 1) != 0) {
        return false;
    }
    text += sizeof(HEADER) - 1;
    for (i = 0; i < PC_BINDING_COUNT; i++) {
        used = -1;
        if (sscanf(text, "%d %d %n", &bound[i].key, &bound[i].pad, &used) !=
                2 ||
            used < 0) {
            return false;
        }
        text += used;
    }
    return *text == '\0' && is_valid(bound);
}

void _pc_use_bindings_file(const char *path)
{
    _PC_BOUND bound[PC_BINDING_COUNT];
    char *text = (char *)SDL_LoadFile(path, NULL);

    snprintf(file, sizeof(file), "%s", path);
    SDL_memcpy(_pc_bound, _pc_default_bound, sizeof(_pc_bound));
    if (text != NULL && parse(text, bound)) {
        SDL_memcpy(_pc_bound, bound, sizeof(_pc_bound));
    }
    SDL_free(text);
}

/* A failure is ignored: the choice lasts the session. */
void _pc_save_bindings(void)
{
    char text[1024];
    size_t length;
    int i;

    if (file[0] == '\0') {
        return;
    }
    length = (size_t)snprintf(text, sizeof(text), HEADER);
    for (i = 0; i < PC_BINDING_COUNT; i++) {
        length += (size_t)snprintf(text + length, sizeof(text) - length,
                                   "%d %d\n", _pc_bound[i].key,
                                   _pc_bound[i].pad);
    }
    SDL_SaveFile(file, text, length);
}
