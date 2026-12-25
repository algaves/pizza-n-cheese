/* The traffic lights: posts and their lit lamps, and the shadows they cast. */
#include <math.h>
#include <string.h>

#include "pc/image.h"

#include "drive_scene_internal.h"

#define FRAMES 4 /* headings along each side of the pictures */
#define LENSES 3
/* World pixels, along the traffic's way and to its left (see DESIGN.md). */
#define MIDDLE_ALONG 16.5f /* a cell's, from the foot */
#define MIDDLE_LEFT 1.5f
#define LENS_SIDE 18.0f
#define LENS_LEFT 3.1f
#define REACH 70.0f /* what is drawn comes no farther from the foot */

static const PC_SPRITE post_cell = {NULL, 48.0f, 18.0f};
static const PC_SPRITE shadow_cell = {NULL, 120.0f, 120.0f};

static PC_TEXTURE *load(PC_GRAPHICS *g, const char *name, bool *broken)
{
    PC_IMAGE *image = _pc_load_optional_image(name, "", broken);
    PC_IMAGE *reduced;
    PC_TEXTURE *texture;

    if (image == NULL) {
        return NULL;
    }
    /* At its full size it is some three times sharper than it is seen. */
    reduced = pc_create_reduced_image(image, pc_get_image_width(image) / 2);
    texture = pc_create_texture(g, reduced);
    *broken = *broken || texture == NULL;
    pc_destroy_image(reduced);
    pc_destroy_image(image);

    return texture;
}

bool _pc_load_lights(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    bool broken = false;

    scene->pole_texture = load(g, "traffic_pole", &broken);
    scene->pole_shadow_texture = load(g, "traffic_pole_shadow", &broken);
    scene->lens_texture = load(g, "traffic_pole_lens", &broken);

    return !broken;
}

static void get_place(const PC_LIGHT *light, float along, float left,
                      PC_VEC2 place)
{
    const float angle = light->angle * 3.14159265358979323846f / 180.0f;

    place[0] = light->foot[0] + cosf(angle) * along + sinf(angle) * left;
    place[1] = light->foot[1] + sinf(angle) * along - cosf(angle) * left;
}

/* The cell lit as for the light's way, turned to it. */
static void draw_cell(PC_GRAPHICS *g, const PC_TEXTURE *atlas, PC_SPRITE cell,
                      const PC_LIGHT *light)
{
    const float step = 360.0f / (FRAMES * FRAMES);
    const int frame = (int)floorf(light->angle / step + 0.5f) &
                      (FRAMES * FRAMES - 1);
    const float u = 0.5f / (float)pc_get_texture_width(atlas);
    const float v = 0.5f / (float)pc_get_texture_height(atlas);
    const int column = frame % FRAMES, row = frame / FRAMES;
    PC_VEC2 at;

    cell.texture = atlas;
    get_place(light, MIDDLE_ALONG, MIDDLE_LEFT, at);
    pc_draw_sprite_part(g, &cell, at[0], at[1],
                        light->angle * 3.14159265358979323846f / 180.0f,
                        (float)column / FRAMES + u, (float)row / FRAMES + v,
                        (float)(column + 1) / FRAMES - u,
                        (float)(row + 1) / FRAMES - v);
}

static bool is_visible(const PC_LIGHT *light, const _PC_SCOPE *scope)
{
    return hypotf(light->foot[0] - scope->center[0],
                  light->foot[1] - scope->center[1]) < scope->radius + REACH;
}

void _pc_draw_light_shadows(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                            const _PC_SCOPE *scope)
{
    const PC_TRAFFIC_MAP *map = &scene->world.traffic.map;
    int i;

    /* Its cells are large and mostly empty, which the CPU pays for too. */
    if (scene->pole_shadow_texture == NULL ||
        strcmp(pc_get_graphics_name(g), "software") == 0) {
        return;
    }
    for (i = 0; i < map->light_count; i++) {
        if (is_visible(&map->lights[i], scope)) {
            draw_cell(g, scene->pole_shadow_texture, shadow_cell,
                      &map->lights[i]);
        }
    }
}

void _pc_draw_lights(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                     const _PC_SCOPE *scope)
{
    static const float along[LENSES] = {
        [PC_LAMP_RED] = 29.8f, [PC_LAMP_AMBER] = 23.6f, [PC_LAMP_GREEN] = 17.4f};
    const PC_TRAFFIC *t = &scene->world.traffic;
    int i;

    if (scene->pole_texture == NULL || scene->lens_texture == NULL) {
        return;
    }
    for (i = 0; i < t->map.light_count; i++) {
        const PC_LIGHT *light = &t->map.lights[i];
        const int lamp = pc_get_lamp(light->controller, light->phase, t->step);
        PC_VEC2 at;

        if (is_visible(light, scope)) {
            draw_cell(g, scene->pole_texture, post_cell, light);
            get_place(light, along[lamp], LENS_LEFT, at);
            /* Round, and it makes its own light: the same however it turns. */
            pc_draw_upright_part(g, scene->lens_texture, at[0], at[1],
                                 LENS_SIDE, (float)lamp / LENSES, 0.0f,
                                 (float)(lamp + 1) / LENSES, 1.0f);
        }
    }
}
