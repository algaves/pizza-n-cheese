/*
 * The instrument's map: the whole level seen flat, painted from its data when
 * it loads, so that it can never disagree with what is driven on.
 */
#include "pc/image.h"

#include "drive_scene_internal.h"

/* Plain colours until the instrument's art sets them. */
static PC_COLOR get_color(const PC_SPOT *spot)
{
    static const PC_COLOR sea = {38, 92, 128, 255}, road = {236, 232, 220, 255},
                          building = {150, 98, 80, 255},
                          sand = {214, 188, 136, 255},
                          green = {112, 148, 84, 255},
                          paved = {168, 160, 146, 255};

    if (spot->building != NULL) {
        return building;
    }
    if (spot->bridge || (spot->road.roads > 0 && spot->road.edge < 0.0f)) {
        return road;
    }
    if (spot->terrain == PC_TERRAIN_WATER || spot->terrain == PC_TERRAIN_SEA) {
        return sea;
    }
    if (spot->terrain == PC_TERRAIN_SAND) {
        return sand;
    }
    return spot->terrain == PC_TERRAIN_GRASS ? green : paved;
}

bool _pc_load_minimap(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    PC_IMAGE *image = pc_create_image(_PC_MINIMAP_SIDE, _PC_MINIMAP_SIDE);
    uint8_t *pixels;
    int pitch, x, y;

    if (image == NULL) {
        return false;
    }
    pixels = pc_get_image_pixels(image, &pitch);
    for (y = 0; y < _PC_MINIMAP_SIDE; y++) {
        for (x = 0; x < _PC_MINIMAP_SIDE; x++) {
            uint8_t *out = pixels + y * pitch + x * 4;
            PC_SPOT spot;
            PC_COLOR c;

            pc_get_level_spot(
                &spot, &scene->level, &scene->roads,
                (x + 0.5f) * _PC_MINIMAP_TEXEL - _PC_MINIMAP_REACH,
                (y + 0.5f) * _PC_MINIMAP_TEXEL - _PC_MINIMAP_REACH);
            c = get_color(&spot);
            out[0] = c.r;
            out[1] = c.g;
            out[2] = c.b;
            out[3] = c.a;
        }
    }
    scene->minimap = pc_create_opaque_texture(g, image);
    pc_destroy_image(image);

    return scene->minimap != NULL;
}
