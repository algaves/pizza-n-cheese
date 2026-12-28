/*
 * The pictures of assets/props/, for posts and trees with height, used at the
 * size they are made. Those of a set go together: with one missing, none of
 * them is used.
 */
#include <stdio.h>
#include <string.h>

#include "pc/image.h"

#include "drive_scene_internal.h"
#include "prop_art_internal.h"

static PC_TEXTURE *load(PC_GRAPHICS *g, const char *name, bool *broken)
{
    char path[64];

    snprintf(path, sizeof(path), "props/%s.png", name);

    return _pc_load_picture(g, path, 1, 1.0f, broken);
}

/* Every face of every post; opaque, so that it is drawn without blending. */
static PC_TEXTURE *load_faces(PC_GRAPHICS *g, bool *broken)
{
    PC_IMAGE *image = _pc_load_optional_file("props/posts.png", broken);
    PC_TEXTURE *texture = NULL;

    if (image != NULL) {
        texture = pc_create_opaque_texture(g, image);
        *broken = *broken || texture == NULL;
        pc_destroy_image(image);
    }
    return texture;
}

void _pc_load_post_parts(PC_POST_PARTS *art, PC_GRAPHICS *g, bool *broken)
{
    const bool shadows = strcmp(pc_get_graphics_name(g), "software") != 0;

    art->faces = load_faces(g, broken);
    art->lit = load(g, "posts_lit", broken);
    art->lamps = art->faces != NULL;
    art->signal = art->faces != NULL && art->lit != NULL;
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
    pc_destroy_texture(art->faces);
    pc_destroy_texture(art->lit);
    pc_destroy_texture(art->lamp_shadows[0]);
    pc_destroy_texture(art->lamp_shadows[1]);
    pc_destroy_texture(art->signal_shadow);
    memset(art, 0, sizeof(*art));
}
