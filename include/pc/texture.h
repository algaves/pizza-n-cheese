/*
 * An image uploaded to a renderer, alpha blended. The GPU samples it
 * linearly; SDL's software renderer may take the nearest pixel.
 */
#ifndef PC_TEXTURE_H
#define PC_TEXTURE_H

struct PC_GRAPHICS;
struct PC_IMAGE;

typedef struct PC_TEXTURE PC_TEXTURE;

/* NULL on failure. Destroy it before its graphics. */
PC_TEXTURE *pc_create_texture(struct PC_GRAPHICS *g,
                              const struct PC_IMAGE *image);
void pc_destroy_texture(PC_TEXTURE *texture);
int pc_get_texture_width(const PC_TEXTURE *texture);
int pc_get_texture_height(const PC_TEXTURE *texture);

#endif
