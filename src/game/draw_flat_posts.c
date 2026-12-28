/*
 * The posts without their parts: one picture for each of 16 headings, with its
 * shadow, and the signal's lit lamp.
 */
#include <math.h>

#include "draw_prop_internal.h"

#define FRAMES 4 /* headings along each side of the pictures */
#define LENSES 3
#define SHADOW_SIDE 120.0f

static const _PC_POST signal_post = {39.0f, 39.0f, 14.5f, 14.5f};
static const _PC_POST lamp_posts[2] = {{27.0f, 30.0f, 8.25f, 9.0f},
                                       {27.0f, 48.0f, 8.25f, 0.0f}};
static const _PC_POST lens = {39.0f, 39.0f, 14.5f, 14.5f};

/* One cell of a grid, turned to the way. Nothing without its picture. */
static void draw_cell(PC_GRAPHICS *g, const PC_TEXTURE *atlas,
                      const _PC_POST *place, const PC_VEC2 foot, float degrees,
                      int column, int columns, int row, int rows)
{
    const float angle = degrees * 3.14159265358979323846f / 180.0f;
    const float c = cosf(angle), s = sinf(angle);
    const PC_SPRITE cell = {atlas, place->width, place->height};
    float u, v;

    if (atlas == NULL) {
        return;
    }
    /* Half a texel, not to show the next cells. */
    u = 0.5f / (float)pc_get_texture_width(atlas);
    v = 0.5f / (float)pc_get_texture_height(atlas);
    pc_draw_sprite_part(g, &cell,
                        foot[0] + c * place->along + s * place->left,
                        foot[1] + s * place->along - c * place->left, angle,
                        (float)column / (float)columns + u,
                        (float)row / (float)rows + v,
                        (float)(column + 1) / (float)columns - u,
                        (float)(row + 1) / (float)rows - v);
}

/* The frame of the heading, if the cell of the post is in sight. */
void _pc_draw_post(PC_GRAPHICS *g, const PC_TEXTURE *atlas, _PC_POST place,
                      const PC_VEC2 foot, float degrees,
                      const _PC_SCOPE *scope)
{
    const int frame = (int)floorf(degrees / 22.5f + 0.5f) &
                      (FRAMES * FRAMES - 1);

    if (_pc_is_in_sight(scope, foot,
                        hypotf(place.along, place.left) +
                            hypotf(place.width, place.height) / 2.0f)) {
        draw_cell(g, atlas, &place, foot, degrees, frame % FRAMES, FRAMES,
                  frame / FRAMES, FRAMES);
    }
}

/* The post's cell, or its shadow's, which is square whatever the post's. */
static void draw_flat(PC_GRAPHICS *g, const PC_POST_ART *art, bool shadow,
                      _PC_POST place, const PC_VEC2 foot, float degrees,
                      const _PC_SCOPE *scope)
{
    if (shadow) {
        place.width = place.height = SHADOW_SIDE;
    }
    _pc_draw_post(g, shadow ? art->shadow : art->post, place, foot, degrees,
                  scope);
}

void _pc_draw_flat_lamp(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                        bool shadow, const PC_PROP *lamp,
                        const _PC_SCOPE *scope)
{
    const int kind = lamp->kind - PC_PROP_LAMP;

    draw_flat(g, &scene->lamps[kind], shadow, lamp_posts[kind], lamp->foot,
              lamp->angle, scope);
}

void _pc_draw_flat_signal(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                          bool shadow, const PC_LIGHT *light, int lit,
                          const _PC_SCOPE *scope)
{
    draw_flat(g, &scene->signal, shadow, signal_post, light->foot,
              light->angle, scope);
    if (!shadow && scene->signal.post != NULL &&
        _pc_is_in_sight(scope, light->foot, 46.0f)) {
        /* It makes its own light; the lit lamp is where the post has it. */
        draw_cell(g, scene->lens_texture, &lens, light->foot, light->angle,
                  lit, LENSES, 0, 1);
    }
}
