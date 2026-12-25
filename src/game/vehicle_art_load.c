/* Reads the vehicles' atlases, all of them optional. */
#include <stdio.h>

#include "pc/image.h"
#include "pc/system.h"

#include "drive_scene_internal.h"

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
