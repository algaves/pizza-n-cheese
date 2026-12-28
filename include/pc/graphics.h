/*
 * The renderer. Everything is drawn as triangles (but thin lines and upright
 * parts on the CPU), through the view transform, with alpha blending (but for
 * opaque textures, see texture.h). CPU and GPU pictures differ only in filtering and edge
 * pixels.
 */
#ifndef PC_GRAPHICS_H
#define PC_GRAPHICS_H

#include <stdbool.h>

#include "pc/color.h"
#include "pc/transform.h"

struct PC_IMAGE;
struct PC_TEXTURE;
struct PC_WINDOW;

typedef enum PC_RENDERER_TYPE {
    PC_RENDERER_CPU, /* SDL's software renderer */
    PC_RENDERER_GPU  /* SDL's accelerated renderer, software if none */
} PC_RENDERER_TYPE;

typedef struct PC_GRAPHICS PC_GRAPHICS;

/* NULL on failure. */
PC_GRAPHICS *pc_create_graphics(struct PC_WINDOW *window,
                                PC_RENDERER_TYPE type);
/*
 * Draws into an image with the CPU, without a window and without
 * pc_install_system. The image must outlive the graphics.
 */
PC_GRAPHICS *pc_create_image_graphics(struct PC_IMAGE *target);
void pc_destroy_graphics(PC_GRAPHICS *g);

/* SDL's renderer name, such as "software" or "opengl". */
const char *pc_get_graphics_name(const PC_GRAPHICS *g);
void pc_get_graphics_size(const PC_GRAPHICS *g, int *width, int *height);

/* Applied to every vertex from now on. NULL restores the identity. */
void pc_set_graphics_view(PC_GRAPHICS *g, const PC_TRANSFORM *view);

void pc_clear_graphics(PC_GRAPHICS *g, PC_COLOR color);

/*
 * Draws index_count / 3 triangles. texture may be NULL. indices may be NULL:
 * then index_count is ignored and each three vertices are one triangle. With
 * more than PC_MAX_DRAW_VERTICES vertices nothing is drawn: split the call.
 */
#define PC_MAX_DRAW_VERTICES 256
void pc_draw_geometry(PC_GRAPHICS *g, const struct PC_TEXTURE *texture,
                      const PC_VERTEX *vertices, int vertex_count,
                      const int *indices, int index_count);

/*
 * A square part of the texture, (u0, v0) to (u1, v1) in whole texels, centred
 * at (x, y) and size wide in view units, upright on the screen whatever the
 * view's turn. Much cheaper than a sprite on the CPU, but placed there to the
 * whole pixel: for smoke, not for vehicles or for tiles that must join.
 */
void pc_draw_upright_part(PC_GRAPHICS *g, const struct PC_TEXTURE *texture,
                          float x, float y, float size, float u0, float v0,
                          float u1, float v1);

/*
 * A part of the texture, (u0, v0) to (u1, v1) in 0 to 1 and in whole texels,
 * on a rectangle of the window: the view does not apply, and the edges are
 * rounded to whole pixels. A rectangle copy, so cheap on the CPU: for pictures
 * that never turn. A blended texture is cheapest when always copied at its own
 * size, and slow when that and a scaled copy of it take turns.
 */
void pc_copy_texture_part(PC_GRAPHICS *g, const struct PC_TEXTURE *texture,
                          float u0, float v0, float u1, float v1, float left,
                          float top, float right, float bottom);

/*
 * Printable ASCII in a fixed 8 x 8 font, scale times as large, with its top
 * left at (x, y) in window pixels: the view does not apply.
 */
void pc_draw_debug_text(PC_GRAPHICS *g, int x, int y, int scale,
                        const char *text, PC_COLOR color);

void pc_present_graphics(PC_GRAPHICS *g);

/*
 * A copy of what has been drawn (call before presenting), for screenshots.
 * NULL on failure; destroy it with pc_destroy_image.
 */
struct PC_IMAGE *pc_read_graphics(PC_GRAPHICS *g);

/*
 * Of the window that g draws in, as F11 does; the change may happen later.
 * Without a window (an image's graphics) neither does anything.
 */
bool pc_is_graphics_fullscreen(const PC_GRAPHICS *g);
void pc_set_graphics_fullscreen(PC_GRAPHICS *g, bool fullscreen);

#endif
