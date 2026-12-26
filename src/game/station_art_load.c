/* The pictures of the filling stations' canopies. */
#include <string.h>

#include "pc/image.h"

#include "drive_scene_internal.h"

PC_TEXTURE *_pc_load_picture(PC_GRAPHICS *g, const char *path, int reduction,
                             float opacity, bool *broken)
{
    PC_IMAGE *image = _pc_load_optional_file(path, broken);
    PC_IMAGE *reduced;
    PC_TEXTURE *texture;

    if (image == NULL) {
        return NULL;
    }
    /* At 1 only its edges' hidden colours change. */
    reduced = pc_create_reduced_image(image,
                                      pc_get_image_width(image) / reduction);
    pc_destroy_image(image);
    if (reduced == NULL) {
        *broken = true;
        return NULL;
    }
    if (opacity < 1.0f) {
        _pc_fade_image(reduced, opacity);
    }
    texture = pc_create_texture(g, reduced);
    *broken = *broken || texture == NULL;
    pc_destroy_image(reduced);

    return texture;
}

bool _pc_load_station(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    PC_CANOPY_ART *art = &scene->canopy;
    bool broken = false;

    art->roof =
        _pc_load_picture(g, "sprites/gas_canopy.png", 1, 1.0f, &broken);
    art->base =
        _pc_load_picture(g, "sprites/gas_canopy_base.png", 1, 1.0f, &broken);
    /* The CPU renderer tints slowly, and does not draw the shadow. */
    if (strcmp(pc_get_graphics_name(g), "software") == 0) {
        art->faded = _pc_load_picture(g, "sprites/gas_canopy.png", 1,
                                      _PC_FADED, &broken);
    } else {
        art->shadow = _pc_load_picture(g, "sprites/gas_canopy_shadow.png", 1,
                                       1.0f, &broken);
    }
    return !broken;
}

void _pc_unload_station(PC_DRIVE_SCENE *scene)
{
    pc_destroy_texture(scene->canopy.roof);
    pc_destroy_texture(scene->canopy.base);
    pc_destroy_texture(scene->canopy.shadow);
    pc_destroy_texture(scene->canopy.faded);
    memset(&scene->canopy, 0, sizeof(scene->canopy));
}
