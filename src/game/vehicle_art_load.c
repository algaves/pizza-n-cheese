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
    return _pc_set_body_atlas(&scene->fleet[scene->world.car_damage.kind], g,
                              PC_INTACT, atlas);
}

PC_IMAGE *_pc_load_optional_image(const char *name, const char *suffix,
                                  bool *broken)
{
    char file_name[64];

    snprintf(file_name, sizeof(file_name), "sprites/%s%s.png", name, suffix);
    return _pc_load_optional_file(file_name, broken);
}

PC_IMAGE *_pc_load_optional_file(const char *file_name, bool *broken)
{
    char path[1024];
    PC_IMAGE *image;
    FILE *file;

    if (!pc_get_asset_path(path, sizeof(path), file_name)) {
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

/* The looks of assets/sprites/<name>*.png; false if one is broken. */
static bool load_looks(PC_VEHICLE_ART *art, PC_GRAPHICS *g, const char *name)
{
    static const char *const suffixes[PC_LOOKS] = {"", "_dented", "_wrecked"};
    bool broken = false;
    int look;

    for (look = 0; look < PC_LOOKS && !broken; look++) {
        PC_IMAGE *body = _pc_load_optional_image(name, suffixes[look], &broken);

        if (body != NULL) {
            broken = !_pc_set_body_atlas(art, g, (PC_DAMAGE_LOOK)look, body);
        }
        pc_destroy_image(body);
    }
    return !broken;
}

/*
 * Without them the player's car keeps its one picture, another kind looks like
 * the player's and a paint like its kind's own colour.
 */
bool _pc_load_vehicle_art(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    bool broken = false;
    char name[32];
    int i, p;

    for (i = 0; i < PC_FLEET_KINDS && !broken; i++) {
        PC_VEHICLE_ART *art = &scene->fleet[i];
        PC_IMAGE *shadow =
            _pc_load_optional_image(pc_fleet[i].name, "_shadow", &broken);

        if (shadow != NULL) {
            broken = !_pc_set_shadow_atlas(art, g, shadow) || broken;
        }
        pc_destroy_image(shadow);
        broken = broken || !load_looks(art, g, pc_fleet[i].name);
    }
    for (i = 0; i < PC_FLEET_KINDS && !broken; i++) {
        for (p = 0; p < PC_PAINTS - 1 && !broken; p++) {
            if (pc_fleet[i].paints[p] != NULL) {
                snprintf(name, sizeof(name), "%s_%s", pc_fleet[i].name,
                         pc_fleet[i].paints[p]);
                broken = !load_looks(&scene->paints[i][p], g, name);
            }
        }
    }
    return !broken && _pc_load_doors(scene, g);
}

static void unload_art(PC_VEHICLE_ART *art)
{
    int look, i;

    for (look = 0; look < PC_LOOKS; look++) {
        for (i = 0; i < PC_CAR_LEVELS; i++) {
            pc_destroy_texture(art->levels[look][i]);
            art->levels[look][i] = NULL;
        }
    }
    pc_destroy_texture(art->shadow);
    art->shadow = NULL;
}

void _pc_unload_vehicle_art(PC_DRIVE_SCENE *scene)
{
    int i, p;

    for (i = 0; i < PC_FLEET_KINDS; i++) {
        unload_art(&scene->fleet[i]);
        unload_art(&scene->doors[i]);
    }
    for (i = 0; i < PC_FLEET_KINDS; i++) {
        for (p = 0; p < PC_PAINTS - 1; p++) {
            unload_art(&scene->paints[i][p]);
        }
    }
}
