/*
 * The lights of the vehicles on duty: two pictures, empty but for the lamps
 * that are lit, by turns. Their atlases are as the bodies', but the sun does
 * not reach the lamps: all cells are alike, so one is kept and turned.
 */
#include <string.h>

#include "drive_scene_internal.h"

#define BLINK 30 /* steps: a quarter of a second */
/* Texels of the cell that is kept: a glow needs no more. */
#define MAX_WIDTH 136

static const PC_FLEET_KIND kinds[] = {PC_FLEET_AMBULANCE, PC_FLEET_POLICE,
                                      PC_FLEET_FIRE_ENGINE};
#define KINDS ((int)(sizeof(kinds) / sizeof(kinds[0])))

/* The atlas's first cell, reduced; NULL on failure. */
static PC_IMAGE *cut_cell(PC_IMAGE *atlas)
{
    const int width = pc_get_image_width(atlas) / _PC_ATLAS_COLUMNS;
    const int height = pc_get_image_height(atlas) / _PC_ATLAS_COLUMNS;
    PC_IMAGE *cell = pc_create_image(width, height), *reduced = NULL;

    if (cell != NULL) {
        int from_pitch, to_pitch, y;
        const uint8_t *from = pc_get_image_pixels(atlas, &from_pitch);
        uint8_t *to = pc_get_image_pixels(cell, &to_pitch);

        for (y = 0; y < height; y++) {
            memcpy(to + y * to_pitch, from + y * from_pitch,
                   (size_t)width * 4);
        }
        reduced = pc_create_reduced_image(cell, MAX_WIDTH);
        pc_destroy_image(cell);
    }
    return reduced;
}

bool _pc_load_beacons(PC_DRIVE_SCENE *scene, PC_GRAPHICS *g)
{
    static const char *const suffixes[2] = {"_lights_a", "_lights_b"};
    bool broken = false;
    int i;

    for (i = 0; i < 2 * KINDS && !broken; i++) {
        const PC_FLEET_KIND kind = kinds[i / 2];
        PC_IMAGE *image = _pc_load_optional_image(pc_fleet[kind].name,
                                                  suffixes[i % 2], &broken);

        if (image != NULL) {
            PC_IMAGE *cell = cut_cell(image);

            if (cell != NULL) {
                scene->beacons[kind][i % 2] = pc_create_texture(g, cell);
            }
            broken = scene->beacons[kind][i % 2] == NULL;
            pc_destroy_image(cell);
        }
        pc_destroy_image(image);
    }
    return !broken;
}

void _pc_unload_beacons(PC_DRIVE_SCENE *scene)
{
    int i;

    for (i = 0; i < 2 * KINDS; i++) {
        PC_TEXTURE **texture = &scene->beacons[kinds[i / 2]][i % 2];

        pc_destroy_texture(*texture);
        *texture = NULL;
    }
}

/* Wrecked, the lamps are broken; the ambulance's already when dented. */
static bool has_lamps(PC_FLEET_KIND kind, const PC_DAMAGE *damage)
{
    const PC_DAMAGE_LOOK broken =
        kind == PC_FLEET_AMBULANCE ? PC_DENTED : PC_WRECKED;
    int zone;

    for (zone = 0; zone < PC_DAMAGE_ZONES; zone++) {
        if (pc_get_zone_look(damage, (PC_DAMAGE_ZONE)zone) >= broken) {
            return false;
        }
    }
    return true;
}

void _pc_draw_beacons(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, int index,
                      const PC_POSE *pose)
{
    const PC_TRAFFIC *t = &scene->world.traffic;
    const PC_TRAFFIC_CAR *car = &t->cars[index];
    const PC_FLEET_VEHICLE *size = &pc_fleet[car->kind];
    const PC_EMERGENCY *now = &scene->world.events.now;
    /* The second police car of a chase blinks against the first. */
    const uint32_t shift =
        index == now->cars[now->kind == PC_EMERGENCY_PURSUIT ? 1 : 2] ? BLINK
                                                                      : 0;
    const PC_TEXTURE *lit =
        scene->beacons[car->kind][(t->step + shift) / BLINK % 2];

    /* Without its body it is drawn as another kind: they would not fit. */
    if ((car->duty == PC_DUTY_RESPONDER || car->duty == PC_DUTY_PURSUER) &&
        lit != NULL &&
        scene->fleet[car->kind].levels[PC_INTACT][0] != NULL &&
        has_lamps(car->kind, &scene->world.traffic_damage[index])) {
        const PC_SPRITE sprite = {lit, size->cell_width, size->cell_height};

        pc_draw_sprite(g, &sprite, pose->position[0], pose->position[1],
                       pose->angle * 3.14159265358979323846f / 180.0f);
    }
}
