/*
 * The lights of the vehicles on duty: two pictures by heading as their body's,
 * empty but for the lamps that are lit, by turns.
 */
#include "drive_scene_internal.h"

#define BLINK 30 /* steps: a quarter of a second */
/* Texels of the picture that is kept: a glow needs no more. */
#define MAX_WIDTH 1100

static const PC_FLEET_KIND kinds[] = {PC_FLEET_AMBULANCE, PC_FLEET_POLICE,
                                      PC_FLEET_FIRE_ENGINE};
#define KINDS ((int)(sizeof(kinds) / sizeof(kinds[0])))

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
            PC_IMAGE *reduced = pc_create_reduced_image(image, MAX_WIDTH);

            scene->beacons[kind][i % 2] = pc_create_texture(g, reduced);
            broken = scene->beacons[kind][i % 2] == NULL;
            pc_destroy_image(reduced);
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

void _pc_draw_beacons(PC_GRAPHICS *g, const PC_DRIVE_SCENE *scene, int index,
                      const PC_POSE *pose)
{
    const PC_TRAFFIC *t = &scene->world.traffic;
    const PC_TRAFFIC_CAR *car = &t->cars[index];
    const PC_FLEET_VEHICLE *size = &pc_fleet[car->kind];
    /* Two police cars do not blink as one. */
    const uint32_t shift = (uint32_t)index * 11u;
    const PC_TEXTURE *lit =
        scene->beacons[car->kind][(t->step + shift) / BLINK % 2];

    /* Without its body it is drawn as another kind: they would not fit. */
    if ((car->duty == PC_DUTY_RESPONDER || car->duty == PC_DUTY_PURSUER) &&
        lit != NULL &&
        scene->fleet[car->kind].levels[PC_INTACT][0] != NULL) {
        _pc_draw_heading_cell(g, lit, size->cell_width, size->cell_height,
                              pose);
    }
}
