/*
 * The pictures of assets/props/, for posts and trees with height, used at the
 * size they are made. Those of a set go together: with one missing, none of
 * them is used.
 */
#include <stdio.h>
#include <string.h>

#include "pc/image.h"

#include "drive_scene_internal.h"
#include "tall_art_internal.h"

static PC_TEXTURE *load(PC_GRAPHICS *g, const char *name, bool *broken)
{
    char path[64];

    snprintf(path, sizeof(path), "props/%s.png", name);

    return _pc_load_picture(g, path, 1, 1.0f, broken);
}

void _pc_load_post_parts(PC_POST_PARTS *art, PC_GRAPHICS *g, bool *broken)
{
    const bool shadows = strcmp(pc_get_graphics_name(g), "software") != 0;

    art->foot = load(g, "post_foot", broken);
    art->pole = load(g, "post_pole", broken);
    art->lamp_arm = load(g, "lamp_arm", broken);
    art->lamp_head = load(g, "lamp_head", broken);
    art->signal_arm = load(g, "signal_arm", broken);
    art->signal_head = load(g, "signal_head", broken);
    art->signal_lens = load(g, "signal_lens", broken);
    art->signal_sides = load(g, "signal_sides", broken);
    art->lamps = art->foot != NULL && art->pole != NULL &&
                 art->lamp_arm != NULL && art->lamp_head != NULL;
    art->signal = art->foot != NULL && art->pole != NULL &&
                  art->signal_arm != NULL && art->signal_head != NULL &&
                  art->signal_lens != NULL && art->signal_sides != NULL;
    if (shadows && art->lamps) {
        art->lamp_shadows[0] = load(g, "lamp_shadow", broken);
        art->lamp_shadows[1] = load(g, "lamp_double_shadow", broken);
    }
    if (shadows && art->signal) {
        art->signal_shadow = load(g, "signal_shadow", broken);
    }
}

void _pc_unload_post_parts(PC_POST_PARTS *art)
{
    pc_destroy_texture(art->foot);
    pc_destroy_texture(art->pole);
    pc_destroy_texture(art->lamp_arm);
    pc_destroy_texture(art->lamp_head);
    pc_destroy_texture(art->signal_arm);
    pc_destroy_texture(art->signal_head);
    pc_destroy_texture(art->signal_lens);
    pc_destroy_texture(art->signal_sides);
    pc_destroy_texture(art->lamp_shadows[0]);
    pc_destroy_texture(art->lamp_shadows[1]);
    pc_destroy_texture(art->signal_shadow);
    memset(art, 0, sizeof(*art));
}
