/*
 * The cast's pictures, at scene load: walk and run, at full size. The beach
 * atlases are not loaded yet. Shadows are drawn on an accelerated renderer
 * alone, so only it loads theirs.
 */
#include <stdio.h>
#include <string.h>

#include "pc/image.h"
#include "pc/people.h"

#include "drive_scene_internal.h"

#define MOST_BYTES (64L * 1000000L)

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

bool _pc_load_people(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    static const char *const suffixes[PC_PERSON_PICTURES] = {"", "_run"};
    const PC_LEVEL *level = &scene->level;
    long bytes = 0;
    int i, atlas;

    if (level->people_count == 0) {
        return true;
    }
    for (i = 0; i < level->cast_count; i++) {
        const int kind = level->cast[i];
        char name[48];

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
    pc_destroy_texture(scene->person_shadow);
    scene->person_shadow = NULL;
}
