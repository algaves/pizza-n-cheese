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
