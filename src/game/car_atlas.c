/*
 * The car's pictures by heading: an 8 x 8 atlas, row by row, of 2:1 cells.
 * Frame i is the car facing right, lit and reflecting as when it heads i steps
 * clockwise of east. Reduced copies stand in for mipmaps.
 */
#include <math.h>

#include "pc/image.h"

#include "drive_scene_internal.h"

#define COLUMNS 8 /* and rows */
/*
 * Past this on screen the CPU renderer draws nothing from the full atlas: its
 * arithmetic overflows. The next copy is used instead.
 */
#define MAX_SHARP 700.0f

bool pc_set_drive_car_atlas(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g,
                            const PC_IMAGE *atlas)
{
    const int width = pc_get_image_width(atlas);
    int i;

    _pc_unload_car_atlas(scene);
    for (i = 0; i < PC_CAR_LEVELS; i++) {
        PC_IMAGE *reduced = pc_create_reduced_image(atlas, width >> i);

        scene->car_levels[i] = pc_create_texture(g, reduced);
        pc_destroy_image(reduced);
        if (scene->car_levels[i] == NULL) {
            return false;
        }
    }
    return true;
}

void _pc_unload_car_atlas(PC_DRIVE_SCENE *scene)
{
    int i;

    for (i = 0; i < PC_CAR_LEVELS; i++) {
        pc_destroy_texture(scene->car_levels[i]);
        scene->car_levels[i] = NULL;
    }
}

/* The smallest copy whose cells are not smaller than the car on screen. */
static const PC_TEXTURE *choose_level(const PC_DRIVE_SCENE *scene,
                                      float on_screen)
{
    int i = PC_CAR_LEVELS - 1;

    while (i > 0 && (float)pc_get_texture_width(scene->car_levels[i]) /
                            COLUMNS < on_screen) {
        i--;
    }
    return scene->car_levels[i == 0 && on_screen > MAX_SHARP ? 1 : i];
}

void _pc_draw_car(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                  const PC_POSE *pose, float zoom)
{
    const float radians = pose->angle * 3.14159265358979323846f / 180.0f;
    const int frame = pc_get_heading_frame(pose->angle);
    PC_SPRITE sprite;
    float width, height;

    if (scene->car_levels[0] == NULL) {
        pc_draw_sprite(g, &scene->car_sprite, pose->position[0],
                       pose->position[1], radians);
        return;
    }
    sprite.texture = choose_level(scene, PC_CAR_CELL_WIDTH * zoom);
    sprite.width = PC_CAR_CELL_WIDTH;
    sprite.height = PC_CAR_CELL_WIDTH / 2.0f;
    width = (float)pc_get_texture_width(sprite.texture);
    height = (float)pc_get_texture_height(sprite.texture);
    /* Half a texel in, so that filtering stays inside the cell. */
    pc_draw_sprite_part(
        g, &sprite, pose->position[0], pose->position[1], radians,
        (float)(frame % COLUMNS) / COLUMNS + 0.5f / width,
        (float)(frame / COLUMNS) / COLUMNS + 0.5f / height,
        (float)(frame % COLUMNS + 1) / COLUMNS - 0.5f / width,
        (float)(frame / COLUMNS + 1) / COLUMNS - 0.5f / height);
}
