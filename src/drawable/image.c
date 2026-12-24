#include "sdl_internal.h"

struct PC_IMAGE {
    SDL_Surface *surface; /* RGBA32: bytes are r, g, b, a */
};

PC_IMAGE *_pc_wrap_surface(SDL_Surface *surface)
{
    PC_IMAGE *image;

    if (surface != NULL && surface->format != SDL_PIXELFORMAT_RGBA32) {
        SDL_Surface *converted =
            SDL_ConvertSurface(surface, SDL_PIXELFORMAT_RGBA32);

        SDL_DestroySurface(surface);
        surface = converted;
    }
    if (surface == NULL) {
        return NULL;
    }
    image = SDL_malloc(sizeof(*image));
    if (image == NULL) {
        SDL_DestroySurface(surface);
        return NULL;
    }
    image->surface = surface;

    return image;
}

SDL_Surface *_pc_get_image_surface(const PC_IMAGE *image)
{
    return image->surface;
}

PC_IMAGE *pc_create_image(int width, int height)
{
    if (width <= 0 || height <= 0) {
        return NULL;
    }

    return _pc_wrap_surface(
        SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32));
}

PC_IMAGE *pc_load_image(const char *path)
{
    PC_IMAGE *image = _pc_wrap_surface(SDL_LoadPNG(path));

    if (image == NULL) {
        SDL_Log("Cannot load %s: %s", path, SDL_GetError());
    }

    return image;
}

bool pc_save_image(const PC_IMAGE *image, const char *path)
{
    return SDL_SavePNG(image->surface, path);
}

void pc_destroy_image(PC_IMAGE *image)
{
    if (image != NULL) {
        SDL_DestroySurface(image->surface);
        SDL_free(image);
    }
}

int pc_get_image_width(const PC_IMAGE *image)
{
    return image->surface->w;
}

int pc_get_image_height(const PC_IMAGE *image)
{
    return image->surface->h;
}

uint8_t *pc_get_image_pixels(PC_IMAGE *image, int *pitch)
{
    *pitch = image->surface->pitch;

    return image->surface->pixels;
}

/* The pixel's four bytes, or NULL outside the image. */
static Uint8 *pixel_at(const PC_IMAGE *image, int x, int y)
{
    const SDL_Surface *s = image->surface;

    if (x < 0 || y < 0 || x >= s->w || y >= s->h) {
        return NULL;
    }

    return (Uint8 *)s->pixels + y * s->pitch + 4 * x;
}

PC_COLOR pc_get_image_pixel(const PC_IMAGE *image, int x, int y)
{
    const Uint8 *p = pixel_at(image, x, y);
    PC_COLOR color = {0, 0, 0, 0};

    if (p != NULL) {
        color.r = p[0];
        color.g = p[1];
        color.b = p[2];
        color.a = p[3];
    }

    return color;
}

void pc_put_image_pixel(PC_IMAGE *image, int x, int y, PC_COLOR color)
{
    Uint8 *p = pixel_at(image, x, y);

    if (p != NULL) {
        p[0] = color.r;
        p[1] = color.g;
        p[2] = color.b;
        p[3] = color.a;
    }
}
