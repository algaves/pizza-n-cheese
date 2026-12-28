/*
 * The cast's pictures, at scene load, at full size: walk and run, and of the
 * bathers the beach's, with their towels. Shadows are drawn on an accelerated renderer
 * alone, so only it loads theirs.
 */
#include <stdio.h>
#include <string.h>

#include "pc/image.h"
#include "pc/people.h"

#include "drive_scene_internal.h"

/* a walk is 4.2 MB, a run 2.1, a beach 12.8 */
#define MOST_BYTES (115L * 1000000L)

/* False if the picture is broken; a missing one is not drawn. */
static bool load_picture(PC_TEXTURE **texture, PC_GRAPHICS *g,
                         const char *name, const char *suffix, long *bytes)
{
    bool broken = false;
    PC_IMAGE *image = _pc_load_optional_image(name, suffix, &broken);
    PC_IMAGE *clean;

    if (image == NULL) {
        return !broken;
    }
    /* Its own size: only the transparent pixels' hidden colours change. */
    clean = pc_create_reduced_image(image, pc_get_image_width(image));
    pc_destroy_image(image);
    if (clean != NULL) {
        *texture = pc_create_texture(g, clean);
        *bytes += 4L * pc_get_image_width(clean) * pc_get_image_height(clean);
        pc_destroy_image(clean);
    }
    return *texture != NULL;
}

/* The player's own, apart from the level's cast: the chosen courier's. */
bool _pc_load_walker(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    static const char *const names[2][PC_PILES] = {
        {"person_courier_woman_free", "person_courier_woman",
         "person_courier_woman_stack", "person_courier_woman_tower"},
        {"person_courier_man_free", "person_courier_man",
         "person_courier_man_stack", "person_courier_man_tower"}};
    static const char *const suffixes[2] = {"", "_run"};
    long bytes = 0;
    int i, atlas;

    _pc_unload_walker(scene);
    for (i = 0; i < PC_PILES; i++) {
        for (atlas = 0; atlas < 2; atlas++) {
            if (!load_picture(&scene->walker_art[i][atlas], g,
                              names[scene->start.man][i], suffixes[atlas],
                              &bytes)) {
                fprintf(stderr, "A picture of the courier is broken\n");
                return false;
            }
        }
    }
    if (!load_picture(&scene->walker_van, g, names[scene->start.man][1],
                      "_van", &bytes)) {
        fprintf(stderr, "A picture of the courier is broken\n");
        return false;
    }
    return strcmp(pc_get_graphics_name(g), "software") == 0 ||
           load_picture(&scene->walker_shadow, g, "person_shadow", "", &bytes);
}

void _pc_unload_walker(PC_DRIVE_SCENE *scene)
{
    int i, atlas;

    for (i = 0; i < PC_PILES; i++) {
        for (atlas = 0; atlas < 2; atlas++) {
            pc_destroy_texture(scene->walker_art[i][atlas]);
        }
    }
    memset(scene->walker_art, 0, sizeof(scene->walker_art));
    pc_destroy_texture(scene->walker_van);
    scene->walker_van = NULL;
    pc_destroy_texture(scene->walker_shadow);
    scene->walker_shadow = NULL;
}

bool _pc_load_people(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    static const char *const suffixes[PC_PERSON_PICTURES] = {"", "_run",
                                                              "_beach"};
    static const char *const towels[PC_TOWELS] = {
        "towel_stripes", "towel_pizza", "towel_sunny"};
    const PC_LEVEL *level = &scene->level;
    long bytes = 0;
    bool bathers = false;
    int i, atlas;

    if (!_pc_load_walker(scene, g)) {
        return false;
    }
    if (level->people_count == 0) {
        return true;
    }
    for (i = 0; i < level->cast_count; i++) {
        const int kind = level->cast[i];
        char name[48];

        bathers = bathers ||
                  (pc_people[kind].atlases & (1u << PC_ATLAS_BEACH)) != 0;
        snprintf(name, sizeof(name), "person_%s", pc_people[kind].name);
        for (atlas = 0; atlas < PC_PERSON_PICTURES; atlas++) {
            if ((pc_people[kind].atlases & (1u << atlas)) &&
                !load_picture(&scene->person_art[kind][atlas], g, name,
                              suffixes[atlas], &bytes)) {
                fprintf(stderr, "A picture of %s is broken\n", name);
                return false;
            }
        }
    }
    for (i = 0; i < PC_TOWELS && bathers; i++) {
        if (!load_picture(&scene->towels[i], g, towels[i], "", &bytes)) {
            fprintf(stderr, "The picture of a towel is broken\n");
            return false;
        }
    }
    if (bytes > MOST_BYTES) {
        fprintf(stderr, "The people's pictures take %ld MB\n",
                bytes / 1000000L);
    }
    return strcmp(pc_get_graphics_name(g), "software") == 0 ||
           load_picture(&scene->person_shadow, g, "person_shadow", "", &bytes);
}

void _pc_unload_people(PC_DRIVE_SCENE *scene)
{
    int kind, atlas;

    for (kind = 0; kind < PC_PERSON_KINDS; kind++) {
        for (atlas = 0; atlas < PC_PERSON_PICTURES; atlas++) {
            pc_destroy_texture(scene->person_art[kind][atlas]);
        }
    }
    memset(scene->person_art, 0, sizeof(scene->person_art));
    for (kind = 0; kind < PC_TOWELS; kind++) {
        pc_destroy_texture(scene->towels[kind]);
        scene->towels[kind] = NULL;
    }
    pc_destroy_texture(scene->person_shadow);
    scene->person_shadow = NULL;
    _pc_unload_walker(scene);
}
