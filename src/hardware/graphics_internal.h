/* PC_GRAPHICS, shared by graphics.c and graphics_draw.c only. */
#ifndef _PC_GRAPHICS_INTERNAL_H
#define _PC_GRAPHICS_INTERNAL_H

#include "sdl_internal.h"

struct PC_GRAPHICS {
    SDL_Renderer *renderer;
    PC_TRANSFORM view;
    bool software; /* see pc_draw_geometry */
    bool to_image; /* flushed after each call: the image is always current */
};

/* graphics_draw.c: call it after drawing anything. */
void _pc_flush_image(PC_GRAPHICS *g);

#endif
