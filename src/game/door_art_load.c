/* The doors' pictures, of the delivery vehicles alone. All are optional. */
#include <string.h>

#include "drive_scene_internal.h"
#include "world_internal.h"

static bool load_kind(PC_VEHICLE_ART *art, PC_GRAPHICS *g, PC_FLEET_KIND kind)
{
    static const char *const suffixes[PC_LOOKS] = {"_door", "_door_dented",
                                                   "_door_wrecked"};
    const char *name = pc_fleet[kind].name;
    bool broken = false;
    PC_IMAGE *image;
    int look;

    for (look = 0; look < PC_LOOKS && !broken; look++) {
        image = _pc_load_optional_image(name, suffixes[look], &broken);
        if (image != NULL) {
            broken = !_pc_set_body_atlas(art, g, (PC_DAMAGE_LOOK)look, image);
        }
        pc_destroy_image(image);
    }
    if (broken || strcmp(pc_get_graphics_name(g), "software") == 0) {
        return !broken;
    }
    image = _pc_load_optional_image(name, "_door_shadow", &broken);
    if (image != NULL) {
        broken = !_pc_set_shadow_atlas(art, g, image);
    }
    pc_destroy_image(image);
    return !broken;
}

bool _pc_load_doors(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    int kind;

    for (kind = 0; kind < PC_FLEET_KINDS; kind++) {
        if (_pc_is_van((PC_FLEET_KIND)kind) &&
            !load_kind(&scene->doors[kind], g, (PC_FLEET_KIND)kind)) {
            return false;
        }
    }
    return true;
}

unsigned _pc_get_doors(const PC_DRIVE_SCENE *scene)
{
    unsigned found = 0;
    int kind;

    for (kind = 0; kind < PC_FLEET_KINDS; kind++) {
        found |= scene->doors[kind].levels[PC_INTACT][0] != NULL ? 1u << kind
                                                                 : 0u;
    }
    return found;
}
