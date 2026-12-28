/* The pictures of the buildings that the level names: assets/buildings/. */
#include <stdio.h>
#include <string.h>

#include "pc/system.h"

#include "drive_scene_internal.h"

/* What all may take, without their copies, which double it: docs/plans/map.md. */
#define MOST_BYTES (100L * 1000L * 1000L)

/* What a set is being loaded with. */
typedef struct LOADER {
    PC_GRAPHICS *graphics;
    char name[48]; /* the set's */
    long bytes;
    bool broken;
} LOADER;

static PC_IMAGE *load_part(LOADER *l, const char *part)
{
    char file_name[96];
    PC_IMAGE *image;

    snprintf(file_name, sizeof(file_name), "buildings/%s_%s.png", l->name,
             part);
    image = _pc_load_optional_file(file_name, &l->broken);
    if (image != NULL) {
        l->bytes += 4L * pc_get_image_width(image) * pc_get_image_height(image);
    }
    return image;
}

/*
 * Half as wide, or half as high: opaque, so a plain average. NULL if it cannot
 * be, or if image is.
 */
static PC_IMAGE *halve(PC_IMAGE *image, bool across)
{
    PC_IMAGE *half;
    int from_pitch, pitch, x, y;
    const uint8_t *from;
    uint8_t *to;

    if (image == NULL) {
        return NULL;
    }
    half = pc_create_image(pc_get_image_width(image) / (across ? 2 : 1),
                           pc_get_image_height(image) / (across ? 1 : 2));
    if (half == NULL) {
        return NULL;
    }
    from = pc_get_image_pixels(image, &from_pitch);
    to = pc_get_image_pixels(half, &pitch);
    for (y = 0; y < pc_get_image_height(half); y++) {
        const uint8_t *row = from + (across ? y : 2 * y) * from_pitch;

        for (x = 0; x < 4 * pc_get_image_width(half); x++) {
            const uint8_t *a = &row[across ? x + x / 4 * 4 : x];

            to[y * pitch + x] =
                (uint8_t)((a[0] + a[across ? 4 : from_pitch] + 1) / 2);
        }
    }
    return half;
}

/* The same in its place. */
static void shrink(PC_IMAGE **image, bool across)
{
    PC_IMAGE *half = halve(*image, across);

    pc_destroy_image(*image);
    *image = half;
}

/* Broken without an image. */
static PC_TEXTURE *upload(LOADER *l, const PC_IMAGE *image, bool opaque)
{
    PC_TEXTURE *texture = opaque ? pc_create_opaque_texture(l->graphics, image)
                                 : pc_create_texture(l->graphics, image);

    if (texture == NULL) {
        l->broken = true;
        return NULL;
    }
    return texture;
}

static void load_wall(LOADER *l, PC_TEXTURE *copies[][PC_WALL_LEANS],
                      const char *part)
{
    PC_IMAGE *wide = load_part(l, part);
    int level, lean;

    for (level = 0; level < PC_BUILDING_LEVELS; level++) {
        PC_IMAGE *low = halve(wide, false);

        copies[level][0] = upload(l, wide, true);
        for (lean = 1; lean < PC_WALL_LEANS; lean++) {
            copies[level][lean] = upload(l, low, true);
            shrink(&low, false);
        }
        pc_destroy_image(low);
        shrink(&wide, true);
    }
    pc_destroy_image(wide);
}

/* False if something is missing or broken. */
static bool load_set(LOADER *l, const PC_BUILDING_LOOK *look,
                     PC_BUILDING_ART *art)
{
    static const char *const walls[PC_BUILDING_SIDES] = {"wallS", "wallE",
                                                         "wallN", "wallW"};
    const bool shaded = look->form->awning_count > 0;
    PC_IMAGE *roof = load_part(l, "roof");
    PC_IMAGE *awnings = shaded ? load_part(l, "awning") : NULL;
    int i;

    for (i = 0; i < PC_BUILDING_LEVELS; i++) {
        art->roof[i] = upload(l, roof, true);
        shrink(&roof, true);
        shrink(&roof, false);
        if (shaded) {
            art->awnings[i] = upload(l, awnings, false);
        }
        if (awnings != NULL) {
            PC_IMAGE *half = pc_create_reduced_image(
                awnings, pc_get_image_width(awnings) / 2);

            pc_destroy_image(awnings);
            awnings = half;
        }
    }
    pc_destroy_image(roof);
    pc_destroy_image(awnings);
    for (i = 0; i < PC_BUILDING_SIDES; i++) {
        load_wall(l, art->walls[i], walls[i]);
    }
    return !l->broken;
}

static void set_name(LOADER *l, const PC_BUILDING_LOOK *look, int turn)
{
    static const char *const suffixes[4] = {"", "_W", "_N", "_E"};

    snprintf(l->name, sizeof(l->name), "%s%s", look->name, suffixes[turn]);
}

static bool has_file(const char *set, const char *part)
{
    char name[96], path[1024];
    FILE *file = NULL;

    snprintf(name, sizeof(name), "buildings/%s_%s.png", set, part);
    if (pc_get_asset_path(path, sizeof(path), name)) {
        file = fopen(path, "rb");
    }
    if (file != NULL) {
        fclose(file);
    }
    return file != NULL;
}

/* Which ways there is a whole set of. False if none. */
static bool find_turns(LOADER *l, const PC_BUILDING_LOOK *look, bool there[4])
{
    static const char *const parts[] = {"roof",  "wallS", "wallE",
                                        "wallN", "wallW", "awning"};
    const int count = look->form->awning_count > 0 ? 6 : 5;
    bool any = false;
    int i, k;

    for (i = 0; i < 4; i++) {
        set_name(l, look, i);
        there[i] = true;
        for (k = 0; k < count && there[i]; k++) {
            there[i] = has_file(l->name, parts[k]);
        }
        any = any || there[i];
    }
    return any;
}

bool _pc_load_buildings(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    LOADER loader = {g, "", 0, false};
    bool there[PC_DRAWN_LOOKS][4], any[PC_DRAWN_LOOKS];
    int i;

    for (i = 0; i < PC_DRAWN_LOOKS; i++) {
        any[i] = find_turns(&loader, &pc_building_looks[i], there[i]);
    }
    for (i = 0; i < scene->level.building_count; i++) {
        const PC_BUILDING *b = &scene->level.buildings[i];
        int look, turn;

        if (b->look == NULL) {
            continue;
        }
        look = (int)(b->look - pc_building_looks);
        if (look >= PC_DRAWN_LOOKS || !any[look]) {
            look = b->look->stand_in;
        }
        turn = pc_choose_building_turn(b->angle, there[look]);
        if (turn < 0 || scene->buildings[look][turn].roof[0] != NULL) {
            continue;
        }
        set_name(&loader, &pc_building_looks[look], turn);
        if (!load_set(&loader, &pc_building_looks[look],
                      &scene->buildings[look][turn])) {
            fprintf(stderr, "A picture of %s is broken\n", loader.name);
            return false;
        }
    }
    if (loader.bytes > MOST_BYTES) {
        fprintf(stderr, "The buildings' pictures take %ld MB\n",
                loader.bytes / 1000000L);
    }
    return true;
}

void _pc_unload_buildings(PC_DRIVE_SCENE *scene)
{
    PC_BUILDING_ART *art = &scene->buildings[0][0];
    int set, i, k;

    for (set = 0; set < PC_DRAWN_LOOKS * 4; set++) {
        for (i = 0; i < PC_BUILDING_LEVELS; i++) {
            pc_destroy_texture(art[set].roof[i]);
            pc_destroy_texture(art[set].awnings[i]);
        }
        for (i = 0; i < PC_BUILDING_SIDES * PC_BUILDING_LEVELS; i++) {
            for (k = 0; k < PC_WALL_LEANS; k++) {
                pc_destroy_texture(art[set].walls[i / PC_BUILDING_LEVELS]
                                                 [i % PC_BUILDING_LEVELS][k]);
            }
        }
    }
    memset(scene->buildings, 0, sizeof(scene->buildings));
}
