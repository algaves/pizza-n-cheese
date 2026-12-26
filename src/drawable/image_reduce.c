#include "pc/image.h"

#include <stddef.h>

#include "sdl_internal.h"

/*
 * A 2x2 box filter. Colours are weighted by alpha, so that the colour hidden
 * in transparent pixels does not bleed into the edges. An odd last row or
 * column is repeated.
 */
static PC_IMAGE *halve(const PC_IMAGE *image)
{
    const int width = pc_get_image_width(image);
    const int height = pc_get_image_height(image);
    PC_IMAGE *half = pc_create_image((width + 1) / 2, (height + 1) / 2);
    int x, y, i;

    if (half == NULL) {
        return NULL;
    }
    for (y = 0; y < (height + 1) / 2; y++) {
        for (x = 0; x < (width + 1) / 2; x++) {
            unsigned r = 0, g = 0, b = 0, a = 0;
            PC_COLOR out = {0, 0, 0, 0};

            for (i = 0; i < 4; i++) {
                const int sx = 2 * x + i % 2;
                const int sy = 2 * y + i / 2;
                const PC_COLOR c = pc_get_image_pixel(
                    image, sx < width ? sx : width - 1,
                    sy < height ? sy : height - 1);

                r += (unsigned)c.r * c.a;
                g += (unsigned)c.g * c.a;
                b += (unsigned)c.b * c.a;
                a += c.a;
            }
            if (a > 0) {
                out.r = (uint8_t)((r + a / 2) / a);
                out.g = (uint8_t)((g + a / 2) / a);
                out.b = (uint8_t)((b + a / 2) / a);
                out.a = (uint8_t)((a + 2) / 4);
            }
            pc_put_image_pixel(half, x, y, out);
        }
    }

    return half;
}

/*
 * Linear filtering of a texture mixes in the colour of transparent pixels.
 * Gives those next to visible ones their neighbours' colour, weighted by
 * alpha; their alpha stays 0, so they do not count for one another.
 */
static void bleed(PC_IMAGE *image)
{
    int x, y, i;

    for (y = 0; y < pc_get_image_height(image); y++) {
        for (x = 0; x < pc_get_image_width(image); x++) {
            unsigned r = 0, g = 0, b = 0, a = 0;
            PC_COLOR out = {0, 0, 0, 0};

            if (pc_get_image_pixel(image, x, y).a != 0) {
                continue;
            }
            for (i = 0; i < 9; i++) {
                const PC_COLOR c = pc_get_image_pixel(image, x + i % 3 - 1,
                                                      y + i / 3 - 1);

                r += (unsigned)c.r * c.a;
                g += (unsigned)c.g * c.a;
                b += (unsigned)c.b * c.a;
                a += c.a;
            }
            if (a > 0) {
                out.r = (uint8_t)((r + a / 2) / a);
                out.g = (uint8_t)((g + a / 2) / a);
                out.b = (uint8_t)((b + a / 2) / a);
                pc_put_image_pixel(image, x, y, out);
            }
        }
    }
}

PC_IMAGE *pc_create_reduced_image(const PC_IMAGE *image, int max_width)
{
    PC_IMAGE *result = _pc_wrap_surface(
        SDL_DuplicateSurface(_pc_get_image_surface(image)));

    while (result != NULL && max_width > 0 &&
           pc_get_image_width(result) / 2 >= max_width) {
        PC_IMAGE *half = halve(result);

        pc_destroy_image(result);
        result = half;
    }
    if (result != NULL) {
        bleed(result);
    }

    return result;
}

/* The four pixels around (x, y), weighted by nearness and alpha. */
static PC_COLOR sample(const PC_IMAGE *image, float x, float y)
{
    const int width = pc_get_image_width(image);
    const int height = pc_get_image_height(image);
    float r = 0.0f, g = 0.0f, b = 0.0f, a = 0.0f, fx, fy;
    PC_COLOR out = {0, 0, 0, 0};
    int left, top, i;

    x = SDL_clamp(x, 0.0f, (float)(width - 1));
    y = SDL_clamp(y, 0.0f, (float)(height - 1));
    left = (int)x;
    top = (int)y;
    fx = x - (float)left;
    fy = y - (float)top;
    for (i = 0; i < 4; i++) {
        const PC_COLOR c = pc_get_image_pixel(
            image, SDL_min(left + i % 2, width - 1),
            SDL_min(top + i / 2, height - 1));
        const float weight =
            (i % 2 ? fx : 1.0f - fx) * (i / 2 ? fy : 1.0f - fy) * c.a;

        r += weight * c.r;
        g += weight * c.g;
        b += weight * c.b;
        a += weight;
    }
    if (a > 0.0f) {
        out.r = (uint8_t)(r / a + 0.5f);
        out.g = (uint8_t)(g / a + 0.5f);
        out.b = (uint8_t)(b / a + 0.5f);
        out.a = (uint8_t)(a + 0.5f);
    }

    return out;
}

PC_IMAGE *pc_create_resized_image(const PC_IMAGE *image, int width, int height)
{
    PC_IMAGE *source = _pc_wrap_surface(
        SDL_DuplicateSurface(_pc_get_image_surface(image)));
    PC_IMAGE *result = NULL;
    int x, y;

    while (source != NULL && width > 0 && height > 0 &&
           pc_get_image_width(source) / 2 >= width &&
           pc_get_image_height(source) / 2 >= height) {
        PC_IMAGE *half = halve(source);

        pc_destroy_image(source);
        source = half;
    }
    if (source != NULL) {
        result = pc_create_image(width, height);
    }
    if (result != NULL) {
        const float sx = (float)pc_get_image_width(source) / width;
        const float sy = (float)pc_get_image_height(source) / height;

        for (y = 0; y < height; y++) {
            for (x = 0; x < width; x++) {
                pc_put_image_pixel(result, x, y,
                                   sample(source, (x + 0.5f) * sx - 0.5f,
                                          (y + 0.5f) * sy - 0.5f));
            }
        }
        bleed(result);
    }
    pc_destroy_image(source);

    return result;
}
