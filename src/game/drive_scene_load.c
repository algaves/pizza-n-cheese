/* What the driving scene needs from the devices: its picture and its sound. */
#include "pc/drive_scene.h"

#include <stddef.h>
#include <stdio.h>

#include "pc/image.h"
#include "pc/system.h"

#include "drive_scene_internal.h"

#define CAR_SCALE (1.0f / 24.0f)
/* The car's width on screen at zoom 1; the texture is up to twice as wide. */
#define CAR_TEXTURE_WIDTH 42

#define BOULDER_HERTZ 110
#define BOULDER_AMPLITUDE 0.5f
#define BOULDER_GAIN 0.4f

static bool load_car(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    char path[1024];
    PC_IMAGE *image, *reduced;

    if (!pc_get_asset_path(path, sizeof(path), "car_image.png")) {
        return false;
    }
    image = pc_load_image(path);
    if (image == NULL) {
        return false;
    }
    reduced = pc_create_reduced_image(image, CAR_TEXTURE_WIDTH);
    scene->car_texture = pc_create_texture(g, reduced);
    if (scene->car_texture != NULL) {
        pc_init_sprite(&scene->car_sprite, scene->car_texture,
                       (float)pc_get_image_width(image) * CAR_SCALE);
    }
    pc_destroy_image(reduced);
    pc_destroy_image(image);

    return scene->car_texture != NULL;
}

/* NULL if the asset is not there; *broken if it is but cannot be read. */
static PC_IMAGE *load_optional(const char *kind, const char *suffix,
                               bool *broken)
{
    char name[64], path[1024];
    PC_IMAGE *image;
    FILE *file;

    snprintf(name, sizeof(name), "sprites/%s%s.png", kind, suffix);
    if (!pc_get_asset_path(path, sizeof(path), name)) {
        *broken = true;
        return NULL;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        return NULL;
    }
    fclose(file);
    image = pc_load_image(path);
    *broken = *broken || image == NULL;

    return image;
}

/*
 * Every atlas is optional: without them the player's car keeps its one
 * picture, and a parked kind looks like the sedan.
 */
static bool load_fleet(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    bool broken = false;
    int kind;

    for (kind = 0; kind < PC_FLEET_KINDS && !broken; kind++) {
        PC_IMAGE *body = load_optional(pc_fleet[kind].name, "", &broken);
        PC_IMAGE *shadow =
            load_optional(pc_fleet[kind].name, "_shadow", &broken);

        if (body != NULL) {
            broken = !_pc_set_body_atlas(&scene->fleet[kind], g, body) ||
                     broken;
        }
        if (shadow != NULL) {
            broken = !_pc_set_shadow_atlas(&scene->fleet[kind], g, shadow) ||
                     broken;
        }
        pc_destroy_image(body);
        pc_destroy_image(shadow);
    }
    return !broken;
}

/* NULL on failure. A picture wider than max_width is reduced for zoom 1. */
static PC_TEXTURE *load_texture(PC_GRAPHICS *g, const char *name,
                                int max_width)
{
    char path[1024];
    PC_IMAGE *image, *reduced;
    PC_TEXTURE *texture;

    if (!pc_get_asset_path(path, sizeof(path), name)) {
        return NULL;
    }
    image = pc_load_image(path);
    if (image != NULL) {
        reduced = pc_create_reduced_image(image, max_width);
        pc_destroy_image(image);
        image = reduced;
    }
    texture = pc_create_texture(g, image);
    pc_destroy_image(image);

    return texture;
}

/* A sprite's collider fills all but 1/16 of its picture. */
static bool load_bodies(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    static const struct {
        const char *name;
        float collider; /* width, world pixels; see pc_init_world */
    } art[PC_DRIVE_PICTURES] = {
        [PC_DRIVE_CONE] = {"sprites/cone.png", 10.0f},
        [PC_DRIVE_CRATE] = {"sprites/crate.png", 32.0f},
        [PC_DRIVE_HEAVY_CRATE] = {"sprites/heavy_crate.png", 56.0f},
        [PC_DRIVE_BOULDER] = {"sprites/boulder.png", 34.0f},
    };
    int i;

    for (i = 0; i < PC_DRIVE_PICTURES; i++) {
        const float width = art[i].collider * 16.0f / 15.0f;

        scene->body_textures[i] = load_texture(g, art[i].name, (int)width);
        if (scene->body_textures[i] == NULL) {
            return false;
        }
        pc_init_sprite(&scene->body_sprites[i], scene->body_textures[i],
                       width);
    }
    return true;
}

bool pc_load_drive_scene(void *state, PC_GRAPHICS *g, PC_AUDIO *audio)
{
    PC_DRIVE_SCENE *scene = state;

    scene->audio = audio;
    scene->boulder_sample =
        pc_create_tone_sample(audio, BOULDER_HERTZ, BOULDER_AMPLITUDE);
    scene->boulder_voice = pc_create_voice(audio);
    pc_set_voice_gain(scene->boulder_voice, BOULDER_GAIN);
    /* For a reload mid-scene; the scene's init plays it at every start. */
    pc_play_voice(scene->boulder_voice, scene->boulder_sample, true);

    return _pc_load_ground(scene, g) && load_bodies(scene, g) &&
           load_car(scene, g) && load_fleet(scene, g);
}

void pc_unload_drive_scene(void *state)
{
    PC_DRIVE_SCENE *scene = state;
    int i;

    pc_destroy_voice(scene->boulder_voice);
    pc_destroy_sample(scene->boulder_sample);
    pc_destroy_texture(scene->car_texture);
    _pc_unload_vehicle_art(scene);
    _pc_unload_ground(scene);
    for (i = 0; i < PC_DRIVE_PICTURES; i++) {
        pc_destroy_texture(scene->body_textures[i]);
        scene->body_textures[i] = NULL;
    }
    scene->boulder_voice = NULL;
    scene->boulder_sample = NULL;
    scene->car_texture = NULL;
}
