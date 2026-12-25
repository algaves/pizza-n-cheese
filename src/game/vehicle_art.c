/*
 * Vehicles' pictures by heading: 8 x 8 atlases, row by row, of the body and of
 * its shadow on the ground. Frame i is the vehicle facing right, lit as when
 * it heads i steps clockwise of east. Reduced copies stand in for mipmaps.
 */
#include <math.h>

#include "pc/image.h"

#include "drive_scene_internal.h"

#define COLUMNS 8 /* and rows */
/* Texels per world pixel in the shadow atlases (see DESIGN.md). */
#define SHADOW_TEXELS 2.0f
/*
 * Past this on screen the CPU renderer draws nothing from the full atlas: its
 * arithmetic overflows. The next copy is used instead.
 */
#define MAX_SHARP 700.0f

bool _pc_set_body_atlas(PC_VEHICLE_ART *art, PC_GRAPHICS *g,
                        PC_DAMAGE_LOOK look, const PC_IMAGE *atlas)
{
    const int width = pc_get_image_width(atlas);
    int i;

    for (i = 0; i < PC_CAR_LEVELS; i++) {
        PC_IMAGE *reduced = pc_create_reduced_image(atlas, width >> i);

        pc_destroy_texture(art->levels[look][i]);
        art->levels[look][i] = pc_create_texture(g, reduced);
        pc_destroy_image(reduced);
        if (art->levels[look][i] == NULL) {
            return false;
        }
    }
    return true;
}

bool _pc_set_shadow_atlas(PC_VEHICLE_ART *art, PC_GRAPHICS *g,
                          const PC_IMAGE *atlas)
{
    pc_destroy_texture(art->shadow);
    art->shadow = pc_create_texture(g, atlas);
    art->shadow_width =
        (float)pc_get_image_width(atlas) / COLUMNS / SHADOW_TEXELS;
    art->shadow_height =
        (float)pc_get_image_height(atlas) / COLUMNS / SHADOW_TEXELS;
    return art->shadow != NULL;
}

bool pc_set_drive_car_atlas(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g,
                            const PC_IMAGE *atlas)
{
    return _pc_set_body_atlas(&scene->fleet[PC_FLEET_SEDAN], g, PC_INTACT,
                              atlas);
}

void _pc_unload_vehicle_art(PC_DRIVE_SCENE *scene)
{
    int kind, look, i;

    for (kind = 0; kind < PC_FLEET_KINDS; kind++) {
        PC_VEHICLE_ART *art = &scene->fleet[kind];

        for (look = 0; look < PC_LOOKS; look++) {
            for (i = 0; i < PC_CAR_LEVELS; i++) {
                pc_destroy_texture(art->levels[look][i]);
                art->levels[look][i] = NULL;
            }
        }
        pc_destroy_texture(art->shadow);
        art->shadow = NULL;
    }
}

/* The smallest copy whose cells are not smaller than the vehicle on screen. */
static const PC_TEXTURE *choose_level(PC_TEXTURE *const *levels,
                                      float on_screen)
{
    int i = PC_CAR_LEVELS - 1;

    while (i > 0 && (float)pc_get_texture_width(levels[i]) / COLUMNS <
                        on_screen) {
        i--;
    }
    return levels[i == 0 && on_screen > MAX_SHARP ? 1 : i];
}

/* The cell of the pose's heading, turned to it. */
static void draw_cell(PC_GRAPHICS *g, const PC_TEXTURE *atlas, float width,
                      float height, const PC_POSE *pose)
{
    const int frame = pc_get_heading_frame(pose->angle);
    const float u = 0.5f / (float)pc_get_texture_width(atlas);
    const float v = 0.5f / (float)pc_get_texture_height(atlas);
    const PC_SPRITE sprite = {atlas, width, height};

    /* Half a texel in, so that filtering stays inside the cell. */
    pc_draw_sprite_part(
        g, &sprite, pose->position[0], pose->position[1],
        pose->angle * 3.14159265358979323846f / 180.0f,
        (float)(frame % COLUMNS) / COLUMNS + u,
        (float)(frame / COLUMNS) / COLUMNS + v,
        (float)(frame % COLUMNS + 1) / COLUMNS - u,
        (float)(frame / COLUMNS + 1) / COLUMNS - v);
}

/* A kind without a picture of its own looks like the sedan. */
static PC_FLEET_KIND get_drawn_kind(const PC_DRIVE_SCENE *scene,
                                    PC_FLEET_KIND kind)
{
    return scene->fleet[kind].levels[PC_INTACT][0] != NULL ? kind
                                                           : PC_FLEET_SEDAN;
}

void _pc_draw_vehicle_shadow(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                             PC_FLEET_KIND kind, const PC_POSE *pose)
{
    const PC_VEHICLE_ART *art = &scene->fleet[get_drawn_kind(scene, kind)];

    if (art->shadow != NULL) {
        draw_cell(g, art->shadow, art->shadow_width, art->shadow_height, pose);
    }
}

void _pc_draw_vehicle(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene,
                      PC_FLEET_KIND kind, PC_DAMAGE_LOOK look,
                      const PC_POSE *pose, float zoom)
{
    const PC_FLEET_KIND drawn = get_drawn_kind(scene, kind);
    const PC_VEHICLE_ART *art = &scene->fleet[drawn];
    const PC_FLEET_VEHICLE *size = &pc_fleet[drawn];

    if (art->levels[PC_INTACT][0] == NULL) {
        pc_draw_sprite(g, &scene->car_sprite, pose->position[0],
                       pose->position[1],
                       pose->angle * 3.14159265358979323846f / 180.0f);
        return;
    }
    while (art->levels[look][0] == NULL) {
        look--;
    }
    draw_cell(g, choose_level(art->levels[look], size->cell_width * zoom),
              size->cell_width, size->cell_height, pose);
}
