#include "pc/system.h"

#include <stdio.h>

#include <SDL3/SDL.h>

static Uint64 start_ns;

bool pc_install_system(void)
{
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        fprintf(stderr, "Failed to initialize SDL: %s\n", SDL_GetError());
        return false;
    }
    start_ns = SDL_GetTicksNS();
    return true;
}

void pc_uninstall_system(void)
{
    SDL_Quit();
}

double pc_get_time(void)
{
    return (double)(SDL_GetTicksNS() - start_ns) / 1e9;
}

bool pc_get_asset_path(char *path, size_t size, const char *name)
{
    /* Ends with a separator, "/" on the web. Cached by SDL: not freed. */
    const char *base = SDL_GetBasePath();
    int length;

    if (base == NULL) {
        return false;
    }
    length = snprintf(path, size, "%sassets/%s", base, name);
    return length >= 0 && (size_t)length < size;
}

bool pc_read_text_file(const char *path, char *text, size_t size)
{
    size_t length;
    void *data = SDL_LoadFile(path, &length);
    const bool fits = data != NULL && length < size;

    if (fits) {
        SDL_memcpy(text, data, length);
        text[length] = '\0';
    }
    SDL_free(data);

    return fits;
}
