/* Reads the level and bakes its ground into textures. */
#include <stdio.h>

#include "pc/image.h"
#include "pc/system.h"

#include "drive_scene_internal.h"

#define LEVEL_BYTES 16384
/* Far from every zone and road of a level: plain paving. */
#define OUTER_PIXEL 100000.0f

static bool read_level(PC_DRIVE_SCENE *scene)
{
    static char text[LEVEL_BYTES];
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
    pc_build_road_network(&scene->roads, &scene->level);

    return true;
}

/* The source pictures, held while baking. */
typedef struct SOURCES {
    PC_IMAGE *images[PC_TERRAIN_COUNT + 3];
    int count;
} SOURCES;

static bool load_source(SOURCES *sources, PC_SOURCE *source, const char *name,
                        int width, int height)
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
    sources->images[sources->count++] = image;
    if (pc_get_image_width(image) != width ||
        pc_get_image_height(image) != height) {
        fprintf(stderr, "%s is not %d by %d\n", path, width, height);
        return false;
    }
    source->pixels = pc_get_image_pixels(image, &source->pitch);

    return true;
}

static bool load_art(SOURCES *sources, PC_GROUND_ART *art)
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
    int i;

    for (i = 0; i < PC_TERRAIN_COUNT; i++) {
        if (names[i] != NULL &&
            !load_source(sources, &art->terrain[i], names[i], PC_SOURCE_SIDE,
                         PC_SOURCE_SIDE)) {
            return false;
        }
    }

    return load_source(sources, &art->wang, "ground/asphalt_wang.png",
                       4 * PC_PIECE_SIDE, 4 * PC_PIECE_SIDE) &&
           load_source(sources, &art->paving, "ground/paving.png",
                       4 * PC_PIECE_SIDE, PC_PIECE_SIDE) &&
           load_source(sources, &art->detail, "ground/detail.png",
                       PC_SOURCE_SIDE, PC_SOURCE_SIDE);
}

static bool bake_chunks(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g,
                        const PC_GROUND_ART *art, PC_IMAGE *image)
{
    int pitch, i;
    uint8_t *pixels = pc_get_image_pixels(image, &pitch);

    for (i = 0; i <= _PC_OUTER_CHUNK; i++) {
        float left = _PC_GROUND_ORIGIN +
                     (i % PC_GROUND_CHUNKS) * PC_CHUNK_PIXELS;
        float top = _PC_GROUND_ORIGIN +
                    (i / PC_GROUND_CHUNKS) * PC_CHUNK_PIXELS;

        if (i == _PC_OUTER_CHUNK) {
            left = top = OUTER_PIXEL;
        }
        pc_bake_chunk(&scene->level, &scene->roads, art, left, top, pixels,
                      pitch);
        scene->chunks[i] = pc_create_opaque_texture(g, image);
        if (scene->chunks[i] == NULL) {
            return false;
        }
    }

    return true;
}

bool _pc_load_ground(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    SOURCES sources = {{NULL}, 0};
    PC_GROUND_ART art = {0};
    PC_IMAGE *chunk;
    bool loaded;
    int i;

    if (!read_level(scene)) {
        return false;
    }
    chunk = pc_create_image(PC_CHUNK_IMAGE, PC_CHUNK_IMAGE);
    loaded = chunk != NULL && load_art(&sources, &art) &&
             bake_chunks(scene, g, &art, chunk);
    pc_destroy_image(chunk);
    for (i = 0; i < sources.count; i++) {
        pc_destroy_image(sources.images[i]);
    }

    return loaded;
}

void _pc_unload_ground(PC_DRIVE_SCENE *scene)
{
    int i;

    for (i = 0; i <= _PC_OUTER_CHUNK; i++) {
        pc_destroy_texture(scene->chunks[i]);
        scene->chunks[i] = NULL;
    }
}
