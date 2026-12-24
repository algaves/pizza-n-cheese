/*
 * What the hardware and drawable sources share of each other's opaque types.
 * The only header of the engine that includes SDL.
 */
#ifndef _PC_SDL_INTERNAL_H
#define _PC_SDL_INTERNAL_H

#include <SDL3/SDL.h>

#include "pc/image.h"
#include "pc/texture.h"
#include "pc/graphics.h"
#include "pc/window.h"

/* window.c */
SDL_Window *_pc_get_window_handle(PC_WINDOW *window);
/* graphics.c */
SDL_Renderer *_pc_get_graphics_renderer(PC_GRAPHICS *g);
/*
 * graphics_draw.c: draws a line up to about a pixel thick with SDL's own
 * lines, or returns false. Software renderer only: it rounds vertices to whole
 * pixels, so a thin line made of triangles would have gaps, and it visits the
 * whole bounding box of each triangle, which is slow for a long line.
 */
bool _pc_draw_thin_line(PC_GRAPHICS *g, float x1, float y1, float x2,
                        float y2, PC_COLOR color, float thickness);
/* image.c: the surface is SDL_PIXELFORMAT_RGBA32, straight alpha. */
SDL_Surface *_pc_get_image_surface(const PC_IMAGE *image);
/*
 * Takes ownership of the surface (NULL allowed), converting it to RGBA32.
 * NULL on failure, with the surface destroyed.
 */
PC_IMAGE *_pc_wrap_surface(SDL_Surface *surface);
/* texture.c */
SDL_Texture *_pc_get_texture_handle(const PC_TEXTURE *texture);

#endif
