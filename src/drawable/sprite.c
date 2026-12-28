#include "pc/sprite.h"

#include <stddef.h>

#include "pc/graphics.h"
#include "pc/texture.h"

void pc_init_sprite(PC_SPRITE *sprite, const PC_TEXTURE *texture, float width)
{
    sprite->texture = texture;
    sprite->width = width;
    sprite->height = width * (float)pc_get_texture_height(texture) /
                     (float)pc_get_texture_width(texture);
}

void pc_draw_sprite(PC_GRAPHICS *g, const PC_SPRITE *sprite, float x, float y,
                    float angle)
{
    pc_draw_sprite_part(g, sprite, x, y, angle, 0.0f, 0.0f, 1.0f, 1.0f);
}

void pc_draw_sprite_part(PC_GRAPHICS *g, const PC_SPRITE *sprite, float x,
                         float y, float angle, float u0, float v0, float u1,
                         float v1)
{
    static const int indices[6] = {0, 1, 2, 0, 2, 3};
    static const float corners[4][2] = {
        {0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
    const PC_COLOR white = {255, 255, 255, 255};
    PC_VERTEX vertices[4];
    PC_TRANSFORM place;
    int i;

    pc_identity_transform(&place);
    pc_rotate_transform(&place, angle);
    pc_translate_transform(&place, x, y);
    for (i = 0; i < 4; i++) {
        vertices[i].u = corners[i][0] > 0.0f ? u1 : u0;
        vertices[i].v = corners[i][1] > 0.0f ? v1 : v0;
        vertices[i].x = (corners[i][0] - 0.5f) * sprite->width;
        vertices[i].y = (corners[i][1] - 0.5f) * sprite->height;
        vertices[i].color = white;
        pc_transform_coordinates(&place, &vertices[i].x, &vertices[i].y);
    }
    pc_draw_geometry(g, sprite->texture, vertices, 4, indices, 6);
}
