/* The vehicles' atlases as textures. All of them are optional. */
#include <stdio.h>

#include "pc/image.h"
#include "pc/system.h"

#include "drive_scene_internal.h"

/* Texels per world pixel in the shadow atlases (see DESIGN.md). */
#define SHADOW_TEXELS 2.0f

bool _pc_set_body_atlas(PC_VEHICLE_ART *art, PC_GRAPHICS *g,
                        PC_DAMAGE_LOOK look, const PC_IMAGE *atlas)
{
    const int width = pc_get_image_width(atlas);
    int i;

    for (i = 0; i < PC_CAR_LEVELS; i++) {
        PC_IMAGE *reduced = pc_create_reduced_image(atlas, width >> i);

        pc_destroy_texture(art->levels[look][i]);
        art->levels[look][i] = pc_create_texture(g, reduced);
        pc_destroy_image(reduced);
        if (art->levels[look][i] == NULL) {
            return false;
        }
    }
    return true;
}

bool _pc_set_shadow_atlas(PC_VEHICLE_ART *art, PC_GRAPHICS *g,
                          const PC_IMAGE *atlas)
{
    pc_destroy_texture(art->shadow);
    art->shadow = pc_create_texture(g, atlas);
    art->shadow_width =
        (float)pc_get_image_width(atlas) / _PC_ATLAS_COLUMNS / SHADOW_TEXELS;
    art->shadow_height =
        (float)pc_get_image_height(atlas) / _PC_ATLAS_COLUMNS / SHADOW_TEXELS;
    return art->shadow != NULL;
}

bool pc_set_drive_car_atlas(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g,
                            const PC_IMAGE *atlas)
{
    return _pc_set_body_atlas(&scene->fleet[PC_FLEET_SEDAN], g, PC_INTACT,
                              atlas);
}

/* NULL if the asset is not there; *broken if it is but cannot be read. */
static PC_IMAGE *load_optional(const char *kind, const char *suffix,
                               bool *broken)
{
    char name[64], path[1024];
    PC_IMAGE *image;
    FILE *file;

    snprintf(name, sizeof(name), "sprites/%s%s.png", kind, suffix);
    if (!pc_get_asset_path(path, sizeof(path), name)) {
        *broken = true;
        return NULL;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        return NULL;
    }
    fclose(file);
    image = pc_load_image(path);
    *broken = *broken || image == NULL;

    return image;
}

/*
 * Without them the player's car keeps its one picture, and a parked kind looks
 * like the sedan.
 */
bool _pc_load_vehicle_art(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    static const char *const suffixes[PC_LOOKS] = {"", "_dented", "_wrecked"};
    bool broken = false;
    int kind, look;

    for (kind = 0; kind < PC_FLEET_KINDS && !broken; kind++) {
        PC_VEHICLE_ART *art = &scene->fleet[kind];
        PC_IMAGE *shadow =
            load_optional(pc_fleet[kind].name, "_shadow", &broken);

        if (shadow != NULL) {
            broken = !_pc_set_shadow_atlas(art, g, shadow) || broken;
        }
        pc_destroy_image(shadow);
        for (look = 0; look < PC_LOOKS && !broken; look++) {
            PC_IMAGE *body = load_optional(pc_fleet[kind].name,
                                           suffixes[look], &broken);

            if (body != NULL) {
                broken = !_pc_set_body_atlas(art, g, (PC_DAMAGE_LOOK)look,
                                             body);
            }
            pc_destroy_image(body);
        }
    }
    return !broken;
}

void _pc_unload_vehicle_art(PC_DRIVE_SCENE *scene)
{
    int kind, look, i;

    for (kind = 0; kind < PC_FLEET_KINDS; kind++) {
        PC_VEHICLE_ART *art = &scene->fleet[kind];

        for (look = 0; look < PC_LOOKS; look++) {
            for (i = 0; i < PC_CAR_LEVELS; i++) {
                pc_destroy_texture(art->levels[look][i]);
                art->levels[look][i] = NULL;
            }
        }
        pc_destroy_texture(art->shadow);
        art->shadow = NULL;
    }
}
