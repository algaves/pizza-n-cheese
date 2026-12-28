/* Pictures that never turn, such as smoke: rectangle copies. */
#include <math.h>

#include "graphics_internal.h"

static void copy_part(PC_GRAPHICS *g, SDL_Texture *texture, float x, float y,
                      float size, const SDL_FRect *part)
{
    SDL_FRect place;

    size = fmaxf(floorf(size + 0.5f), 1.0f);
    /*
     * SDL run-length encodes the whole texture for a copy that is not scaled,
     * and decodes it for the next one that is: about 1 ms each time.
     */
    if (size == part->w) {
        size += 1.0f;
    }
    place.x = floorf(x - size / 2.0f + 0.5f);
    place.y = floorf(y - size / 2.0f + 0.5f);
    place.w = size;
    place.h = size;
    SDL_RenderTexture(g->renderer, texture, part, &place);
    _pc_flush_image(g);
}

void pc_draw_upright_part(PC_GRAPHICS *g, const PC_TEXTURE *texture, float x,
                          float y, float size, float u0, float v0, float u1,
                          float v1)
{
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    const PC_COLOR white = {255, 255, 255, 255};
    const PC_TRANSFORM view = g->view;
    float half;
    int width, height;

    pc_transform_coordinates(&view, &x, &y);
    size *= sqrtf(fabsf(view.a * view.d - view.b * view.c));
    half = size / 2.0f;
    pc_get_graphics_size(g, &width, &height);
    /* SDL's software renderer would scale it before finding out. */
    if (size <= 0.0f || x + half < 0.0f || y + half < 0.0f ||
        x - half > (float)width || y - half > (float)height) {
        return;
    }

    if (g->software) {
        const float w = (float)pc_get_texture_width(texture);
        const float h = (float)pc_get_texture_height(texture);
        const SDL_FRect part = {u0 * w, v0 * h, (u1 - u0) * w, (v1 - v0) * h};

        copy_part(g, _pc_get_texture_handle(texture), x, y, size, &part);
    } else {
        const PC_VERTEX quad[4] = {{x - half, y - half, u0, v0, white},
                                   {x + half, y - half, u1, v0, white},
                                   {x + half, y + half, u1, v1, white},
                                   {x - half, y + half, u0, v1, white}};

        pc_set_graphics_view(g, NULL);
        pc_draw_geometry(g, texture, quad, 4, indices, 6);
        pc_set_graphics_view(g, &view);
    }
}

void pc_copy_texture_part(PC_GRAPHICS *g, const PC_TEXTURE *texture, float u0,
                          float v0, float u1, float v1, float left, float top,
                          float right, float bottom)
{
    const float w = (float)pc_get_texture_width(texture);
    const float h = (float)pc_get_texture_height(texture);
    const float x = floorf(u0 * w + 0.5f), y = floorf(v0 * h + 0.5f);
    const SDL_FRect part = {x, y, floorf(u1 * w + 0.5f) - x,
                            floorf(v1 * h + 0.5f) - y};
    SDL_FRect place = {floorf(left + 0.5f), floorf(top + 0.5f), 0.0f, 0.0f};

    place.w = floorf(right + 0.5f) - place.x;
    place.h = floorf(bottom + 0.5f) - place.y;
    if (place.w > 0.0f && place.h > 0.0f) {
        SDL_RenderTexture(g->renderer, _pc_get_texture_handle(texture), &part,
                          &place);
        _pc_flush_image(g);
    }
}
