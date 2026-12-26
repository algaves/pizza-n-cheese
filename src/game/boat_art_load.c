/* The pictures of the boats, the ships and the port's crane. All optional. */
#include <math.h>
#include <stdio.h>

#include "drive_scene_internal.h"

/* An atlas's headings are not said but by its shape: see DESIGN.md. */
static int count_rows(const PC_IMAGE *image, int columns, const float cell[2])
{
    const float side = (float)pc_get_image_width(image) / (float)columns *
                       cell[1] / cell[0];
    const int rows = (int)((float)pc_get_image_height(image) / side + 0.5f);

    return rows > 0 ? rows : 1;
}

/* The picture and its copies, each half as large; false on failure. */
static bool set_levels(PC_TEXTURE *levels[PC_BOAT_LEVELS], PC_GRAPHICS *g,
                       const PC_IMAGE *image)
{
    int i;

    for (i = 0; i < PC_BOAT_LEVELS; i++) {
        PC_IMAGE *reduced =
            pc_create_reduced_image(image, pc_get_image_width(image) >> i);

        levels[i] = pc_create_texture(g, reduced);
        pc_destroy_image(reduced);
        if (levels[i] == NULL) {
            return false;
        }
    }
    return true;
}

static bool load_kind(PC_BOAT_ART *art, PC_GRAPHICS *g,
                      const PC_BOAT_LOOK *look, int columns)
{
    bool broken = false;
    char suffix[24];
    PC_IMAGE *image;
    int p;

    for (p = 0; p < PC_BOAT_PAINTS && !broken; p++) {
        if (p > 0 && look->paints[p - 1] == NULL) {
            break;
        }
        snprintf(suffix, sizeof(suffix), "%s%s", p > 0 ? "_" : "",
                 p > 0 ? look->paints[p - 1] : "");
        image = _pc_load_optional_image(look->name, suffix, &broken);
        if (image != NULL) {
            art->rows = count_rows(image, columns, look->cell);
            broken = !set_levels(art->bodies[p], g, image);
            pc_destroy_image(image);
        }
    }
    art->columns = columns;
    image = _pc_load_optional_image(look->name, "_shadow", &broken);
    if (image != NULL) {
        art->shadow = pc_create_texture(g, image);
        broken = broken || art->shadow == NULL;
        pc_destroy_image(image);
    }
    return !broken;
}

bool _pc_load_boats(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    static const PC_BOAT_LOOK crane = {
        .name = "crane", .cell = {_PC_CRANE_WIDTH, _PC_CRANE_LENGTH}};
    int i;

    for (i = 0; i < PC_BOAT_KINDS; i++) {
        if (!load_kind(&scene->boats[i], g, &pc_boats[i],
                       i < PC_BOAT_CARGO ? _PC_ATLAS_COLUMNS : 1)) {
            return false;
        }
    }
    return load_kind(&scene->crane, g, &crane, 1);
}

static void unload(PC_BOAT_ART *art)
{
    int p, i;

    for (p = 0; p < PC_BOAT_PAINTS; p++) {
        for (i = 0; i < PC_BOAT_LEVELS; i++) {
            pc_destroy_texture(art->bodies[p][i]);
            art->bodies[p][i] = NULL;
        }
    }
    pc_destroy_texture(art->shadow);
    art->shadow = NULL;
}

void _pc_unload_boats(PC_DRIVE_SCENE *scene)
{
    int i;

    for (i = 0; i < PC_BOAT_KINDS; i++) {
        unload(&scene->boats[i]);
    }
    unload(&scene->crane);
}
