/* What the driving scene needs from the devices: its picture and its sound. */
#include "pc/drive_scene.h"

#include <stddef.h>

#include "pc/image.h"
#include "pc/system.h"

#include "drive_scene_internal.h"
#include "relief_internal.h"

#define CAR_SCALE (1.0f / 24.0f)
/* The car's width on screen at zoom 1; the texture is up to twice as wide. */
#define CAR_TEXTURE_WIDTH 42

#define BOULDER_HERTZ 110
#define BOULDER_AMPLITUDE 0.5f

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
    /* Silent until the scene has placed it: see mirror_world. */
    pc_set_voice_gain(scene->boulder_voice, 0.0f);
    /* For a reload mid-scene; the scene's init plays it at every start. */
    pc_play_voice(scene->boulder_voice, scene->boulder_sample, true);

    _pc_load_sound(scene, audio);

    scene->sand_texture = load_texture(g, "ground/sand.png", 256);
    if (!(_pc_load_ground(scene, g) && load_bodies(scene, g) &&
            load_car(scene, g) && _pc_load_vehicle_art(scene, g) &&
            _pc_load_solids(scene, g) &&
            _pc_load_beacons(scene, g) &&
            _pc_load_smoke(scene, g) && _pc_load_tracks(scene, g) &&
           _pc_load_lights(scene, g) &&
            _pc_load_trees(scene, g) && _pc_load_station(scene, g) &&
            _pc_load_items(scene, g) && _pc_load_delivery(scene, g) &&
            _pc_load_oven(scene, g) &&
            _pc_load_buildings(scene, g) &&
            _pc_load_people(scene, g) && _pc_load_customers(scene, g) &&
            _pc_load_boats(scene, g) &&
            _pc_load_instrument(scene, g) && _pc_load_start(scene, g))) {
        return false;
    }
    _pc_place_posts(scene);

    return true;
}

void pc_unload_drive_scene(void *state)
{
    PC_DRIVE_SCENE *scene = state;
    int i;

    _pc_unload_sound(scene);
    _pc_unload_start(scene);
    _pc_unload_menu(scene);
    pc_destroy_voice(scene->boulder_voice);
    pc_destroy_sample(scene->boulder_sample);
    pc_destroy_texture(scene->car_texture);
    pc_destroy_texture(scene->smoke_texture);
    pc_destroy_texture(scene->sand_texture);
    _pc_unload_tracks(scene);
    _pc_unload_solids(scene);
    _pc_unload_lights(scene);
    _pc_unload_trees(scene);
    _pc_unload_station(scene);
    _pc_unload_items(scene);
    _pc_unload_delivery(scene);
    _pc_unload_oven(scene);
    _pc_unload_people(scene);
    _pc_unload_customers(scene);
    _pc_unload_boats(scene);
    _pc_unload_buildings(scene);
    _pc_unload_vehicle_art(scene);
    _pc_unload_beacons(scene);
    _pc_unload_ground(scene);
    _pc_unload_instrument(scene);
    for (i = 0; i < PC_DRIVE_PICTURES; i++) {
        pc_destroy_texture(scene->body_textures[i]);
        scene->body_textures[i] = NULL;
    }
    scene->boulder_voice = NULL;
    scene->boulder_sample = NULL;
    scene->car_texture = NULL;
    scene->smoke_texture = NULL;
    scene->sand_texture = NULL;
}
