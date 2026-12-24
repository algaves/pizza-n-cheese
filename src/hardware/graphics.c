/* Creating renderers, presenting and reading back. */
#include "graphics_internal.h"

/* Takes ownership of the renderer (NULL allowed). */
static PC_GRAPHICS *wrap_renderer(SDL_Renderer *renderer, bool to_image)
{
    PC_GRAPHICS *g;

    if (renderer == NULL) {
        SDL_Log("Cannot create a renderer: %s", SDL_GetError());
        return NULL;
    }
    g = SDL_calloc(1, sizeof(*g));
    if (g == NULL) {
        SDL_DestroyRenderer(renderer);
        return NULL;
    }
    g->renderer = renderer;
    g->software = SDL_strcmp(SDL_GetRendererName(renderer),
                             SDL_SOFTWARE_RENDERER) == 0;
    g->to_image = to_image;
    pc_identity_transform(&g->view);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    return g;
}

PC_GRAPHICS *pc_create_graphics(PC_WINDOW *window, PC_RENDERER_TYPE type)
{
    PC_GRAPHICS *g = wrap_renderer(
        SDL_CreateRenderer(_pc_get_window_handle(window),
                           type == PC_RENDERER_CPU ? SDL_SOFTWARE_RENDERER
                                                   : NULL),
        false);

    if (g != NULL) {
#ifdef __EMSCRIPTEN__
        /* 0 would replace requestAnimationFrame with a timer. */
        SDL_SetRenderVSync(g->renderer, 1);
#else
        SDL_SetRenderVSync(g->renderer, 0); /* the caller paces frames */
#endif
    }

    return g;
}

PC_GRAPHICS *pc_create_image_graphics(PC_IMAGE *target)
{
    if (target == NULL) {
        return NULL;
    }

    return wrap_renderer(
        SDL_CreateSoftwareRenderer(_pc_get_image_surface(target)), true);
}

void pc_destroy_graphics(PC_GRAPHICS *g)
{
    if (g != NULL) {
        SDL_DestroyRenderer(g->renderer);
        SDL_free(g);
    }
}

SDL_Renderer *_pc_get_graphics_renderer(PC_GRAPHICS *g)
{
    return g->renderer;
}

const char *pc_get_graphics_name(const PC_GRAPHICS *g)
{
    return SDL_GetRendererName(g->renderer);
}

void pc_get_graphics_size(const PC_GRAPHICS *g, int *width, int *height)
{
    if (!SDL_GetCurrentRenderOutputSize(g->renderer, width, height)) {
        *width = 0;
        *height = 0;
    }
}

void pc_present_graphics(PC_GRAPHICS *g)
{
    /* An image has no window to show: it is flushed already. */
    if (!g->to_image) {
        SDL_RenderPresent(g->renderer);
    }
}

PC_IMAGE *pc_read_graphics(PC_GRAPHICS *g)
{
    return _pc_wrap_surface(SDL_RenderReadPixels(g->renderer, NULL));
}
