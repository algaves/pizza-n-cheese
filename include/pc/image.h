/*
 * Pixels in memory: 8-bit RGBA, straight alpha. Images work without
 * pc_install_system.
 */
#ifndef PC_IMAGE_H
#define PC_IMAGE_H

#include <stdbool.h>
#include <stdint.h>

#include "pc/color.h"

typedef struct PC_IMAGE PC_IMAGE;

/* A transparent black image; NULL on failure. */
PC_IMAGE *pc_create_image(int width, int height);
/* PNG; NULL on failure. */
PC_IMAGE *pc_load_image(const char *path);
bool pc_save_image(const PC_IMAGE *image, const char *path); /* PNG */
void pc_destroy_image(PC_IMAGE *image);

int pc_get_image_width(const PC_IMAGE *image);
int pc_get_image_height(const PC_IMAGE *image);
/* Transparent black outside the image. */
PC_COLOR pc_get_image_pixel(const PC_IMAGE *image, int x, int y);
void pc_put_image_pixel(PC_IMAGE *image, int x, int y, PC_COLOR color);
/*
 * The pixels themselves, four bytes each (r, g, b, a), top row first; rows are
 * *pitch bytes apart. Valid until the image is destroyed.
 */
uint8_t *pc_get_image_pixels(PC_IMAGE *image, int *pitch);

/*
 * A copy halved, averaging 2x2 pixels weighted by alpha, while it is at least
 * twice as wide as max_width: it stands in for mipmaps when a large picture
 * is drawn small. The result has straight alpha too, and its transparent
 * pixels next to visible ones carry their colour, so that filtering does not
 * darken the edges. NULL on failure.
 */
PC_IMAGE *pc_create_reduced_image(const PC_IMAGE *image, int max_width);
/*
 * A copy of exactly this size: halved as above while both sides stay large
 * enough, then filtered linearly, weighted by alpha. For a picture that is
 * then copied at its own size. NULL on failure.
 */
PC_IMAGE *pc_create_resized_image(const PC_IMAGE *image, int width,
                                  int height);

#endif
