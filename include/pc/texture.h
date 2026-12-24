/*
 * An image uploaded to a renderer. The GPU samples it linearly; SDL's software
 * renderer may take the nearest pixel.
 */
#ifndef PC_TEXTURE_H
#define PC_TEXTURE_H

struct PC_GRAPHICS;
struct PC_IMAGE;

typedef struct PC_TEXTURE PC_TEXTURE;

/* Alpha blended. NULL on failure. Destroy it before its graphics. */
PC_TEXTURE *pc_create_texture(struct PC_GRAPHICS *g,
                              const struct PC_IMAGE *image);
/*
 * Drawn without blending, in the renderer's own pixel format: for large opaque
 * pictures. SDL's software renderer only copies it fast if every vertex is
 * white, and draws nothing if the image's width or height times four times the
 * square of its size on screen overflows an int (about 1000 pixels on screen
 * for a 514 pixel image).
 */
PC_TEXTURE *pc_create_opaque_texture(struct PC_GRAPHICS *g,
                                     const struct PC_IMAGE *image);
void pc_destroy_texture(PC_TEXTURE *texture);
int pc_get_texture_width(const PC_TEXTURE *texture);
int pc_get_texture_height(const PC_TEXTURE *texture);

#endif
