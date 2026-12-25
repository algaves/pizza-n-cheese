/* Reads the level and loads what its ground is baked from. */
#include <stdio.h>

#include "pc/image.h"
#include "pc/system.h"

#include "drive_scene_internal.h"

/* Far from every zone and road of a level: plain paving. */
#define OUTER_PIXEL 100000.0f

static bool read_level(PC_DRIVE_SCENE *scene)
{
    static char text[PC_MAX_LEVEL_BYTES];
    char path[1024], error[128];

    if (!pc_get_asset_path(path, sizeof(path), "level.txt")) {
        return false;
    }
    if (!pc_read_text_file(path, text, sizeof(text))) {
        fprintf(stderr, "Cannot read %s, or it is too long\n", path);
        return false;
    }
    if (!pc_parse_level(&scene->level, text, error, sizeof(error))) {
        fprintf(stderr, "%s: %s\n", path, error);
        return false;
    }
    if (!pc_build_road_network(&scene->roads, &scene->level)) {
        fprintf(stderr, "%s: road %d is too long\n", path, scene->roads.count);
        return false;
    }
    return true;
}

static bool load_source(PC_GROUND_PICTURE *ground, PC_SOURCE *source,
                        const char *name, int width, int height)
{
    char path[1024];
    PC_IMAGE *image;

    if (!pc_get_asset_path(path, sizeof(path), name)) {
        return false;
    }
    image = pc_load_image(path);
    if (image == NULL) {
        return false;
    }
    ground->sources[ground->source_count++] = image;
    if (pc_get_image_width(image) != width ||
        pc_get_image_height(image) != height) {
        fprintf(stderr, "%s is not %d by %d\n", path, width, height);
        return false;
    }
    source->pixels = pc_get_image_pixels(image, &source->pitch);

    return true;
}

static bool load_art(PC_GROUND_PICTURE *ground)
{
    static const char *const names[PC_TERRAIN_COUNT] = {
        [PC_TERRAIN_DIRT] = "ground/dirt.png",
        [PC_TERRAIN_GRAVEL] = "ground/gravel.png",
        [PC_TERRAIN_GRASS] = "ground/grass.png",
        [PC_TERRAIN_SAND] = "ground/sand.png",
        [PC_TERRAIN_MUD] = "ground/mud.png",
        [PC_TERRAIN_WATER] = "ground/water.png",
        [PC_TERRAIN_ICE] = "ground/ice.png",
    };
    PC_GROUND_ART *art = &ground->art;
    int i;

    for (i = 0; i < PC_TERRAIN_COUNT; i++) {
        if (names[i] != NULL &&
            !load_source(ground, &art->terrain[i], names[i], PC_SOURCE_SIDE,
                         PC_SOURCE_SIDE)) {
            return false;
        }
    }

    return load_source(ground, &art->wang, "ground/asphalt_wang.png",
                       4 * PC_PIECE_SIDE, 4 * PC_PIECE_SIDE) &&
           load_source(ground, &art->paving, "ground/paving.png",
                       4 * PC_PIECE_SIDE, PC_PIECE_SIDE) &&
           load_source(ground, &art->detail, "ground/detail.png",
                       PC_SOURCE_SIDE, PC_SOURCE_SIDE);
}

/* The two that need no camera. */
static bool bake_backdrop(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    PC_GROUND_PICTURE *ground = &scene->ground;
    const float origin = pc_get_ground_origin(&ground->cache);
    const int side = PC_GROUND_CHUNKS * PC_OVERVIEW_TEXELS;
    PC_IMAGE *overview = pc_create_image(side, side);
    uint8_t *pixels;
    int pitch;

    if (overview == NULL) {
        return false;
    }
    pixels = pc_get_image_pixels(overview, &pitch);
    pc_bake_overview(&scene->level, &scene->roads, &ground->art,
                     &ground->nearby, origin, origin, PC_GROUND_CHUNKS, pixels,
                     pitch);
    ground->overview = pc_create_opaque_texture(g, overview);
    pc_destroy_image(overview);

    pixels = pc_get_image_pixels(ground->chunk, &pitch);
    pc_bake_chunk(&scene->level, &scene->roads, &ground->art, OUTER_PIXEL,
                  OUTER_PIXEL, pixels, pitch);
    ground->outer = pc_create_opaque_texture(g, ground->chunk);

    return ground->overview != NULL && ground->outer != NULL;
}

bool _pc_load_ground(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    PC_GROUND_PICTURE *ground = &scene->ground;

    pc_init_ground_cache(&ground->cache, PC_GROUND_CHUNKS);
    ground->chunk = pc_create_image(PC_CHUNK_IMAGE, PC_CHUNK_IMAGE);
    if (!read_level(scene) || ground->chunk == NULL || !load_art(ground) ||
        !bake_backdrop(scene, g)) {
        return false;
    }
    ground->graphics = g;
    if (scene->world.view.zoom > 0.0f) { /* a reload mid-scene */
        _pc_fill_ground(scene);
    }
    return true;
}

void _pc_unload_ground(PC_DRIVE_SCENE *scene)
{
    PC_GROUND_PICTURE *ground = &scene->ground;
    int i;

    for (i = 0; i < PC_GROUND_SLOTS; i++) {
        pc_destroy_texture(ground->chunks[i]);
        ground->chunks[i] = NULL;
    }
    for (i = 0; i < ground->source_count; i++) {
        pc_destroy_image(ground->sources[i]);
    }
    pc_destroy_texture(ground->overview);
    pc_destroy_texture(ground->outer);
    pc_destroy_image(ground->chunk);
    ground->source_count = 0;
    ground->overview = ground->outer = NULL;
    ground->chunk = NULL;
    ground->graphics = NULL;
}
