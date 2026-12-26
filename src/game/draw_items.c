/* The items on the streets (DESIGN.md, "Icons"), under the vehicles. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "drive_scene_internal.h"

#define SIDE 32.0f        /* world pixels of a picture */
#define SHADOW_SIDE 64.0f
#define BOB_STEPS 240     /* two seconds, up and down */
#define BOB 1.5f          /* world pixels, away from the shadow */

bool _pc_load_items(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    static const char *const names[PC_ITEM_KINDS] = {
        [PC_ITEM_FUEL] = "fuel",
        [PC_ITEM_WRENCH] = "wrench",
        [PC_ITEM_HELM] = "helm",
    };
    const bool software = strcmp(pc_get_graphics_name(g), "software") == 0;
    char path[64];
    bool broken = false;
    int i;

    for (i = 0; i < PC_ITEM_KINDS; i++) {
        snprintf(path, sizeof(path), "icons/item_%s.png", names[i]);
        scene->item_art[i] = _pc_load_picture(g, path, 2, 1.0f, &broken);
        if (!software) { /* as the trees: no shadow there */
            snprintf(path, sizeof(path), "icons/item_%s_shadow.png", names[i]);
            scene->item_shadows[i] =
                _pc_load_picture(g, path, 1, 1.0f, &broken);
        }
    }
    return !broken;
}

void _pc_unload_items(PC_DRIVE_SCENE *scene)
{
    int i;

    for (i = 0; i < PC_ITEM_KINDS; i++) {
        pc_destroy_texture(scene->item_art[i]);
        pc_destroy_texture(scene->item_shadows[i]);
        scene->item_art[i] = scene->item_shadows[i] = NULL;
    }
}

/* Never turned, so that its light stays with the world's. */
static void draw_square(PC_GRAPHICS *g, const PC_TEXTURE *texture, float x,
                        float y, float side)
{
    const PC_SPRITE sprite = {texture, side, side};

    if (texture != NULL) {
        pc_draw_sprite(g, &sprite, x, y, 0.0f);
    }
}

void _pc_draw_items(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                    const _PC_SCOPE *scope)
{
    const PC_WORLD *w = &scene->world;
    int i;

    for (i = 0; i < w->item_count; i++) {
        const PC_ITEM *item = &w->items[i];
        /* Not all of them together. */
        const uint32_t step = w->traffic.step + (uint32_t)i * 67u;
        const float up =
            BOB * sinf((float)(step % BOB_STEPS) / BOB_STEPS * 6.2831853f);

        if (item->wait > 0 ||
            !_pc_is_in_sight(scope, item->at, SHADOW_SIDE * 0.7072f)) {
            continue;
        }
        draw_square(g, scene->item_shadows[item->kind], item->at[0],
                    item->at[1], SHADOW_SIDE);
        draw_square(g, scene->item_art[item->kind], item->at[0] - up,
                    item->at[1] - up, SIDE);
    }
}
