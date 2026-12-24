#include "sdl_internal.h"

struct PC_TEXTURE {
    SDL_Texture *handle;
};

/* Takes the surface as it is. NULL on failure. */
static PC_TEXTURE *upload(PC_GRAPHICS *g, SDL_Surface *surface,
                          SDL_BlendMode blend)
{
    PC_TEXTURE *texture = SDL_malloc(sizeof(*texture));

    if (texture == NULL) {
        return NULL;
    }
    texture->handle = SDL_CreateTextureFromSurface(
        _pc_get_graphics_renderer(g), surface);
    if (texture->handle == NULL) {
        SDL_Log("Cannot create a texture: %s", SDL_GetError());
        SDL_free(texture);
        return NULL;
    }
    SDL_SetTextureBlendMode(texture->handle, blend);
    SDL_SetTextureScaleMode(texture->handle, SDL_SCALEMODE_LINEAR);

    return texture;
}

PC_TEXTURE *pc_create_texture(PC_GRAPHICS *g, const PC_IMAGE *image)
{
    if (g == NULL || image == NULL) {
        return NULL;
    }

    return upload(g, _pc_get_image_surface(image), SDL_BLENDMODE_BLEND);
}

PC_TEXTURE *pc_create_opaque_texture(PC_GRAPHICS *g, const PC_IMAGE *image)
{
    const SDL_PixelFormat *formats;
    SDL_Surface *converted;
    PC_TEXTURE *texture;

    if (g == NULL || image == NULL) {
        return NULL;
    }
    /* The first is the software renderer's target: window or image. */
    formats = SDL_GetPointerProperty(
        SDL_GetRendererProperties(_pc_get_graphics_renderer(g)),
        SDL_PROP_RENDERER_TEXTURE_FORMATS_POINTER, NULL);
    if (formats == NULL) {
        return NULL;
    }
    converted = SDL_ConvertSurface(_pc_get_image_surface(image), formats[0]);
    if (converted == NULL) {
        SDL_Log("Cannot convert an image: %s", SDL_GetError());
        return NULL;
    }
    texture = upload(g, converted, SDL_BLENDMODE_NONE);
    SDL_DestroySurface(converted);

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
