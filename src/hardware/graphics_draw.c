/* The view, clearing and triangles. */
#include "pc_graphics.h"

static void flush_image(PC_GRAPHICS *g)
{
    if (g->to_image) {
        SDL_FlushRenderer(g->renderer);
    }
}

void pc_set_graphics_view(PC_GRAPHICS *g, const PC_TRANSFORM *view)
{
    if (view != NULL) {
        g->view = *view;
    } else {
        pc_identity_transform(&g->view);
    }
}

void pc_clear_graphics(PC_GRAPHICS *g, PC_COLOR color)
{
    SDL_SetRenderDrawColor(g->renderer, color.r, color.g, color.b, color.a);
    SDL_RenderClear(g->renderer);
    flush_image(g);
}

void pc_draw_geometry(PC_GRAPHICS *g, const PC_TEXTURE *texture,
                      const PC_VERTEX *vertices, int vertex_count,
                      const int *indices, int index_count)
{
    SDL_Vertex buffer[PC_MAX_DRAW_VERTICES];
    SDL_Texture *handle =
        texture != NULL ? _pc_get_texture_handle(texture) : NULL;
    const int count = (indices != NULL ? index_count : vertex_count) / 3 * 3;
    int i;

    if (vertex_count < 3 || vertex_count > PC_MAX_DRAW_VERTICES ||
        count < 3) {
        return;
    }

    for (i = 0; i < vertex_count; i++) {
        const PC_VERTEX *v = &vertices[i];
        SDL_Vertex *out = &buffer[i];

        out->position.x = v->x;
        out->position.y = v->y;
        pc_transform_coordinates(&g->view, &out->position.x, &out->position.y);
        out->color.r = v->color.r / 255.0f;
        out->color.g = v->color.g / 255.0f;
        out->color.b = v->color.b / 255.0f;
        out->color.a = v->color.a / 255.0f;
        out->tex_coord.x = v->u;
        out->tex_coord.y = v->v;
    }

    if (!g->software) {
        SDL_RenderGeometry(g->renderer, handle, buffer, vertex_count, indices,
                           count);
    } else {
        /*
         * One triangle per call: given more, SDL's software renderer turns
         * pairs into rectangle copies, which draw a sprite turned 90 degrees
         * wrongly and can leave seams between tiles.
         */
        for (i = 0; i < count; i += 3) {
            SDL_Vertex triangle[3];
            int k;

            for (k = 0; k < 3; k++) {
                const int index = indices != NULL ? indices[i + k] : i + k;

                if (index < 0 || index >= vertex_count) {
                    return;
                }
                triangle[k] = buffer[index];
            }
            SDL_RenderGeometry(g->renderer, handle, triangle, 3, NULL, 0);
        }
    }
    flush_image(g);
}
