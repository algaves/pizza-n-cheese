/* Text with SDL's built-in 8 x 8 font, for the frame counter. */
#include "graphics_internal.h"

void pc_draw_debug_text(PC_GRAPHICS *g, int x, int y, int scale,
                        const char *text, PC_COLOR color)
{
    float old_x, old_y;

    SDL_GetRenderScale(g->renderer, &old_x, &old_y);
    SDL_SetRenderScale(g->renderer, (float)scale, (float)scale);
    SDL_SetRenderDrawColor(g->renderer, color.r, color.g, color.b, color.a);
    SDL_RenderDebugText(g->renderer, (float)x / scale, (float)y / scale, text);
    SDL_SetRenderScale(g->renderer, old_x, old_y);
    _pc_flush_image(g);
}
