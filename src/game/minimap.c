/*
 * The instrument's map: the whole level seen flat, painted from its data when
 * it loads, so that it can never disagree with what is driven on. Buildings
 * are left out: the streets read better without them.
 */
#include <math.h>
#include <string.h>

#include "pc/image.h"

#include "drive_scene_internal.h"

static const PC_COLOR sea = {47, 106, 134, 255}, road = {243, 233, 208, 255},
                      bridge = {224, 130, 60, 255},
                      lake = {95, 160, 168, 255},
                      paved = {167, 157, 134, 255},
                      hard = {201, 194, 176, 255},
                      green = {127, 154, 88, 255},
                      sand = {210, 178, 122, 255};

static PC_COLOR get_color(const PC_SPOT *spot)
{
    if (spot->bridge) {
        return bridge;
    }
    if (spot->road.roads > 0 && spot->road.edge < 0.0f) {
        return road;
    }
    if (spot->terrain == PC_TERRAIN_SEA) {
        return sea;
    }
    if (spot->terrain == PC_TERRAIN_WATER) {
        return lake;
    }
    switch (spot->surface) {
    case PC_SURFACE_GRASS:
    case PC_SURFACE_MEADOW:
    case PC_SURFACE_FAIRWAY:
    case PC_SURFACE_GREEN:
    case PC_SURFACE_WHEAT:
    case PC_SURFACE_CROP:
        return green;
    case PC_SURFACE_SAND:
    case PC_SURFACE_BUNKER:
        return sand;
    case PC_SURFACE_WATER:
    case PC_SURFACE_ICE:
        return lake;
    case PC_SURFACE_CONCRETE:
    case PC_SURFACE_QUAY:
    case PC_SURFACE_PLANKS:
    case PC_SURFACE_RUNWAY:
    case PC_SURFACE_LOT:
        return hard;
    case PC_SURFACE_ASPHALT:
        return spot->paved ? paved : hard;
    default:
        return paved;
    }
}

static void find_markers(PC_DRIVE_SCENE *scene)
{
    PC_INSTRUMENT *in = &scene->instrument;
    int i;

    in->marker_count = 0;
    for (i = 0; i < scene->level.building_count; i++) {
        const PC_BUILDING *b = &scene->level.buildings[i];
        PC_HUD picture;

        if (b->look == NULL || in->marker_count == PC_MAX_MARKERS) {
            continue;
        }
        if (strcmp(b->look->name, "garage") == 0) {
            picture = PC_HUD_WRENCH;
        } else if (strcmp(b->look->name, "gas_station") == 0) {
            picture = PC_HUD_FUEL;
        } else {
            continue;
        }
        in->markers[in->marker_count].at[0] = b->left + b->width / 2.0f;
        in->markers[in->marker_count].at[1] = b->top + b->height / 2.0f;
        in->markers[in->marker_count].picture = picture;
        in->marker_count++;
    }
}

bool _pc_load_minimap(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    const float half = PC_GROUND_CHUNKS * PC_CHUNK_PIXELS / 2.0f;
    PC_IMAGE *image = pc_create_image(_PC_MINIMAP_SIDE, _PC_MINIMAP_SIDE);
    uint8_t *pixels;
    int pitch, x, y;

    if (image == NULL) {
        return false;
    }
    find_markers(scene);
    pixels = pc_get_image_pixels(image, &pitch);
    for (y = 0; y < _PC_MINIMAP_SIDE; y++) {
        for (x = 0; x < _PC_MINIMAP_SIDE; x++) {
            const float wx =
                (x + 0.5f) * _PC_MINIMAP_TEXEL - _PC_MINIMAP_REACH;
            const float wy =
                (y + 0.5f) * _PC_MINIMAP_TEXEL - _PC_MINIMAP_REACH;
            uint8_t *out = pixels + y * pitch + x * 4;
            PC_COLOR c = sea;

            if (fabsf(wx) < half && fabsf(wy) < half) {
                PC_SPOT spot;

                pc_get_level_spot(&spot, &scene->level, &scene->roads, wx, wy);
                c = get_color(&spot);
            }
            out[0] = c.r;
            out[1] = c.g;
            out[2] = c.b;
            out[3] = c.a;
        }
    }
    scene->instrument.map = pc_create_opaque_texture(g, image);
    pc_destroy_image(image);

    return scene->instrument.map != NULL;
}
