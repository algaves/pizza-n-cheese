#include "sdl_internal.h"

struct PC_TEXTURE {
    SDL_Texture *handle;
};

PC_TEXTURE *pc_create_texture(PC_GRAPHICS *g, const PC_IMAGE *image)
{
    PC_TEXTURE *texture;

    if (g == NULL || image == NULL) {
        return NULL;
    }
    texture = SDL_malloc(sizeof(*texture));
    if (texture == NULL) {
        return NULL;
    }
    texture->handle = SDL_CreateTextureFromSurface(
        _pc_get_graphics_renderer(g), _pc_get_image_surface(image));
    if (texture->handle == NULL) {
        SDL_Log("Cannot create a texture: %s", SDL_GetError());
        SDL_free(texture);
        return NULL;
    }
    SDL_SetTextureBlendMode(texture->handle, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(texture->handle, SDL_SCALEMODE_LINEAR);

    return texture;
}

void pc_destroy_texture(PC_TEXTURE *texture)
{
    if (texture != NULL) {
        SDL_DestroyTexture(texture->handle);
        SDL_free(texture);
    }
}

int pc_get_texture_width(const PC_TEXTURE *texture)
{
    return texture->handle->w;
}

int pc_get_texture_height(const PC_TEXTURE *texture)
{
    return texture->handle->h;
}

SDL_Texture *_pc_get_texture_handle(const PC_TEXTURE *texture)
{
    return texture->handle;
}
