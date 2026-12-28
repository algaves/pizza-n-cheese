/* The pictures of the signals and the street lamps. */
#include <string.h>

#include "pc/image.h"

#include "drive_scene_internal.h"
#include "prop_art_internal.h"

void _pc_fade_image(PC_IMAGE *image, float opacity)
{
    int pitch, x, y;
    uint8_t *pixels = pc_get_image_pixels(image, &pitch);

    for (y = 0; y < pc_get_image_height(image); y++) {
        for (x = 0; x < pc_get_image_width(image); x++) {
            uint8_t *alpha = &pixels[y * pitch + x * 4 + 3];

            *alpha = (uint8_t)((float)*alpha * opacity + 0.5f);
        }
    }
}

PC_IMAGE *_pc_load_reduced_image(const char *name, const char *suffix,
                            int reduction, bool *broken)
{
    PC_IMAGE *image = _pc_load_optional_image(name, suffix, broken);
    PC_IMAGE *reduced = NULL;

    if (image != NULL) {
        reduced = pc_create_reduced_image(
            image, pc_get_image_width(image) / reduction);
        *broken = *broken || reduced == NULL;
        pc_destroy_image(image);
    }
    return reduced;
}

PC_TEXTURE *_pc_take_image(PC_GRAPHICS *g, PC_IMAGE *image, bool *broken)
{
    PC_TEXTURE *texture = NULL;

    if (image != NULL) {
        texture = pc_create_texture(g, image);
        *broken = *broken || texture == NULL;
        pc_destroy_image(image);
    }
    return texture;
}

/* At their full size posts are some three times sharper than they are seen. */
static void load_post(PC_POST_ART *art, PC_GRAPHICS *g, const char *name,
                      bool *broken)
{
    art->post = _pc_take_image(g, _pc_load_reduced_image(name, "", 2, broken), broken);
    art->shadow = _pc_take_image(g, _pc_load_reduced_image(name, "_shadow", 1, broken), broken);
}

bool _pc_load_lights(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    bool broken = false;

    _pc_load_post_parts(&scene->post_parts, g, &broken);
    /* The flat pictures, for what has no whole set of parts. */
    if (!scene->post_parts.signal) {
        load_post(&scene->signal, g, "traffic_signal", &broken);
        scene->lens_texture = _pc_take_image(
            g, _pc_load_reduced_image("traffic_signal", "_lens", 2, &broken), &broken);
    }
    if (!scene->post_parts.lamps) {
        load_post(&scene->lamps[0], g, "street_lamp", &broken);
        load_post(&scene->lamps[1], g, "street_lamp_double", &broken);
    }

    return !broken;
}

static void unload_post(PC_POST_ART *art)
{
    pc_destroy_texture(art->post);
    pc_destroy_texture(art->shadow);
    memset(art, 0, sizeof(*art));
}

void _pc_unload_lights(PC_DRIVE_SCENE *scene)
{
    unload_post(&scene->signal);
    unload_post(&scene->lamps[0]);
    unload_post(&scene->lamps[1]);
    pc_destroy_texture(scene->lens_texture);
    scene->lens_texture = NULL;
    _pc_unload_post_parts(&scene->post_parts);
}
