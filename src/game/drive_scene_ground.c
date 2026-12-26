/* Reads the level and loads what its ground is baked from. */
#include <stdio.h>

#include "pc/image.h"
#include "pc/system.h"

#include "drive_scene_internal.h"

/*
 * Far from all that a level has: plain paving, or open sea. A whole number and
 * a half of PC_SEA_SIDE texels, as the grid of chunks starts, so they join.
 */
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
        if (scene->roads.count < scene->level.road_count ||
            scene->level.island_count + scene->level.cover_count == 0) {
            fprintf(stderr, "%s: road %d is too long\n", path,
                    scene->roads.count);
        } else {
            fprintf(stderr, "%s: the last road, or all the islands, areas and "
                            "paths together, are too long\n", path);
        }
        return false;
    }
    return true;
}

/* All of them, as the level may have any. */
static bool load_art(PC_GROUND_PICTURE *ground)
{
    static const char *const names[PC_PICTURES] = {
        [PC_PICTURE_DIRT] = "dirt",
        [PC_PICTURE_GRAVEL] = "gravel",
        [PC_PICTURE_GRASS] = "grass",
        [PC_PICTURE_SAND] = "sand",
        [PC_PICTURE_MUD] = "mud",
        [PC_PICTURE_WATER] = "water",
        [PC_PICTURE_ICE] = "ice",
        [PC_PICTURE_MEADOW] = "meadow",
        [PC_PICTURE_FAIRWAY] = "fairway",
        [PC_PICTURE_GREEN] = "green",
        [PC_PICTURE_BUNKER] = "bunker",
        [PC_PICTURE_WHEAT] = "wheat",
        [PC_PICTURE_CROP] = "crop",
        [PC_PICTURE_CONCRETE] = "concrete",
        [PC_PICTURE_SHALLOWS] = "shallows",
        [PC_PICTURE_SAND_WET] = "sand_wet",
        [PC_PICTURE_DETAIL] = "detail",
        [PC_PICTURE_FOAM] = "foam",
        [PC_PICTURE_SEA] = "sea",
        [PC_PICTURE_WANG] = "asphalt_wang",
        [PC_PICTURE_PAVING] = "paving",
        [PC_PICTURE_PAVING_PROMENADE] = "paving_promenade",
        [PC_PICTURE_PAVING_BRICK] = "paving_brick",
        [PC_PICTURE_PAVING_STONE] = "paving_stone",
        [PC_PICTURE_QUAY] = "quay",
        [PC_PICTURE_PLANKS] = "planks",
        [PC_PICTURE_MARKS] = "runway_marks",
        [PC_PICTURE_JOINT] = "joint",
        [PC_PICTURE_RAILING] = "railing",
    };
    int i;

    for (i = 0; i < PC_PICTURES; i++) {
        PC_SOURCE *source = &ground->art.pictures[i];
        char name[64], path[1024];
        PC_IMAGE *image;

        snprintf(name, sizeof(name), "ground/%s.png", names[i]);
        if (!pc_get_asset_path(path, sizeof(path), name)) {
            return false;
        }
        image = pc_load_image(path);
        if (image == NULL) {
            /* Without another paving the common one is laid. */
            if (i >= PC_PICTURE_PAVING_PROMENADE &&
                i <= PC_PICTURE_PAVING_STONE) {
                continue;
            }
            return false;
        }
        ground->sources[ground->source_count++] = image;
        if (pc_get_image_width(image) != pc_picture_sizes[i][0] ||
            pc_get_image_height(image) != pc_picture_sizes[i][1]) {
            fprintf(stderr, "%s is not %d by %d\n", path,
                    pc_picture_sizes[i][0], pc_picture_sizes[i][1]);
            return false;
        }
        source->pixels = pc_get_image_pixels(image, &source->pitch);
    }
    return true;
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
        _pc_drop_chunk(ground, i);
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
