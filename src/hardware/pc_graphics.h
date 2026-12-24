/* PC_GRAPHICS, shared by graphics.c and graphics_draw.c only. */
#ifndef PC_GRAPHICS_STRUCT_H
#define PC_GRAPHICS_STRUCT_H

#include "pc_private.h"

struct PC_GRAPHICS {
    SDL_Renderer *renderer;
    PC_TRANSFORM view;
    bool software; /* see pc_draw_geometry */
    bool to_image; /* flushed after each call: the image is always current */
};

#endif
