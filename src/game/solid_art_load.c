/*
 * The crates' and the cone's pictures of assets/props/, used at the size they
 * are made. Without one, its body is drawn as its flat sprite.
 */
#include "drive_scene_internal.h"

/* Opaque, so that it is drawn without blending; NULL if it is not there. */
static PC_TEXTURE *load_opaque(PC_GRAPHICS *g, const char *path, bool *broken)
{
    PC_IMAGE *image = _pc_load_optional_file(path, broken);
    PC_TEXTURE *texture = NULL;

    if (image != NULL) {
        texture = pc_create_opaque_texture(g, image);
        *broken = *broken || texture == NULL;
        pc_destroy_image(image);
    }
    return texture;
}

bool _pc_load_solids(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    bool broken = false;

    scene->crate_art[0] = load_opaque(g, "props/crate.png", &broken);
    scene->crate_art[1] = load_opaque(g, "props/heavy_crate.png", &broken);
    scene->cone_stand =
        _pc_load_picture(g, "props/cone_stand.png", 1, 1.0f, &broken);
    scene->cone_fall =
        _pc_load_picture(g, "props/cone_fall.png", 1, 1.0f, &broken);

    return !broken;
}

void _pc_unload_solids(PC_DRIVE_SCENE *scene)
{
    pc_destroy_texture(scene->crate_art[0]);
    pc_destroy_texture(scene->crate_art[1]);
    pc_destroy_texture(scene->cone_stand);
    pc_destroy_texture(scene->cone_fall);
    scene->crate_art[0] = scene->crate_art[1] = NULL;
    scene->cone_stand = scene->cone_fall = NULL;
}
