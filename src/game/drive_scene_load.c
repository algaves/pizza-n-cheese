/* What the driving scene needs from the devices: its picture and its sound. */
#include "pc/drive_scene.h"

#include <stddef.h>

#include "pc/image.h"
#include "pc/system.h"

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
    /* Sized from the whole image: halving rounds the proportions. */
    scene->car_sprite.texture = scene->car_texture;
    scene->car_sprite.width = (float)pc_get_image_width(image) * CAR_SCALE;
    scene->car_sprite.height = (float)pc_get_image_height(image) * CAR_SCALE;
    pc_destroy_image(reduced);
    pc_destroy_image(image);

    return scene->car_texture != NULL;
}

bool pc_load_drive_scene(void *state, PC_GRAPHICS *g, PC_AUDIO *audio)
{
    PC_DRIVE_SCENE *scene = state;

    scene->audio = audio;
    scene->boulder_sample =
        pc_create_tone_sample(audio, BOULDER_HERTZ, BOULDER_AMPLITUDE);
    scene->boulder_voice = pc_create_voice(audio);
    pc_set_voice_gain(scene->boulder_voice, BOULDER_GAIN);

    return load_car(scene, g);
}

void pc_unload_drive_scene(void *state)
{
    PC_DRIVE_SCENE *scene = state;

    pc_destroy_voice(scene->boulder_voice);
    pc_destroy_sample(scene->boulder_sample);
    pc_destroy_texture(scene->car_texture);
    scene->boulder_voice = NULL;
    scene->boulder_sample = NULL;
    scene->car_texture = NULL;
}
